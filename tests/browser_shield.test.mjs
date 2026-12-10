import assert from 'node:assert/strict';
import test from 'node:test';
import {compileShield, readingSite} from '../browser_extension/filters.mjs';

test('ABPVN subset scopes requests and honors exceptions', () => {
  const source = [
    '||cdn.example/banner.js$script,domain=truyenqqko.com',
    '@@||cdn.example/legit.js$script,domain=truyenqqko.com',
    '||st.truyenqqko.com^',
    '||popup.example^$popup,third-party',
    '||cdn.example^$redirect=example.js',
    'truyenqqko.com##.banner',
    'truyenqqko.com#@#.banner',
    'goctruyentranhvui41.com##.sidebar-promo',
  ].join('\n');
  const result = compileShield(source, {'goctruyentranhvui41.com': {paused: true}});
  assert.equal(result.network.filter(rule => rule.condition.urlFilter.startsWith('||cdn.example/')).length, 2);
  assert.deepEqual(result.network.find(rule => rule.action.type === 'allow').condition.initiatorDomains, ['truyenqqko.com']);
  assert.ok(result.network.some(rule => rule.condition.urlFilter === '||popup.example^' &&
      rule.condition.resourceTypes.includes('main_frame')));
  assert.deepEqual(result.cosmetic, {'truyenqqko.com': [], 'goctruyentranhvui41.com': ['.sidebar-promo']});
  assert.equal(result.rejected, 2);
  assert.ok(result.network.every(rule => !rule.condition.initiatorDomains.includes('goctruyentranhvui41.com')));
});

test('General sites are explicit and never inherit reader-only built-ins', () => {
  const filters = '||ad.example/ads.js$script\nportal.example##.ad\nother.example##.wrong';
  const options = {'portal.example': {enabled:true}};
  const result = compileShield(filters,options);
  assert.deepEqual(result.cosmetic['portal.example'], ['.ad']);
  assert.ok(result.network.find(r => r.condition.urlFilter === '||ad.example/ads.js').condition.initiatorDomains.includes('portal.example'));
  assert.ok(result.network.filter(r => r.condition.urlFilter.includes('mplmncb.com'))
    .every(r => !r.condition.initiatorDomains.includes('portal.example')));
  assert.equal(compileShield(filters,{'portal.example': {enabled:true,paused:true}}).network.some(r =>
    r.condition.initiatorDomains.includes('portal.example')), false);
});

test('verified built-in rules only target readers and never open popup code', () => {
  assert.equal(readingSite('https://truyenqqko.com/chapter-1'), 'truyenqqko.com');
  assert.equal(readingSite('https://truyenqqko.com.invalid/'), null);
  assert.equal(readingSite('chrome://settings/'), null);
  const {network} = compileShield('');
  assert.ok(network.some(rule => rule.condition.urlFilter === '||assets.yougetwhatyoupayfor.net^'));
  assert.ok(network.every(rule => rule.action.type === 'block' && rule.condition.initiatorDomains.length === 2));
});
