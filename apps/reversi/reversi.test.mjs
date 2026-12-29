import {afterAll, beforeAll, expect, test} from 'bun:test';
import {cpSync, mkdtempSync, rmSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
import {suiteBrowser} from '../../tools/browser/launch.mjs';
import {publishedPage} from '../../web/tests/support/browser.mjs';

let root, browser, page;

beforeAll(async () => {
  root = mkdtempSync(join(tmpdir(), 'exact-reversi-'));
  // Cargo's folders in the app are not part of it.
  cpSync(import.meta.dir, join(root, 'app'), {recursive: true, filter: path => !path.endsWith('/target')});
  browser = await suiteBrowser();
  page = await publishedPage(join(root, 'app'), join(root, 'site'), browser);
}, 180_000);
afterAll(async () => {
  await browser?.close();
  rmSync(root, {recursive: true, force: true});
});

const status = () => page.getByTestId('status');
const open = () => page.getByRole('button', {name: /^[A-H][1-8], open$/});
const discs = () => page.getByRole('button', {name: /^[A-H][1-8], (dark|light) disc$/}).count();

test('the board shows the start before the module answers', async () => {
  expect(await discs()).toBe(4);
  expect(await open().evaluateAll(all => all.map(button => button.getAttribute('aria-label')))).toEqual(['D3, open', 'C4, open', 'F5, open', 'E6, open']);
});

test('a person plays a whole game against the engine, and then a new one', async () => {
  for (let moves = 0; moves < 60; moves++) {
    await status().and(page.getByText(/^(Your turn|You win|The engine wins|A draw)/)).waitFor();
    if (!/^Your turn/.test(await status().textContent())) break;
    const before = await discs();
    await open().first().click();
    // The person's disc shows at once, and the engine's follows.
    await page.waitForFunction(before => document.querySelectorAll('[aria-label$=" disc"]').length > before, before);
  }
  await status().and(page.getByText(/^(You win|The engine wins|A draw)\.$/)).waitFor();
  expect(await open().count()).toBe(0);
  const [, you, engine] = (await page.getByTestId('score').textContent()).match(/^You (\d+) · Engine (\d+)$/);
  expect(Number(you) + Number(engine)).toBe(await discs());
  await page.getByTestId('restart').click();
  expect(await discs()).toBe(4);
}, 60_000);

test('a harder level looks further ahead', async () => {
  const ahead = [];
  for (const level of ['Easy', 'Hard']) {
    await page.getByTestId('restart').click();
    await page.getByTestId(level).click();
    await page.getByTestId('D3').click();
    await status().and(page.getByText(/^Your turn/)).waitFor();
    ahead.push(Number((await page.getByTestId('thought').textContent()).match(/Looked (\d+) moves? ahead/)[1]));
  }
  expect(ahead[0]).toBe(1);
  expect(ahead[1]).toBeGreaterThan(8);
}, 30_000);
