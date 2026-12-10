import assert from 'node:assert/strict';
import {spawn} from 'node:child_process';
import {createServer} from 'node:http';
import {mkdir,mkdtemp,readFile} from 'node:fs/promises';
import {resolve,join} from 'node:path';
import {setTimeout as delay} from 'node:timers/promises';

const sites = ['truyenqqko.com','goctruyentranhvui41.com'];
const ad = 'assets.yougetwhatyoupayfor.net';
const live = process.argv.includes('--live-readers');
const shield = !live || !process.argv.includes('--without-shield');
const pixel = Buffer.from('R0lGODlhAQABAIAAAAAAAP///yH5BAEAAAAALAAAAAABAAEAAAIBRAA7','base64');
let adHits = 0;
const server = createServer((req,res) => {
  if (req.headers.host.split(':')[0]===ad) ++adHits;
  if (req.url.endsWith('.gif')) { res.writeHead(200,{'Content-Type':'image/gif'}); return res.end(pixel); }
  res.writeHead(200,{'Content-Type':'text/html; charset=utf-8'});
  res.end(`<!DOCTYPE html><title>Chapter fixture</title><article><h1>${req.url}</h1><img id="page" src="/page.gif" alt="Page"><a id="next" href="/chapter-2">Next</a><div style="height:4000px"></div><img id="lazy" loading="lazy" src="/lazy.gif" alt="Lazy page"></article><img id="ad" src="http://${ad}:${server.address().port}/ad.gif" alt="Ad">`);
});
await new Promise((resolve,reject) => { server.once('error',reject); server.listen(0,'127.0.0.1',resolve); });
const edgeExe = process.env.TOTET_EDGE_PATH ?? join(process.env['ProgramFiles(x86)'],'Microsoft','Edge','Application','msedge.exe');
const extension = resolve('browser_extension');
await mkdir('.local',{recursive:true});
const profile = resolve(await mkdtemp('.local/shield-edge-'));
const mapping = [...sites,ad].map(site => `MAP ${site} 127.0.0.1`).join(',');
const browser = spawn(edgeExe,['--headless=new','--disable-background-networking','--no-first-run','--no-proxy-server',
  ...(shield ? [`--load-extension=${extension}`,`--disable-extensions-except=${extension}`] : ['--disable-extensions']),
  ...(live ? [] : [`--host-resolver-rules=${mapping}`]),
  '--remote-debugging-port=0',`--user-data-dir=${profile}`,'about:blank'],{stdio:'ignore',windowsHide:true});
let socket;

async function until(work) {
  for (let attempt=0;attempt<65;attempt++) {
    try { const result=await work(); if (result) return result; } catch { /* Startup is asynchronous. */ }
    await delay(100);
  }
  throw new Error('Fixture did not reach its expected state.');
}

try {
  const port=await until(async () => (await readFile(join(profile,'DevToolsActivePort'),'utf8')).split(/\r?\n/)[0]);
  const targets=await (await fetch(`http://127.0.0.1:${port}/json/list`)).json();
  socket=new WebSocket(targets.find(target=>target.type==='page').webSocketDebuggerUrl);
  await new Promise((resolve,reject)=>{ socket.addEventListener('open',resolve,{once:true}); socket.addEventListener('error',reject,{once:true}); });
  let next=0;
  const pending=new Map();
  const denied = new Set();
  const mediaHosts = ['i178.truyenvua.com','i.hinhhinh.com','avatar.truyenvua.com','www.gstatic.com','ajax.googleapis.com'];
  socket.addEventListener('message',event=>{
    const frame=JSON.parse(event.data);
    if (frame.method==='Fetch.requestPaused') {
      const {requestId,request,resourceType}=frame.params;
      const {hostname,protocol}=new URL(request.url);
      const firstParty=sites.some(site=>hostname===site || hostname.endsWith('.'+site));
      const permitted=/^https?:$/.test(protocol) && (firstParty || (resourceType!=='Document' && mediaHosts.includes(hostname)));
      if (!permitted && hostname) denied.add(hostname);
      void call(permitted?'Fetch.continueRequest':'Fetch.failRequest',permitted?{requestId}:{requestId,errorReason:'BlockedByClient'}).catch(()=>{});
    }
    if (!pending.has(frame.id)) return;
    const {resolve,reject,timer}=pending.get(frame.id);
    clearTimeout(timer); pending.delete(frame.id);
    if (frame.error) reject(new Error(frame.error.message));
    else resolve(frame.result);
  });
  function call(method,params={}) {
    const id=++next;
    return new Promise((resolve,reject)=>{
      const timer=setTimeout(()=>{ pending.delete(id); reject(new Error(method+' timed out')); },5000);
      pending.set(id,{resolve,reject,timer}); socket.send(JSON.stringify({id,method,params}));
    });
  }
  async function evaluate(expression) { return (await call('Runtime.evaluate',{expression,returnByValue:true})).result.value; }
  if (shield) await until(async () => (await (await fetch(`http://127.0.0.1:${port}/json/list`)).json()).some(target =>
    target.url.startsWith('chrome-extension://') && target.url.endsWith('/worker.mjs')));
  await delay(350);
  if (live) {
    await call('Fetch.enable',{patterns:[{urlPattern:'http*',requestStage:'Request'}]});
    const samples = [
      ['https://truyenqqko.com/truyen-tranh/nga-lao-ma-than-10514-chap-342','/truyen-tranh/nga-lao-ma-than-10514-chap-341'],
      ['https://goctruyentranhvui41.com/truyen/thich-khach-nay-quang-minh-loi-lac/chuong-35','/truyen/thich-khach-nay-quang-minh-loi-lac/chuong-34'],
    ];
    for (const [first,chapter] of samples) {
      const check=[];
      for (const url of [first,new URL(chapter,first).href]) {
        await call('Page.navigate',{url});
        await until(()=>evaluate(`location.pathname===${JSON.stringify(new URL(url).pathname)} && !!document.body`));
        const marker = `(() => [...document.images].filter(i => i.naturalWidth >= 300 && i.naturalHeight >= 300).length)()`;
        await until(()=>evaluate(marker)).catch(()=>{});
        const before=await evaluate(marker);
        const lazy=await evaluate(`(() => {const images=[...document.images];const item=images.find(i=>!i.naturalWidth && (i.loading==='lazy'||i.hasAttribute('data-original')||i.hasAttribute('data-src'))); if(item){item.scrollIntoView(); return true;} window.scrollBy(0,innerHeight*2); return false;})()`);
        await delay(1300);
        check.push({chapter:new URL(url).pathname.split('/').at(-1),loadedBefore:before,loadedAfterScroll:await evaluate(marker),lazyCandidate:!!lazy});
      }
      console.log(JSON.stringify({host:new URL(first).hostname,shield,chapters:check,restrictedHostCount:denied.size}));
    }
    process.exitCode=0;
  } else {
  for (const site of sites) {
    await call('Page.navigate',{url:`http://${site}:${server.address().port}/chapter-1`});
    await until(()=>evaluate("location.pathname==='/chapter-1' && document.getElementById('page')?.naturalWidth===1"));
    await evaluate("document.getElementById('lazy').scrollIntoView()");
    await until(()=>evaluate("document.getElementById('lazy')?.naturalWidth===1 && document.getElementById('ad')?.complete"));
    assert.equal(await evaluate("document.getElementById('ad').naturalWidth"),0);
    await evaluate("document.getElementById('next').click()");
    await until(()=>evaluate("location.pathname==='/chapter-2' && document.getElementById('page')?.naturalWidth===1"));
  }
  assert.equal(adHits,0);
  console.log('PASS Edge isolated extension, DNR, chapter navigation, page images and lazy loading on both local reader fixtures.');
  }
} finally {
  socket?.close();
  browser.kill();
  server.close();
}
