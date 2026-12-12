const fields = id => document.getElementById(id);
const fragment = location.hash.slice(1);
if (fragment) {
  sessionStorage.setItem("totet-panel", fragment);
  history.replaceState(null, "", "/");
}
const headers = {"X-TOTET-Panel": sessionStorage.getItem("totet-panel") || ""};
let preview = "", busy = false, initialized = false, repairing = false;

async function request(path, body) {
  const response = await fetch(path, body ? {
    method:"POST", headers:{...headers, "Content-Type":"application/json"}, body:JSON.stringify(body)
  } : {headers, cache:"no-store"});
  if (!response.ok) {
    const value = await response.json();
    throw Error(value.error);
  }
  return response;
}

async function poll() {
  try {
    const state = await (await request("/status")).json();
    const {settings, stats} = state;
    fields("status").textContent = state.message;
    fields("pair").hidden = state.paired && !repairing;
    fields("camera").hidden = !state.paired;
    if (!initialized) {
      for (const [id,name] of Object.entries(state.models)) fields("model").add(new Option(name,id));
      fields("model").value = settings.model;
      fields("fps").value = settings.fps;
      fields("startup").checked = settings.startup;
      fields("resume").checked = settings.resume_ai;
      initialized = true;
    }
    if (settings.ip && /^\d+\.\d+\.\d+\.\d+$/.test(settings.ip)) fields("hub").href = "http://"+settings.ip+"/";
    fields("start").disabled = busy || state.wanted;
    fields("stop").disabled = busy || !state.wanted;
    fields("ai").disabled = busy || !stats.running || (state.ai && stats.selected === Number(fields("model").value));
    fields("metrics").textContent = stats.running ? [
      (stats.fps || 0).toFixed(1)+" FPS",
      stats.selected ? state.models[stats.selected]+" · "+stats.ai_runs+" lượt trên S3" : ""
    ].filter(Boolean).join(" · ") : "";
    fields("diagnostics").textContent = [
      "MASTER " + (settings.ip || "—"), "Bridge "+(state.local || "—"),
      "TCP 8765", stats.run_us ? (stats.run_us/1000).toFixed(1)+" ms inference" : ""
    ].filter(Boolean).join(" · ");
    const layer = state.preview.result ? "result" : "frame";
    const seq = state.preview[layer];
    if (!state.wanted || !seq) {
      if (preview) URL.revokeObjectURL(fields("preview").src);
      fields("preview").hidden = true;
      preview = "";
    } else if (preview !== layer+seq) {
      const blob = await (await request("/"+layer)).blob();
      if (preview) URL.revokeObjectURL(fields("preview").src);
      fields("preview").src = URL.createObjectURL(blob);
      fields("preview").hidden = false;
      preview = layer+seq;
    }
  } catch (error) {
    fields("status").textContent = error.message;
  }
  setTimeout(poll, 500);
}

async function act(action, data={}) {
  if (busy) return;
  busy = true;
  fields("error").textContent = "";
  try {
    await request("/control",{action,...data});
    if (action === "pair") repairing = false;
  } catch (error) {
    fields("error").textContent = error.message;
  } finally {
    busy = false;
  }
}

fields("pair").addEventListener("submit", event => {
  event.preventDefault();
  const password = fields("password").value;
  fields("password").value = "";
  void act("pair",{password});
});
fields("start").onclick = () => act("start");
fields("stop").onclick = () => act("stop");
fields("model").onchange = () => act("model",{model:Number(fields("model").value)});
fields("ai").onclick = () => act("ai",{model:Number(fields("model").value)});
fields("repair").onclick = () => { repairing = true; fields("pair").hidden = false; fields("password").focus(); };
fields("save").onclick = () => act("settings",{
  startup:fields("startup").checked, resume_ai:fields("resume").checked, fps:Number(fields("fps").value)
});
void poll();
