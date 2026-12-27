// Exercise the original content-visibility fixture with the 1,000 records
// from web/tests/list-decl-browser.test.mjs. Both HTTP responses are local.
import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { readFileSync } from 'node:fs';
import { chromium } from 'playwright-core';

execFileSync('make', ['-s', 'web', 'APP=../apps/web-fixture/long-list/app.contract'], {stdio:'inherit'});
const html = readFileSync('build/web/index.html');
const rows = Array.from({length:1000}, (_, i) => ({
  id: String(i), order: i, code: 'ROW-' + String(i).padStart(4, '0'),
  title: 'Catalog item ' + i, owner: 'Ops', category: 'Tools', status: 'Ready',
  amount: '$' + (10 + i % 90) + '.00', tall: i % 4 === 0,
}));
const browser = await chromium.launch({executablePath:process.env.CHROMIUM_PATH});
const page = await browser.newPage({viewport:{width:1280,height:800}, serviceWorkers:'block'});
const errors = [];
page.on('pageerror',e => errors.push(String(e)));
page.setDefaultTimeout(15000);
let requests = 0, records = rows;
await page.route('**/*', route => {
  const url = route.request().url();
  if (url === 'https://exact.test/') return route.fulfill({contentType:'text/html', body:html});
  if (url === 'https://long-list.example/rows') {
    requests++;
    return route.fulfill({json:records, headers:{'access-control-allow-origin':'https://exact.test'}});
  }
  if (url === 'https://exact.test/detail/950') return route.fulfill({contentType:'text/html',body:'<h1>Detail</h1>'});
  return route.abort();
});
const byId = id => page.getByTestId(id);
const count = async n => {
  await page.waitForFunction(n => document.querySelectorAll('[data-testid^="row-"]').length === n, n);
  assert.equal(await byId('count').textContent(), String(n));
};
const first = async n => assert.equal(await byId('list').locator(':scope > :first-child').getAttribute('id'), 'row-' + n);
try {
  await page.goto('https://exact.test/');
  await count(1000);
  await first(0);
  const far = byId('row-950');
  assert.equal(await far.getAttribute('href'), '/detail/950');
  assert.deepEqual(await far.evaluate(el => {
    const css = getComputedStyle(el);
    return [css.contentVisibility,css.containIntrinsicHeight,css.height,css.display];
  }), ['auto','auto 36px','36px','grid']);
  assert.equal(await byId('list').evaluate(el => el.scrollHeight),36000);
  await far.evaluate(el => el.scrollIntoView({block:'center'}));
  await page.waitForFunction(() => scrollY > 30000);
  assert.equal(await byId('header').evaluate(el => el.getBoundingClientRect().top),0);
  await page.evaluate(() => scrollTo(0,0));
  const original = await far.elementHandle();
  await byId('reverse').click();
  await first(999);
  assert.equal(await far.evaluate((el, original) => el === original, original), true);
  await byId('filter').fill('CATALOG ITEM 9');
  await count(111);
  await first(999);
  await byId('filter').fill('row-0950');
  await count(1);
  await first(950);
  await byId('filter').fill('');
  await count(1000);
  await first(999);
  await byId('reverse').click();
  await first(0);
  assert.equal(await page.evaluate(() => {
    if (!window.find('Catalog item 950')) return null;
    const selected = getSelection().anchorNode?.parentElement?.closest('a')?.id;
    getSelection().removeAllRanges();
    scrollTo(0,0);
    return selected;
  }),'row-950');
  await byId('jump-950').click();
  await page.waitForURL('https://exact.test/#row-950');
  await page.waitForFunction(() => scrollY > 30000 && Math.abs(document.getElementById('row-950').getBoundingClientRect().top) < 1);
  await page.evaluate(() => scrollTo(0,0));
  await byId('focus-950').click();
  await page.waitForFunction(() => document.activeElement.id === 'row-950' && scrollY > 30000);
  await far.click();
  await page.waitForURL('https://exact.test/detail/950');
  assert.equal(await page.locator('h1').textContent(), 'Detail');
  assert.equal(requests,1);
  // Sorting by a non-unique key must keep the source order within ties.
  records = rows.map((row,i) => ({...row,order:i%7}));
  await page.goto('https://exact.test/');
  await count(1000);
  await byId('reverse').click();
  const ids = await byId('list').evaluate(el => Array.from(el.children, row => row.id));
  assert.deepEqual(ids,[...records].sort((a,b)=>b.order-a.order).map(row=>'row-'+row.id));
  assert.equal(requests,2);
  assert.deepEqual(errors,[]);
  console.log('long-list: 1000 rows, layout, order, filters, anchors, focus and navigation passed');
} catch (e) {
  console.error(errors, requests, page.url(), await page.evaluate(() => [document.body.innerText.slice(0,160), document.activeElement?.id, scrollY]));
  throw e;
} finally {
  await browser.close();
}
