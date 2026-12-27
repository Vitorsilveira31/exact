// Exercise the published documents, including the browser scheduling glue.
import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { readFileSync } from 'node:fs';
import { chromium } from 'playwright-core';

const browser = await chromium.launch({executablePath:process.env.CHROMIUM_PATH});
async function run(name, test) {
  execFileSync('make', ['web', 'APP=../semantics/corpus/timers/'+name+'.contract']);
  const body = readFileSync('build/web/index.html');
  const url = 'https://clock.invalid/';
  const page = await browser.newPage();
  const errors = [];
  page.on('pageerror', error => errors.push(error));
  await page.route(url, route => route.fulfill({contentType:'text/html', body}));
  await page.addInitScript(() => {
    const frames = new Map();
    let id = 0;
    window.ms = 720;
    performance.now = () => window.ms;
    window.requestAnimationFrame = callback => {
      frames.set(++id, callback);
      return id;
    };
    window.cancelAnimationFrame = token => frames.delete(token);
    window.paint = () => {
      const due = [...frames.values()];
      frames.clear();
      window.ms += 1000/60;
      for (const callback of due) callback(window.ms);
      return due.length;
    };
  });
  await page.goto(url);
  await test(page);
  assert.deepEqual(errors, []);
  await page.close();
}

try {
  await run('now', async page => {
    await page.evaluate(() => { window.ms += 250.5; });
    await page.getByTestId('mark').dispatchEvent('click');
    assert.equal(await page.getByTestId('stamp').textContent(), '250.5');
  });
  await run('gated-frame', async page => {
    const start = page.getByTestId('start');
    const frames = page.getByTestId('frames');
    await start.dispatchEvent('click');
    assert.equal(await page.evaluate(() => window.paint()), 1);
    assert.equal(await frames.textContent(), '1');
    await page.getByTestId('stop').dispatchEvent('click');
    assert.equal(await page.evaluate(() => window.paint()), 0);
    await start.dispatchEvent('click');
    assert.equal(await page.evaluate(() => window.paint()), 1);
    assert.equal(await frames.textContent(), '2');
  });
  // A normal delay must still elapse while animation frames are withheld.
  await run('frame-and-after', async page => {
    await page.getByText('0 false', {exact:true}).waitFor({timeout:5000});
  });
  console.log('PASS Web clock sampling and mixed timers');
} finally {
  await browser.close();
}
