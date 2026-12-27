// Run after make web APP=tests/persist/app.contract.
import assert from 'node:assert/strict';
import { chromium } from 'playwright-core';
import { readFileSync } from 'node:fs';

const browser = await chromium.launch({executablePath: process.env.CHROMIUM_PATH});
try {
  const context = await browser.newContext();
  const url = 'https://settings.invalid/';
  const errors = [];
  context.on('weberror', e => errors.push(e.error()));
  context.setDefaultTimeout(5000);
  const body = readFileSync('build/web/index.html');
  await context.route(url, route => route.fulfill({contentType:'text/html', body}));
  const page = await context.newPage();
  const key = 'exact:persist:v1:dev.exact.persist:';
  const snapshot = () => page.evaluate(() => ({...localStorage}));
  await page.goto(url);
  await page.getByText('18% C false 1 0', {exact:true}).waitFor();
  assert.deepEqual(await snapshot(), {});
  await page.getByTestId('refuse').click();
  assert.deepEqual(await snapshot(), {});
  await page.getByTestId('units').fill('café😀');
  await page.getByTestId('more').click();
  assert.deepEqual(await snapshot(), {
    [key+'tip']:'18.25', [key+'active']:'true', [key+'units']:'"café😀"',
    [key+'saved']:'["café😀"]', [key+'recent']:'[1,18]',
  });
  await page.reload();
  await page.getByText('18.25% café😀 true 2 1', {exact:true}).waitFor();
  const other = await context.newPage();
  await other.goto(url);
  await other.getByTestId('more').click();
  await page.getByText('18.5% café😀 false 3 2', {exact:true}).waitFor();
  await other.evaluate(key => localStorage.setItem(key + 'tip', '"broken"'), key);
  await page.reload();
  await page.getByText('18% café😀 false 3 2', {exact:true}).waitFor();
  assert.equal((await snapshot())[key+'tip'], '"broken"');
  await other.evaluate(() => localStorage.clear());
  await page.getByText('18% C false 1 0', {exact:true}).waitFor();
  assert.deepEqual(await snapshot(), {});
  assert.deepEqual(errors, []);
  console.log('Web persistence passed');
} finally {
  await browser.close();
}
