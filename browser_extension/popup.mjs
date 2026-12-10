import {activeSites, readingSite, webHost, SOURCE_CAP} from './filters.mjs';

const ui = Object.fromEntries(Array.from(document.querySelectorAll('[id]'), node => [node.id,node]));
const [tab] = await chrome.tabs.query({active:true,currentWindow:true});
const {rulesText='', preferences={}, summary={}} = await chrome.storage.local.get(['rulesText','preferences','summary']);
const host = webHost(tab?.url);
const reader = readingSite(tab?.url);
const site = reader ?? activeSites(preferences).filter(domain =>
  host === domain || host?.endsWith('.' + domain)).sort((a,b) => b.length-a.length)[0];
ui.site.textContent = site ?? host ?? 'Mở một website để điều chỉnh bộ lọc.';
ui.enable.hidden = !!site || !host;
ui.rules.value = rulesText;
ui.paused.checked = !!preferences[site]?.paused;
ui.reading.checked = !!preferences[site]?.reading;
for (const key of ['paused','reading','pick','clear']) ui[key].disabled = !site;
ui.reading.disabled = !reader;

function status(value) {
  ui.message.textContent = value.error ?? `${value.network ?? 0} rule mạng · ${value.rejected ?? 0} dòng bỏ qua`;
}
async function apply(message) {
  try { status(await chrome.runtime.sendMessage(message)); }
  catch { status({error:'Extension chưa sẵn sàng. Vui lòng mở lại.'}); }
}
status(summary);
ui.enable.addEventListener('click', async () => {
  try {
    if (!await chrome.permissions.request({origins:[`*://*.${host}/*`]})) return;
    const reply = await chrome.runtime.sendMessage({type:'enable',site:host});
    if (!reply.ok) { status(reply); return; }
    await chrome.scripting.insertCSS({target:{tabId:tab.id},files:['reader.css']});
    await chrome.scripting.executeScript({target:{tabId:tab.id},files:['reader.js']});
    location.reload();
  } catch (error) { status({error:error.message}); }
});
for (const key of ['paused','reading']) ui[key].addEventListener('change', () =>
  void apply({type:'site',site,paused:ui.paused.checked,reading:ui.reading.checked}));
ui.pick.addEventListener('click', async () => {
  try { await chrome.tabs.sendMessage(tab.id,{type:'start-picker'}); window.close(); }
  catch { status({error:'Tải lại tab đọc truyện để mở bộ chọn.'}); }
});
ui.clear.addEventListener('click', () => void apply({type:'clear-picked',site}));
ui.save.addEventListener('click', () => void apply({type:'save',text:ui.rules.value}));
ui.file.addEventListener('change', async () => {
  const [file] = ui.file.files;
  if (!file) return;
  if (file.size > SOURCE_CAP) { status({error:'Tệp vượt giới hạn 192 KB.'}); return; }
  ui.rules.value = await file.text();
  status({error:'Tệp đã nạp. Chọn Áp dụng rule để lưu.'});
});
