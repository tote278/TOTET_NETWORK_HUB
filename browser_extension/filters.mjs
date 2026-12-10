export const SITES = ['truyenqqko.com', 'goctruyentranhvui41.com'];
export const SOURCE_CAP = 192_000;
const PROTECTED = [...SITES, 'i.hinhhinh.com', 'i178.truyenvua.com', 'ajax.googleapis.com', 'www.cloudflare.com'];
const BUILTIN = '||assets.yougetwhatyoupayfor.net^$image\n||mplmncb.com^$script,subdocument,popup';
const TYPES = {script:'script', image:'image', stylesheet:'stylesheet', font:'font', media:'media',
  subdocument:'sub_frame', xmlhttprequest:'xmlhttprequest', popup:'main_frame', ping:'ping'};
const BASIC_TYPES = ['script','image','sub_frame','xmlhttprequest','ping','media'];

function inTree(host, domain) { return host === domain || host.endsWith('.' + domain); }

export function readingSite(url) {
  try {
    const {hostname, protocol} = new URL(url);
    return /^https?:$/.test(protocol) ? SITES.find(site => inTree(hostname, site)) ?? null : null;
  } catch { return null; }
}

export function webHost(url) {
  try {
    const {hostname, protocol} = new URL(url);
    const valid = /^(?=.{1,253}$)(?:[a-z0-9](?:[a-z0-9-]{0,61}[a-z0-9])?\.)+[a-z][a-z0-9-]{0,62}$/;
    return /^https?:$/.test(protocol) && valid.test(hostname) ? hostname : null;
  } catch { return null; }
}

export function activeSites(preferences) {
  return [...SITES, ...Object.keys(preferences).filter(site => preferences[site]?.enabled &&
    !readingSite('https://' + site) && webHost('https://' + site) === site).slice(0,32)];
}

function scopes(text, delimiter, sites) {
  const names = text.toLowerCase().split(delimiter);
  return sites.filter(site => (!names.some(name => !name.startsWith('~')) ||
     names.some(name => !name.startsWith('~') && inTree(site,name))) &&
     !names.some(name => name.startsWith('~') && inTree(site,name.slice(1))));
}

function urlRule(line, preferences, id, sites) {
  const exception = line.startsWith('@@');
  const [filter, options = '', extra] = (exception ? line.slice(2) : line).split('$');
  const boundary = /^\|\|([a-z0-9.-]+)([\^/][\x21-\x7e]*)$/i.exec(filter);
  if (extra !== undefined || !boundary || filter.length > 256) return null;
  const host = boundary[1].toLowerCase();
  if (!host.includes('.') || (!exception && PROTECTED.some(domain => inTree(host,domain) || inTree(domain,host)))) return null;
  let initiators = sites;
  let domainType;
  const resourceTypes = [];
  for (const option of options.toLowerCase().split(',').filter(Boolean)) {
    if (option.startsWith('domain=')) initiators = scopes(option.slice(7),'|',sites);
    else if (option === 'third-party' || option === '3p') domainType = 'thirdParty';
    else if (Object.hasOwn(TYPES,option)) resourceTypes.push(TYPES[option]);
    else return null;
  }
  const enabled = initiators.filter(site => !preferences[site]?.paused);
  if (!enabled.length) return false;
  const condition = {urlFilter:filter, initiatorDomains:enabled,
    resourceTypes:[...new Set(resourceTypes.length ? resourceTypes : BASIC_TYPES)]};
  const excluded = Object.keys(preferences).filter(site => preferences[site]?.paused && webHost('https://' + site) === site);
  if (excluded.length) condition.excludedInitiatorDomains = excluded;
  if (domainType) condition.domainType = domainType;
  return {id, priority: exception ? 2 : 1, action:{type:exception ? 'allow' : 'block'}, condition};
}

export function selectorAllowed(value) {
  return typeof value === 'string' && value.length > 0 && value.length <= 180 &&
    !/[{}\x00-\x1f]/.test(value) && !/:(?:has|matches|xpath)\(/i.test(value);
}

export function compileShield(source, preferences = {}) {
  if (typeof source !== 'string' || source.length > SOURCE_CAP) throw new Error('Danh sách vượt giới hạn.');
  const sites = activeSites(preferences);
  const network = [], seen = new Set();
  const hide = Object.fromEntries(sites.map(site => [site, new Set()]));
  const keep = Object.fromEntries(sites.map(site => [site, new Set()]));
  for (const line of BUILTIN.split('\n')) {
    const rule = urlRule(line,preferences,network.length+1,SITES);
    if (rule) network.push(rule);
  }
  let rejected = 0;
  for (const raw of source.split(/\r?\n/)) {
    const line = raw.trim();
    if (!line || /^[!\[]/.test(line) || seen.has(line)) continue;
    seen.add(line);
    const cosmetic = /^(.*?)(#@#|##)(.*)$/.exec(line);
    if (cosmetic) {
      const targets = cosmetic[1] ? scopes(cosmetic[1],',',sites) : sites;
      const selector = cosmetic[3].trim();
      if (!selectorAllowed(selector) || !targets.length) { ++rejected; continue; }
      for (const site of targets) {
        const items = (cosmetic[2] === '##' ? hide : keep)[site];
        if (items.size < 96) items.add(selector);
      }
      continue;
    }
    const rule = urlRule(line,preferences,network.length+1,sites);
    if (rule && network.length < 1000) network.push(rule);
    else if (rule !== false) ++rejected;
  }
  const cosmetic = Object.fromEntries(sites.map(site => [site,[...hide[site]].filter(rule => !keep[site].has(rule))]));
  return {network,cosmetic,rejected};
}
