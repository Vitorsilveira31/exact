// Run the generated expression fixture on the same rows the upstream
// Web tests compare against the Rust hostless runner (web/src/expr_tests.rs).
import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { readFileSync } from 'node:fs';
import { chromium } from 'playwright-core';

const app = '../apps/web-fixture/expr/';
execFileSync('make', ['-s','web','APP='+app+'app.contract'], {stdio:'inherit'});
const html = readFileSync('build/web/index.html');
const rows = readFileSync(app+'rows.json');
const expected = JSON.parse(readFileSync('../web/tests/expr-chrome.json','utf8')).texts;
const browser = await chromium.launch({executablePath:process.env.CHROMIUM_PATH});
async function exercise(name,html) {
  const page = await browser.newPage({serviceWorkers:'block',viewport:{width:390,height:844}});
  const errors = [];
  page.on('pageerror', e => errors.push(String(e)));
  page.setDefaultTimeout(10000);
  let requests = 0;
  try {
    await page.route('**/*', route => {
      const url = route.request().url();
      if (url === 'https://exact.test/') return route.fulfill({contentType:'text/html',body:html});
      if (url === 'https://expr.example/rows') {
        ++requests;
        return route.fulfill({contentType:'application/json',body:rows,
          headers:{'access-control-allow-origin':'https://exact.test'}});
      }
      return route.abort();
    });
    await page.goto('https://exact.test/');
    await page.waitForFunction(() => !!document.querySelector('[data-testid]'));
    const entries = await page.locator('[data-testid]').evaluateAll(els =>
      els.map(el=>[el.dataset.testid,el.textContent]));
    assert.equal(requests,1);
    assert.deepEqual(errors,[]);
    const texts = Object.fromEntries(entries);
    assert.equal(entries.length,Object.keys(texts).length,'duplicate test ids');
    const mismatches = [...new Set([...Object.keys(expected),...Object.keys(texts)])]
      .filter(id=>texts[id]!==expected[id])
      .map(id=>[id,texts[id],expected[id]]);
    assert.equal(mismatches.length,0,JSON.stringify(mismatches.slice(0,20)));
    console.log('expr: '+name+' '+entries.length+' DOM texts match the upstream Chromium record');
    return {entries, image:process.argv[2] && await page.screenshot({fullPage:true})};
  } catch(e) {
    console.error(errors,requests,page.url(),await page.evaluate(() => [document.body.innerText.slice(0,90),document.querySelectorAll('[data-testid]').length]));
    throw e;
  } finally {
    await page.close();
  }
}
try {
  const c = await exercise('c23', html);
  if (process.argv[2]) {
    const rust = await exercise('rust',readFileSync(process.argv[2]));
    assert.deepEqual(c.entries,rust.entries);
    assert.ok(c.image.equals(rust.image),'full-page screenshots differ');
    console.log('expr: same text order and full-page screenshot as Rust');
  }
} finally {
  await browser.close();
}
