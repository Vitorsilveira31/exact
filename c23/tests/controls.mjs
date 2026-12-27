// Original subfixtures with intercepted replies. No actual network requests.
import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { readFileSync } from 'node:fs';
import { chromium } from 'playwright-core';

const browser = await chromium.launch({executablePath:process.env.CHROMIUM_PATH});
async function run(path, check) {
  const app = path.includes('/') ? '../semantics/corpus/'+path+'.contract' :
    '../apps/web-fixture/'+path+'/app.contract';
  execFileSync('make', ['web', 'APP='+app]);
  const body = readFileSync('build/web/index.html');
  const page = await browser.newPage();
  page.setDefaultTimeout(8000);
  const errors = [];
  page.on('pageerror', error => errors.push(error));
  const root = 'https://forms.invalid/';
  await page.route('**/*', route => {
    const url = route.request().url();
    if (url === root) return route.fulfill({contentType:'text/html', body});
    if (url === 'https://wprops.example/rows')
      return route.fulfill({json:[{id:'abc',image:'/product.svg'}]});
    if (url === 'https://notes.example/notes')
      return route.fulfill({json:[{id:42,title:'My note'}]});
    if (url === 'https://notes.example/notes/42')
      return route.fulfill({json:{id:42,title:'Details'}});
    if (url.startsWith(root) && url.endsWith('.svg'))
      return route.fulfill({contentType:'image/svg+xml',body:'<svg xmlns="http://www.w3.org/2000/svg" width="32" height="32"/>'});
    errors.push(url);
    return route.abort();
  });
  try {
    await page.goto(root);
    await check(id => page.getByTestId(id), page);
    assert.deepEqual(errors, []);
    console.log('PASS',path);
  } finally {
    await page.close();
  }
}
try {
  await run('edge/radio-own-value', async get => {
    assert(await get('red').isChecked());
    assert.equal(await get('green').getAttribute('name'),'color');
    await get('green').check();
    assert(!await get('red').isChecked());
    assert.equal(await get('green').inputValue(),'green');
    await get('large').check();
    assert.equal(await get('large').inputValue(),'on');
    assert(await get('green').isChecked());
  });
  await run('form', async get => {
    await get('submit').click();
    assert.equal(await get('name').getAttribute('aria-describedby'),'name-error');
    assert.equal(await get('address').getAttribute('aria-invalid'),'true');
    await get('name').fill('Ada');
    await get('address').fill('ada@example.org');
    await get('message').fill('Hello');
    await get('submit').click();
    assert.equal(await get('status').textContent(),'Message accepted.');
    assert.equal(await get('message').inputValue(),'');
  });
  await run('nodes', async get => {
    assert.equal(await get('toggle').getAttribute('aria-pressed'),'mixed');
    assert.equal(await get('image').getAttribute('src'),'/image.svg');
    assert.equal(await get('image').getAttribute('alt'),'An orange square and a blue circle');
  });
  await run('wprops', async get => {
    assert.equal(await get('image-abc').getAttribute('src'),'/product.svg');
    assert.equal(await get('state-image').getAttribute('src'),'/first.svg');
    await get('change').click();
    assert.equal(await get('state-image').getAttribute('src'),'/second.svg');
  });
  await run('pages', async get => {
    assert.equal(await get('title-42').textContent(),'My note');
    await get('title-42').click();
    assert.equal(await get('title').textContent(),'Details');
    await get('back').click();
    await get('row-42').waitFor();
  });
} finally {
  await browser.close();
}
