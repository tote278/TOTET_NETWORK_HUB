(() => {
  if (globalThis.totetReaderLoaded) return;
  globalThis.totetReaderLoaded = true;
  const hostname = location.hostname;
  const reading = ['truyenqqko.com','goctruyentranhvui41.com'].find(host => hostname === host || hostname.endsWith('.' + host));
  let site = reading ?? hostname;
  const protectedContent = 'img,picture,video,canvas,article,main,nav,form';
  const hidden = new Map();
  let preferences = {}, cosmetic = {}, timer, observer, picker;

  function safe(element) {
    return element instanceof HTMLElement && element !== document.body && element !== document.documentElement &&
      !element.matches(protectedContent) && !element.querySelector(protectedContent);
  }

  function reconcile() {
    const current = preferences[site] ?? {};
    document.documentElement.classList.toggle('totet-reading', !!reading && !!current.reading && !current.paused);
    const wanted = new Set();
    if (!current.paused) {
      const selectors = [...(cosmetic[site] ?? []), ...(current.picked ?? [])];
      for (const selector of selectors) {
        if (wanted.size >= 200) break;
        try {
          for (const element of document.querySelectorAll(selector)) {
            if (safe(element)) wanted.add(element);
            if (wanted.size >= 200) break;
          }
        } catch { /* Invalid user selector. */ }
      }
    }
    for (const [element, prior] of hidden) {
      if (wanted.has(element)) continue;
      if (element.style.getPropertyValue('display') === 'none' && element.style.getPropertyPriority('display') === 'important') {
        if (prior[0]) element.style.setProperty('display',...prior);
        else element.style.removeProperty('display');
      }
      hidden.delete(element);
    }
    for (const element of wanted) {
      if (hidden.has(element)) continue;
      hidden.set(element,[element.style.getPropertyValue('display'),element.style.getPropertyPriority('display')]);
      element.style.setProperty('display','none','important');
    }
  }

  async function refresh() {
    ({preferences={},cosmetic={}} = await chrome.storage.local.get(['preferences','cosmetic']));
    site = reading ?? Object.keys(preferences).filter(host => preferences[host]?.enabled &&
      (hostname === host || hostname.endsWith('.' + host))).sort((a,b) => b.length-a.length)[0] ?? hostname;
    reconcile();
    const active = !preferences[site]?.paused && ((cosmetic[site] ?? []).length || (preferences[site]?.picked ?? []).length);
    observer?.disconnect();
    if (!active) return;
    observer ??= new MutationObserver(() => {
      if (timer) return;
      timer = setTimeout(() => { timer = undefined; reconcile(); },250);
    });
    observer.observe(document.body,{childList:true,subtree:true});
  }

  function selectorFor(element) {
    const pieces = [];
    while (element && element !== document.body && pieces.length < 7) {
      if (element.id && document.getElementById(element.id) === element) {
        pieces.unshift('#' + CSS.escape(element.id));
        return pieces.join(' > ');
      }
      const siblings = [...element.parentElement.children].filter(other => other.localName === element.localName);
      pieces.unshift(`${element.localName}:nth-of-type(${siblings.indexOf(element)+1})`);
      element = element.parentElement;
    }
    return element === document.body ? 'body > ' + pieces.join(' > ') : null;
  }

  function startPicker() {
    if (picker || preferences[site]?.paused) return;
    picker = new AbortController();
    const banner = document.createElement('div');
    banner.className = 'totet-picker-banner';
    banner.textContent = 'Chọn phần tử cần ẩn · Esc để hủy';
    document.body.append(banner);
    let hover = null;
    const listen = {capture:true,signal:picker.signal};
    function stop() {
      hover?.classList.remove('totet-picker-target');
      banner.remove();
      picker.abort();
      picker = null;
    }
    document.addEventListener('pointerover', event => {
      hover?.classList.remove('totet-picker-target');
      hover = safe(event.target) ? event.target : null;
      hover?.classList.add('totet-picker-target');
    },listen);
    document.addEventListener('click', event => {
      event.preventDefault();
      event.stopImmediatePropagation();
      const selector = safe(event.target) && selectorFor(event.target);
      if (!selector) { banner.textContent = 'Phần tử này chứa nội dung cần bảo vệ. Chọn phần tử khác hoặc Esc.'; return; }
      stop();
      void chrome.runtime.sendMessage({type:'pick',selector});
    },listen);
    document.addEventListener('keydown', event => { if (event.key === 'Escape') stop(); },listen);
  }

  void refresh();
  chrome.storage.onChanged.addListener((changes,area) => {
    if (area === 'local' && (changes.cosmetic || changes.preferences)) void refresh();
  });
  chrome.runtime.onMessage.addListener((message, sender) => {
    if (sender.id === chrome.runtime.id && message?.type === 'start-picker') startPicker();
  });
})();
