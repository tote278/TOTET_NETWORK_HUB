import {SITES, activeSites, compileShield, readingSite, selectorAllowed, webHost} from './filters.mjs';

let queue = Promise.resolve();

async function applyScripts(preferences) {
  const sites = activeSites(preferences).filter(site => !SITES.includes(site));
  const matches = sites.map(site => `*://*.${site}/*`);
  const existing = await chrome.scripting.getRegisteredContentScripts({ids:['totet-general']});
  if (existing.length) {
    if (matches.length) await chrome.scripting.updateContentScripts([{id:'totet-general',matches}]);
    else await chrome.scripting.unregisterContentScripts({ids:['totet-general']});
  } else if (matches.length) {
    await chrome.scripting.registerContentScripts([{id:'totet-general',matches,js:['reader.js'],css:['reader.css'],runAt:'document_idle'}]);
  }
}

async function update(message, sender) {
  const {rulesText = '', preferences = {}} = await chrome.storage.local.get(['rulesText','preferences']);
  let text = rulesText;
  if (message.type === 'save') {
    if (sender.tab) throw new Error('Hãy lưu bộ lọc từ bảng điều khiển.');
    text = message.text;
  }
  if (message.type === 'site') {
    if (sender.tab || !activeSites(preferences).includes(message.site)) throw new Error('Website ngoài phạm vi.');
    preferences[message.site] = {...preferences[message.site], paused:!!message.paused, reading:!!message.reading};
  }
  if (message.type === 'enable') {
    const site = message.site;
    if (sender.tab || webHost('https://' + site) !== site ||
        !await chrome.permissions.contains({origins:[`*://*.${site}/*`]})) throw new Error('Chưa có quyền website này.');
    if (!preferences[site]?.enabled && activeSites(preferences).length >= 32 + SITES.length) {
      throw new Error('Đã đạt giới hạn 32 website bổ sung.');
    }
    preferences[site] = {...preferences[site],enabled:true,paused:false};
  }
  if (message.type === 'pick') {
    const url = sender.url ?? sender.tab?.url;
    const host = webHost(url);
    const site = readingSite(url) ?? activeSites(preferences)
      .filter(domain => host === domain || host?.endsWith('.' + domain)).sort((a,b) => b.length-a.length)[0];
    if (!site || !selectorAllowed(message.selector)) throw new Error('Không lưu được phần tử.');
    const config = preferences[site] ?? {};
    config.picked = [...new Set([...(config.picked ?? []), message.selector])].slice(-40);
    preferences[site] = config;
  }
  if (message.type === 'clear-picked') {
    if (sender.tab || !activeSites(preferences).includes(message.site)) throw new Error('Website ngoài phạm vi.');
    preferences[message.site] = {...preferences[message.site], picked:[]};
  }
  for (const site of activeSites(preferences)) {
    if (!SITES.includes(site) && !await chrome.permissions.contains({origins:[`*://*.${site}/*`]})) {
      preferences[site].enabled = false;
    }
  }
  const compiled = compileShield(text,preferences);
  await applyScripts(preferences);
  const previous = await chrome.declarativeNetRequest.getDynamicRules();
  await chrome.declarativeNetRequest.updateDynamicRules({removeRuleIds:previous.map(row => row.id), addRules:compiled.network});
  const summary = {network:compiled.network.length,rejected:compiled.rejected};
  await chrome.storage.local.set({rulesText:text,preferences,cosmetic:compiled.cosmetic,summary});
  return {ok:true,...summary};
}

function enqueue(message, sender = {}) {
  const job = queue.then(() => update(message,sender));
  queue = job.catch(() => {});
  return job;
}

chrome.runtime.onInstalled.addListener(() => void enqueue({type:'sync'}));
chrome.runtime.onStartup.addListener(() => void enqueue({type:'sync'}));
chrome.permissions.onRemoved.addListener(() => void enqueue({type:'sync'}));
chrome.runtime.onMessage.addListener((message,sender,reply) => {
  if (!['save','site','enable','pick','clear-picked'].includes(message?.type)) return false;
  enqueue(message,sender).then(reply,error => reply({ok:false,error:error.message}));
  return true;
});
