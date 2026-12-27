// Run from c23/. Drive the emitted Wasm and requests.js in Chromium. Keep
// responses controllable even after abort to exercise stale completions.
import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { readFileSync } from 'node:fs';
import { chromium } from 'playwright-core';

const browser = await chromium.launch({executablePath: process.env.CHROMIUM_PATH});
async function exercise(name, check) {
  const input = name.endsWith('.contract') ? '../apps/web-fixture/' + name :
    name === 'scalars' ? 'tests/http/scalars.contract' :
    '../apps/web-fixture/' + name + '/app.contract';
  execFileSync('make', ['-s', 'web', 'APP=' + input], {stdio: 'inherit'});
  const html = readFileSync('build/web/index.html');
  const page = await browser.newPage({serviceWorkers: 'block'});
  const errors = [];
  page.on('pageerror', error => errors.push(String(error)));
  page.setDefaultTimeout(10000);
  await page.route('**/*', route => route.request().url() === 'https://exact.test/' ?
    route.fulfill({contentType: 'text/html', body: html}) : route.abort());
  await page.addInitScript(() => {
    window.calls = [];
    window.fetch = (url, {signal, method}) => new Promise(resolve => {
      window.calls.push({url: String(url), signal, method, resolve});
    });
  });
  const tap = id => page.getByTestId(id).click();
  const text = (id, value) => page.waitForFunction(([id, value]) =>
    document.querySelector('[data-testid="' + id + '"]')?.textContent === value, [id, value]);
  async function calls(...urls) {
    await page.waitForFunction(n => window.calls.length >= n, urls.length);
    assert.deepEqual(await page.evaluate(() => window.calls.map(c => [c.method, c.url])),
      urls.map(url => ['GET', url]));
  }
  const reply = (index, value, status = 200) => page.evaluate(([index, value, status]) => {
    window.calls[index].resolve(Response.json(value, {status}));
  }, [index, value, status]);
  const cancelled = index => page.waitForFunction(i => window.calls[i].signal.aborted, index);
  try {
    await page.goto('https://exact.test/');
    await check({tap, text, calls, reply, cancelled, page});
    assert.deepEqual(errors, []);
    console.log(name + ' HTTP passed');
  } catch (error) {
    console.error(name, errors, await page.locator('body').innerText(),
      await page.evaluate(() => window.calls.map(c => c.url)));
    throw error;
  } finally {
    await page.close();
  }
}

try {
  await exercise('src3-items', async ({tap, text, calls, reply, cancelled}) => {
    const a = 'https://items.example/read/a', b = 'https://items.example/read/b';
    await calls(a, b);
    await text('pending', 'true');
    await tap('remove');
    await cancelled(0);
    await tap('restore');
    await calls(a, b, a);
    await reply(2, 'new');
    await reply(1, 'kept');
    await text('answers', 'new,kept');
    await reply(0, 'late');
    await tap('refresh');
    await calls(a, b, a, a, b);
    await reply(3, 17);
    await reply(4, 'fresh');
    await text('failed', 'true');
    await text('pending', 'false');
    await text('answers', 'new,fresh');
    await tap('restore');
    await text('answers', 'new,new,fresh');
    await calls(a, b, a, a, b);
  });
  await exercise('turn-shop/back-members', async ({tap, text, calls, reply, cancelled, page}) => {
    const url = 'https://turn.example/detail-rows/sample';
    await tap('home');
    await calls(url);
    await page.goBack();
    await cancelled(0);
    await tap('home');
    await calls(url, url);
    await reply(1, 'opened');
    await text('summary', 'opened');
    await reply(0, 'late');
    await text('detail-row', 'opened');
  });
  await exercise('routed-items', async ({tap, text, calls, reply}) => {
    const base = 'https://routed-items.example/';
    await calls(base + 'info', base + 'read/a', base + 'read/b');
    await reply(0, {value: 'HEAD'});
    await reply(2, {value: 'B'});
    await reply(1, {value: 'A'});
    await text('info', 'HEAD');
    await text('answers', 'A,B');
    await tap('remove');
    await text('answers', 'B');
    await text('snapshot-0', 'B');
    await tap('reload');
    await calls(base + 'info', base + 'read/a', base + 'read/b', base + 'read/b');
    await reply(3, {value: 7});
    await text('snapshot-0', 'B');
  });
  // The joined-index and resource ownership cases in web/tests/{sources-requests,resource_reuse}.rs.
  for (const name of ['joined-index', 'joined-handler-index']) {
    await exercise('requests/' + name + '.contract', async ({tap, text, calls, reply}) => {
      await calls('https://requests.example/notes');
      await reply(0, [{id: 1, title: 'first'}, {id: 2, title: 'second'}]);
      if (name === 'joined-index') {
        await text('index-1', '0');
        await text('index-2', '1');
      } else {
        await text('title-2', 'second');
        await tap('row-2');
        await text('chosen', '1');
      }
    });
  }
  await exercise('requests/reuse.contract', async ({tap, text, calls, reply, cancelled, page}) => {
    const query = value => page.getByTestId('query').fill(value);
    const read = 'https://reuse.example/read/', key = read + 'needle', hold = read + 'hold', one = read + 'one';
    await calls();
    await query('needle');
    await calls(key);
    await reply(0, {title: 'settled'});
    await text('answer', 'settled');
    await tap('increment');
    await text('count', '1');
    await query('');
    await calls(key);
    await query('needle');
    await calls(key, key);
    await reply(1, {title: 'again'});
    await text('answer', 'again');
    await query('hold');
    await calls(key, key, hold);
    await tap('increment');
    assert(!await page.evaluate(() => window.calls[2].signal.aborted));
    await query('');
    await cancelled(2);
    await query('hold');
    await calls(key, key, hold, hold);
    await reply(3, {title: 'fresh'});
    await text('answer', 'fresh');
    await reply(2, {title: 'late'});
    await tap('increment');
    await text('answer', 'fresh');
    await query('');
    await tap('open-detail');
    await calls(key, key, hold, hold, one);
    assert.equal(new URL(page.url()).pathname, '/detail/one');
    await reply(4, {title: 'detail'});
    await text('answer', 'detail');
    await page.goBack();
    await text('route', 'home');
    assert.equal(new URL(page.url()).pathname, '/');
    await tap('open-detail');
    await calls(key, key, hold, hold, one, one);
    await reply(5, {title: 'reopened'});
    await text('answer', 'reopened');
  });
  await exercise('scalars', async ({tap, text, calls, reply}) => {
    const urls = ['answer','flag/true','name','optional','score/a%20b','score/%2F']
      .map(path => 'https://fixture.example/' + path);
    await calls(...urls);
    for (const [i, value] of [-12.5,true,{title: 'ready'},null,2,7].entries())
      await reply(i, value);
    await text('value', '-12.5');
    await text('flag', 'true');
    await text('title', 'ready');
    await text('optional', 'true/false');
    await text('scores', '2,7');
    await tap('refresh');
    await calls(...urls, ...urls);
    for (const [i, value] of ['12',1,{title: false},false,null,10].entries())
      await reply(6 + i, value);
    await text('bad', 'true/true/true');
    await text('optional', 'false/true');
    await text('scores', '2,10');
    await text('error', 'shape');
  });
} finally {
  await browser.close();
}
