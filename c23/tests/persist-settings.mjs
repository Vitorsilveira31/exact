// Run with Bun after make web APP=tests/persist/app.contract. Republish the
// same Wasm with different settings, as a replacement app on the same origin.
import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { mkdtempSync, rmSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { chromium } from 'playwright-core';
import { settingsPlan } from '../web/settings.mjs';

const source = mkdtempSync('build/setting-');
const app = {id: 'dev.exact.persist'};
const slots = {
  tip: {from: [{key:'malformed'}, {key:'wrong'}, {key:'old',path:['user','tip']}]},
  units: {scope:'window', from:[{key:'old-units'}]},
  saved: {},
};
function publish(web_settings) {
  writeFileSync(join(source, 'app.json'), JSON.stringify({app, web_settings}));
  const result = spawnSync(process.execPath, ['web/shell.mjs', join(source, 'app.contract')], {encoding:'utf8'});
  assert.equal(result.status, 0, result.stderr);
  return result.stdout;
}

let first, rebuilt, next;
try {
  for (const config of [
    {version:0,slots}, {version:1,slots:{}}, {version:1,slots,namespace:'invalid:'},
    {version:1,slots:{zero:{}}}, {version:1,slots:{tip:{scope:'session'}}},
    {version:1,slots:{tip:{from:[{key:'exact:settings:reserved'}]}}},
    {version:1,slots:{tip:{from:[{key:'old',path:[0]}]}}},
    {version:1,slots,unknown:true},
  ]) assert.throws(() => settingsPlan({app, web_settings:config}, Object.keys(slots)), /web_settings/);
  first = publish({version:1,slots});
  rebuilt = publish({version:1,namespace:app.id,slots:{tip:{},units:{scope:'window'},saved:{}}});
  next = publish({version:2,namespace:app.id,slots:{tip:{},units:{scope:'window'},saved:{}}});
} finally {
  rmSync(source, {recursive:true});
}

const browser = await chromium.launch({executablePath:process.env.CHROMIUM_PATH});
try {
  const context = await browser.newContext();
  const errors = [];
  context.on('weberror', event => errors.push(event.error()));
  context.setDefaultTimeout(10000);
  const url = 'https://settings.invalid/';
  const docs = new Map([['seed','<!doctype html>'], ['first',first], ['rebuild',rebuilt], ['next',next]]);
  await context.route(url + '*', route => route.fulfill({
    contentType:'text/html', body:docs.get(route.request().url().slice(url.length)),
  }));
  const page = await context.newPage();
  const peer = await context.newPage();
  const prefix = 'exact:settings:dev.exact.persist:1:';
  const current = (tab, text) => tab.getByText(text, {exact:true}).waitFor();
  const value = (key, tab = false) => page.evaluate(([key, tab]) =>
    (tab ? sessionStorage : localStorage).getItem(key), [prefix + key, tab]);
  await page.goto(url + 'seed');
  await page.evaluate(() => {
    localStorage.setItem('malformed', '{');
    localStorage.setItem('wrong', 'true');
    localStorage.setItem('old', JSON.stringify({user:{tip:30}}));
    localStorage.setItem('old-units', '"shared"');
    sessionStorage.setItem('old-units', '"km"');
  });
  await page.goto(url + 'first');
  await current(page, '30% km false 1 0');
  assert.equal(await value('tip'), null);
  assert.equal(await value('tip:import'), '30');
  assert.equal(await value('units:import', true), '"km"');
  assert.equal(await value('units:import'), null);
  await page.evaluate(() => localStorage.setItem('old', JSON.stringify({user:{tip:50}})));
  await page.reload();
  await current(page, '30% km false 1 0');
  await peer.goto(url + 'rebuild');
  await current(peer, '30% C false 1 0');
  await page.getByTestId('units').fill('m');
  await page.getByTestId('more').click();
  await current(peer, '30.25% C true 2 1');
  assert.equal(await value('tip'), '30.25');
  assert.equal(await value('units', true), '"m"');
  assert.equal(await value('units'), null);
  await page.goto(url + 'rebuild');
  await current(page, '30.25% m true 2 1');
  await page.goto(url + 'next');
  await current(page, '18% C true 2 0');
  await peer.evaluate(key => localStorage.setItem(key, ' '.repeat(16384) + '2'), prefix + 'tip');
  await page.goto(url + 'first');
  await current(page, '18% m true 2 1');
  await peer.evaluate(() => localStorage.clear());
  await current(page, '18% m false 1 0');
  assert.equal(await value('units', true), '"m"');
  await peer.addInitScript(() => Object.defineProperty(window, 'sessionStorage', {
    get() { throw new DOMException('Storage unavailable', 'SecurityError'); },
  }));
  await peer.reload();
  await current(peer, '18% C false 1 0');
  await peer.getByTestId('units').fill('mi');
  await current(peer, '18% mi false 1 0');
  await peer.getByTestId('more').click();
  await current(page, '18.25% m true 2 1');
  assert.deepEqual(errors, []);
  console.log('Web settings passed');
} finally {
  await browser.close();
}
