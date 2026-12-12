import assert from "node:assert/strict";
import {spawn} from "node:child_process";
import {randomBytes} from "node:crypto";
import {mkdir, mkdtemp, readFile, writeFile} from "node:fs/promises";
import {join} from "node:path";
import {setTimeout as delay} from "node:timers/promises";
import {createServer} from "node:net";

const workspace = process.cwd();
const local = join(workspace, ".local");
await mkdir(local, {recursive: true});
const runDir = await mkdtemp(join(local, "browser-"));
const captures = process.env.TOTET_CAPTURE_DIR ?? join(workspace, "artifacts", "screenshots");
await mkdir(captures, {recursive: true});
const edgeExe = process.env.TOTET_EDGE_PATH ?? join(process.env["ProgramFiles(x86)"] ?? "", "Microsoft", "Edge", "Application", "msedge.exe");
const port = await new Promise((resolve, reject) => {
  const server = createServer();
  server.once("error", reject);
  server.listen(0, "127.0.0.1", () => {
    const {port} = server.address();
    server.close(() => resolve(port));
  });
});
const base = "http://127.0.0.1:" + port;
const python = spawn(process.env.TOTET_PYTHON ?? "python", ["-m", "simulator.app", "--port", String(port), "--state", join(runDir, "state.json")], {stdio: "ignore", windowsHide: true});
const edge = spawn(edgeExe, ["--headless=new", "--remote-debugging-port=0", "--user-data-dir=" + join(runDir, "edge"), "--disable-background-networking", "--no-first-run", "--no-default-browser-check", "about:blank"], {stdio: "ignore", windowsHide: true});
python.on("error", (error) => console.error(error.message));
edge.on("error", (error) => console.error(error.message));

async function until(test, label) {
  let lastError;
  for (let attempt = 0; attempt < 100; attempt += 1) {
    try {
      const result = await test();
      if (result) return result;
    } catch (error) { lastError = error; }
    await delay(100);
  }
  throw new Error("Timed out: " + label, {cause: lastError});
}

let socket;
try {
  await until(async () => (await fetch(base + "/api/v1/auth/session")).ok, "simulator startup");
  const activePort = await until(async () => (await readFile(join(runDir, "edge", "DevToolsActivePort"), "utf8")).split(/\r?\n/)[0], "Edge DevTools");
  const pages = await (await fetch("http://127.0.0.1:" + activePort + "/json/list")).json();
  socket = new WebSocket(pages.find((target) => target.type === "page").webSocketDebuggerUrl);
  await new Promise((resolve, reject) => {
    socket.addEventListener("open", resolve, {once: true});
    socket.addEventListener("error", reject, {once: true});
  });
  const pending = new Map();
  const errors = [];
  const external = [];
  let id = 0;
  socket.addEventListener("message", (event) => {
    const msg = JSON.parse(event.data);
    if (msg.method === "Runtime.exceptionThrown") errors.push(msg.params.exceptionDetails);
    if (msg.method === "Network.requestWillBeSent" && /^https?:/.test(msg.params.request.url) && !msg.params.request.url.startsWith(base + "/")) {
      external.push(msg.params.request.url);
    }
    const task = pending.get(msg.id);
    if (task) {
      clearTimeout(task.timeout);
      pending.delete(msg.id);
      if (msg.error) task.reject(new Error(msg.error.message));
      else task.resolve(msg.result);
    }
  });
  function cdp(method, params = {}) {
    return new Promise((resolve, reject) => {
      const messageId = ++id;
      const timeout = setTimeout(() => {
        pending.delete(messageId);
        reject(new Error("DevTools timeout: " + method));
      }, 8000);
      pending.set(messageId, {resolve, reject, timeout});
      socket.send(JSON.stringify({id: messageId, method, params}));
    });
  }
  async function evaluate(expression) {
    const result = await cdp("Runtime.evaluate", {expression, returnByValue: true, awaitPromise: true});
    if (result.exceptionDetails) throw new Error(result.exceptionDetails.exception?.description ?? expression);
    return result.result.value;
  }
  function waitFor(expression, label) { return until(() => evaluate(expression), label); }
  async function screen(name, width, height, mobile = false) {
    await cdp("Emulation.setDeviceMetricsOverride", {width, height, deviceScaleFactor: 1, mobile});
    await evaluate("window.scrollTo(0,0); new Promise(resolve => requestAnimationFrame(() => requestAnimationFrame(resolve)))");
    assert.equal(await evaluate("document.documentElement.scrollWidth <= innerWidth"), true, name + " overflow");
    const {data} = await cdp("Page.captureScreenshot", {format: "png", captureBeyondViewport: false});
    await writeFile(join(captures, name + ".png"), Buffer.from(data, "base64"));
  }
  const el = (id) => "document.getElementById(" + JSON.stringify(id) + ")";
  const goto = async (route) => {
    await evaluate("location.hash = " + JSON.stringify(route));
    if (["camera","vision","models","bench","dataset"].includes(route)) {
      await waitFor("!document.getElementById('vision-panel').hidden && !document.querySelector('[data-studio=" + JSON.stringify(route) + "]').hidden",route);
    } else await waitFor("!document.querySelector('[data-page=" + JSON.stringify(route) + "]').hidden", route);
  };

  await cdp("Runtime.enable");
  await cdp("Network.enable");
  await cdp("Page.enable");
  await cdp("Emulation.setDeviceMetricsOverride", {width: 1440, height: 900, deviceScaleFactor: 1, mobile: false});
  await cdp("Page.navigate", {url: base + "/"});
  await waitFor("!"+el("auth")+".hidden && "+el("auth-title")+".textContent.includes('Thiết lập')", "setup gate");
  await screen("setup-desktop", 1440, 900);
  const pass = "Browser-" + randomBytes(16).toString("hex");
  await evaluate(el("auth-form") + ".elements.password.value = " + JSON.stringify(pass) + "; " + el("auth-form") + ".requestSubmit(" + el("auth-submit") + ")");
  await waitFor(el("metrics")+".children.length === 4 && "+el("page-title")+".textContent === 'Tổng quan'", "dashboard");
  assert.equal(await evaluate(el("mode")+".textContent.includes('SIMULATION MODE')"), true);
  assert.equal(await evaluate("document.querySelectorAll('#traffic-chart .trace').length"), 2);
  await screen("dashboard-desktop", 1440, 900);
  await screen("dashboard-mobile", 390, 844, true);
  assert.equal(await evaluate("getComputedStyle(document.getElementById('sidebar')).visibility"), "hidden");
  await evaluate(el("menu") + ".click()");
  assert.equal(await evaluate(el("menu") + ".getAttribute('aria-expanded')"), "true");
  await cdp("Input.dispatchKeyEvent", {type:"keyDown", key:"Escape", code:"Escape", windowsVirtualKeyCode:27});
  assert.equal(await evaluate("document.activeElement.id"), "menu");
  await evaluate(el("language") + ".click(); " + el("theme") + ".click()");
  await waitFor(el("page-title")+".textContent === 'Overview' && document.documentElement.dataset.theme === 'light'", "English light theme");
  await screen("dashboard-light-en", 1440, 900);

  await goto("dns-setup");
  await waitFor(el("dns-setup-health") + ".textContent.includes('Simulation')", "DNS Setup Assistant marks simulation");
  assert.equal(await evaluate(el("dns-direct-command") + ".value"), "");
  assert.equal(await evaluate(el("dns-direct-select") + ".disabled"), true);
  assert.equal(await evaluate(el("dns-client-evidence") + ".disabled"), true);
  assert.equal(await evaluate("document.querySelector('[data-page=dns-setup]').textContent.includes('Windows 11')"), true);
  await goto("display");
  assert.equal(await evaluate(el("display-controls") + ".disabled"), true);
  assert.equal(await evaluate(el("display-run-diagnostic") + ".disabled"), true);
  assert.equal(await evaluate(el("display-font-pixels") + ".children.length"), 15);
  assert.equal(await evaluate(el("display-render-meta") + ".textContent"), "Waiting for a SLAVE sample");
  await evaluate(`document.querySelector('[data-page=display] details:has(#display-pattern)').open=true;
    ${el("display-pattern")}.value='6'; ${el("display-pattern")}.dispatchEvent(new Event('change'))`);
  await waitFor(el("display-preview")+".getContext('2d').getImageData(61,11,1,1).data[1] === 221", "TOTET diagnostic preview drew pixels");
  await evaluate(el("display-order") + ".value='3321'; " + el("display-order") + ".dispatchEvent(new Event('input'))");
  assert.equal(await evaluate(el("display-order") + ".getAttribute('aria-invalid')"),"true");

  await goto("peripherals");
  await waitFor(el("peripheral-status") + ".textContent.includes('V0.4')", "simulator labels telemetry unavailable");
  assert.equal(await evaluate(el("rgb-controls") + ".disabled"),true);
  assert.equal(await evaluate(el("iot-color-swatch") + ".hidden"),true);
  assert.equal(await evaluate(el("environment-values") + ".textContent.includes('°C')"),false);
  await goto("camera");
  await waitFor(el("v-state")+".textContent.includes('SIMULATION MODE')","vision unavailable safely");
  assert.equal(await evaluate(el("v-probe")+".matches(':disabled')"),true);
  await screen("vision-camera",1440,900);
  await goto("models");
  await screen("vision-models",390,844,true);
  assert.equal(await evaluate(el("v-list")+".children.length"),25);
  await goto("vision");
  await screen("vision-roi",390,844,true);
  await goto("bench");
  await goto("dataset");
  await screen("vision-dataset",1440,900);
  await goto("vision");
  assert.equal(await evaluate(el("v-ai")+".matches(':disabled')"),true);
  await goto("games");
  await waitFor(el("game-status") + ".textContent.includes('V0.4')", "game controls wait for an actual board");
  assert.equal(await evaluate(el("game-controls")+".disabled"),true);

  await goto("queries");
  await waitFor(el("query-table") + ".textContent.includes('No data yet')", "empty query log");
  await evaluate("location.hash = 'ota'");
  await waitFor("!" + el("unavailable") + ".hidden", "unsupported firmware update");
  await goto("wifi");
  await evaluate(el("scan") + ".click()");
  await waitFor(el("wifi-table") + ".textContent.includes('LAB-GUEST')", "simulated Wi-Fi scan");
  await evaluate(el("wifi-table") + ".querySelector('button').click()");
  await waitFor(el("config-form") + ".elements.wifi_ssid.value === 'TOTET-LAB'", "select Wi-Fi network");
  await cdp("Network.setBlockedURLs", {urls: [base + "/api/v1/system/status"]});
  await evaluate(el("refresh") + ".click()");
  await waitFor("!" + el("connection-error") + ".hidden", "API connection error");
  await cdp("Network.setBlockedURLs", {urls: []});
  await evaluate(el("retry") + ".click()");
  await waitFor(el("connection-error") + ".hidden", "API recovery");
  await goto("dns");
  await evaluate(el("query-form")+".requestSubmit("+el("query-form")+".querySelector('button'))");
  await waitFor(el("dns-result")+".textContent.includes('ads.example.test')", "simulated query");
  await evaluate(el("pause-form") + ".requestSubmit(" + el("pause-form") + ".querySelector('button'))");
  await waitFor("!" + el("resume-dns") + ".hidden", "timed pause");
  await evaluate(el("resume-dns") + ".click()");
  await waitFor(el("resume-dns") + ".hidden", "resume AdBlock");
  await goto("queries");
  await waitFor(el("query-table")+".textContent.includes('ads.example.test')", "query log");
  await evaluate(el("query-search") + ".value = 'missing'; " + el("query-search") + ".dispatchEvent(new Event('input'))");
  await waitFor(el("query-table") + ".textContent.includes('No data yet')", "query search filter");
  await evaluate(el("query-search") + ".value = ''; " + el("query-search") + ".dispatchEvent(new Event('input')); " + el("query-device") + ".value = '192.168.1.101'; " + el("query-device") + ".dispatchEvent(new Event('change')); " + el("query-range") + ".value = '300'; " + el("query-range") + ".dispatchEvent(new Event('change'))");
  await waitFor(el("query-table") + ".textContent.includes('ads.example.test')", "time and client filters");
  await goto("overview");
  await evaluate(el("quick-dns") + ".click()");
  await waitFor(el("quick-dns") + ".getAttribute('aria-pressed') === 'false'", "quick disable");
  await evaluate(el("quick-dns") + ".click()");
  await waitFor(el("quick-dns") + ".getAttribute('aria-pressed') === 'true'", "quick enable");
  await goto("blocks");
  await waitFor(el("rules-table") + ".textContent.includes('ads.example.test')", "initial rules");
  await evaluate("(() => { const form = " + el("import-form") + "; const transfer = new DataTransfer(); transfer.items.add(new File(['*.browser.test\\n'], 'rules.txt', {type:'text/plain'})); form.elements.file.files = transfer.files; form.requestSubmit(form.querySelector('button')); })()");
  await waitFor(el("rules-table") + ".textContent.includes('browser.test')", "atomic import from UI");
  assert.match(await evaluate(el("rules-summary") + ".querySelector('dd').textContent"), /^1 \/ 256$/);
  const fixture = [...Buffer.from("5443493100000001154845cf0000001b00000014001402747365742e726573776f72622e746361706d6f63", "hex")];
  await evaluate("(() => { const form = " + el("import-form") + "; const transfer = new DataTransfer(); transfer.items.add(new File([new Uint8Array(" + JSON.stringify(fixture) + ")], 'snapshot.tci', {type:'application/octet-stream'})); form.elements.file.files = transfer.files; form.requestSubmit(form.querySelector('button')); })()");
  await waitFor(el("rules-table") + ".textContent.includes('compact.browser.test')", "compact import");
  assert.equal(await evaluate(el("rules-summary") + ".querySelector('dd').textContent"), "1");
  await evaluate(el("rollback-list") + ".click()");
  await waitFor(el("rules-table") + ".textContent.includes('browser.test') && " + el("rollback-list") + ".hidden", "compact rollback");
  await goto("dns");
  await evaluate("(() => {const form=" + el("upstream-form") + ";form.closest('details').open=true;form.elements.source.value='manual';form.elements.source.dispatchEvent(new Event('change'));form.elements.primary.value='192.168.1.2';form.requestSubmit(form.querySelector('button'));})()");
  await waitFor(el("effective-upstreams") + ".textContent.includes('192.168.1.2')", "manual upstream configured");
  await evaluate("(() => {const form=" + el("upstream-form") + ";form.elements.source.value='dhcp';form.elements.source.dispatchEvent(new Event('change'));form.requestSubmit(form.querySelector('button'));})()");
  await waitFor(el("effective-upstreams") + ".textContent === '192.168.1.1'", "DHCP upstream restored");
  await goto("sim");
  await evaluate("document.querySelector('[data-scenario=upstream_down]').click()");
  await waitFor(el("signals")+".textContent.includes('Offline')", "upstream failure");
  await goto("overview");
  await screen("dashboard-upstream-offline", 1440, 900);
  await goto("sim");
  await evaluate("document.querySelector('[data-scenario=wifi_down]').click()");
  await waitFor("!" + el("wifi-error") + ".hidden", "Wi-Fi error banner");
  await evaluate("document.querySelector('[data-scenario=normal]').click()");
  await waitFor("!"+el("signals")+".textContent.includes('Offline')", "upstream recovery");
  await goto("settings");
  await waitFor(el("config-form")+".elements.hostname.value === 'totet-hub'", "configuration loaded");
  await evaluate(el("config-form")+".elements.hostname.value = 'totet-browser'; "+el("config-form")+".requestSubmit("+el("config-form")+".querySelector('button'))");
  await waitFor(el("config-msg")+".textContent.includes('saved')", "configuration saved");
  await goto("security");
  await evaluate(el("logout")+".click()");
  await waitFor("!"+el("auth")+".hidden", "logout");
  assert.deepEqual(errors, []);
  assert.deepEqual(external, []);
  console.log("PASS Edge setup, DNS query, pause, search and filters, quick toggle, blocklist import/rollback, upstream configuration, Wi-Fi scan and recovery, API and upstream recovery, logout, mobile menu, themes and offline assets.");
} finally {
  socket?.close();
  python.kill();
  edge.kill();
}

