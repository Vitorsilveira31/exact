// Original subfixtures with intercepted replies. No actual network requests.
import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { copyFileSync, mkdtempSync, readFileSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import {pageGround} from './page-ground.mjs';
import {logicalBox} from './logical-box.mjs';
import {inputHints} from './input-hints.mjs';
import { chromium } from 'playwright-core';

const browser = await chromium.launch({executablePath:process.env.CHROMIUM_PATH});
async function run(path, check, source) {
  const app = source ?? (/^(edge|components)\//.test(path) ? '../semantics/corpus/'+path+'.contract' :
    '../apps/'+(path.startsWith('apple-') ? '' : 'web-fixture/')+path+'/app.contract');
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
    if (url === 'https://events.example/rows') return route.fulfill({json:[{id:'a',title:'first'}]});
    if (url === 'https://products.example/products')
      return route.fulfill({json:['light','storage'].map((category,id)=>({
        id:String(id),category,price:id+1,name:'Product '+id,description:category
      }))});
    if (url === 'https://delivery.example/reply') return route.fulfill({json:{value:'Received'}});
    if (url === 'https://turn.example/products')
      return route.fulfill({json:Array.from({length:1024},(_,id)=>({id,price:id===3?'?':String(id+.5)}))});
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
  await inputHints(run);
  await pageGround(browser);
  await logicalBox(browser);
  for (const path of ['turn','turn-startup/8','turn-startup/64']) {
    await run(path, async get => {
      await get('load-1024').click();
      const rows=get('rows').filter({visible:true});
      assert((await rows.textContent()).includes('0.5010240.501.5010241.50'));
      await get('more').click();
      assert((await rows.textContent()).includes('0.5010250.50'));
      if (path!=='turn') {
        await get('activation-0').click();
        assert.equal(await get('count').textContent(),'1');
        await get('refuse').click();
        assert.equal(await get('count').textContent(),'1');
      }
      await get('search').click();
      await get('query').fill('ta');
      assert.equal(await get('found').textContent(),'Beta,Delta');
      await get('home').click();
      assert((await rows.textContent()).includes('1.5010251.50'));
    });
  }
  await run('apple-navigation/sheet-editor',async (get,page)=>{
    await get('edit').click();
    assert(await get('done').isDisabled());
    await get('name').press('Enter');
    await get('name').fill('Ada');
    await get('notes').fill('A draft');
    await get('cancel').click();
    await page.getByText('Keep editing').click();
    assert.equal(await get('notes').inputValue(),'A draft');
    await get('name').press('Enter');
    assert.equal(await get('saved').textContent(),'Ada');
    await get('edit').click();
    assert.equal(await get('notes').inputValue(),'');
    await get('cancel').click();
    await get('edit').waitFor();
  });
  await run('turn-startup/slots',async (get,page) => {
    const label=page.getByLabel('Label');
    await label.fill('west');
    assert.equal(await get('south').textContent(),'west');
    await label.evaluate(input=>{
      input.value='east';
      input.dispatchEvent(new Event('change',{bubbles:true}));
    });
    assert.equal(await get('south').textContent(),'east');
    await get('north').click();
    assert.equal(await get('north').textContent(),'North');
  });
  await run('events',async get=>{
    await get('rows').getByText('1').waitFor();
    await get('press').click();
    await get('input').fill('typed');
    await get('focus').dispatchEvent('focus');
    await get('blur').dispatchEvent('blur');
    await get('key').dispatchEvent('keydown',{key:'Enter'});
    await get('keyup').dispatchEvent('keyup',{key:'Escape'});
    await get('keycapture').dispatchEvent('keydown',{key:'Tab'});
    await get('change').fill('committed');
    await get('change').dispatchEvent('change');
    await get('focusin').dispatchEvent('focusin');
    await get('focusout').dispatchEvent('focusout');
    await get('scroll').evaluate(el=>{
      el.scrollLeft=30;el.scrollTop=80;
      for (let i=0;i<3;i++) el.dispatchEvent(new Event('scroll'));
    });
    await get('state').getByText(/30,80/).waitFor();
    assert.equal(await get('state').textContent(),'1|typed|1|1|Enter|Escape|Tab|committed|1|1|;30,80');
  });
  // The original manifest opts into offline data in snapshots.mjs.
  // Keep the same Contract's live HTTP behavior covered independently.
  const live=mkdtempSync(join(tmpdir(),'products-'));
  try {
    const file=join(live,'app.contract');
    copyFileSync('../apps/web-fixture/products/app.contract',file);
    await run('products live',async get=>{
      await get('product-0').waitFor();
      await get('filter-storage').click();
      assert(!await get('product-0').isVisible());
      assert.equal(await get('product-1').textContent(),'Product 12 tokens');
      await get('filter-all').click();
      assert.equal(await get('product-0').textContent(),'Product 01 token');
    },file);
  } finally { rmSync(live,{recursive:true,force:true}); }
  await run('data',async (get,page)=>{
    await page.getByRole('link',{name:'Letter count'}).click();
    assert.equal(await get('data-answer').textContent(),'6');
    await page.getByRole('link',{name:'Quiet page'}).click();
    assert(!await get('data-answer').isVisible());
  });
  await run('delivery-mount',async get => {
    await get('fill-64').click();
    await get('strip-0').evaluate(el=>{el.scrollLeft=80});
    await get('flip').click();
    assert((await get('catalogue').textContent()).startsWith('Entry 63Entry 62'));
    assert.equal(await get('strip-0').evaluate(el=>el.scrollLeft),80);
    await get('strips').click();
    assert(!await get('strip-63').isVisible());
    await get('open').click();
    await get('answer').getByText('Received').waitFor();
  });
  await run('list-window',async (get,page) => {
    await get('fill-840').click();
    await get('card-1').click();
    assert.equal(await get('card-1').textContent(),'Selected');
    const rows=page.locator('[data-testid^="row-"]');
    assert(await rows.count()<40);
    await page.evaluate(()=>scrollTo(0,96*200));
    await get('row-200').waitFor();
    const top=()=>get('row-200').evaluate(el=>el.getBoundingClientRect().top);
    const y=await top();
    await get('prepend').evaluate(button=>button.click());
    await page.waitForFunction(()=>scrollY>96*210);
    assert.equal(await top(),y);
    await get('refuse').evaluate(button=>button.click());
    assert.equal(await top(),y);
    await page.evaluate(()=>scrollTo(0,document.body.scrollHeight));
    await get('row-839').waitFor();
    await get('edges').getByText('1').waitFor();
    await get('detail-839').click();
    await get('detail').waitFor();
  });
  await run('delivery-turn',async get => {
    await get('fill-64').click();
    assert.equal(await get('row-63').textContent(),'Item 63Number 63');
    await get('previous').click();
    assert(!await get('row-63').isVisible());
    await get('open').click();
    await get('answer').getByText('Received').waitFor();
  });
  await run('turn-journey',async get => {
    await get('next').click();
    await get('quantity-31').fill('4');
    for(let i=1;i<32;i++) await get('next').click();
    assert.equal(await get('retained').textContent(),'1024');
    assert((await get('item-1023').textContent()).includes('Item 1023'));
    for(let i=1;i<32;i++) await get('previous').click();
    assert.equal(await get('quantity-31').inputValue(),'4');
  });
  await run('turn-shop',async get => {
    assert.equal(await get('price-1023').textContent(),'1023.50');
    assert.equal(await get('price-20').textContent(),'20.50');
    assert.equal(await get('price-3').textContent(),'-');
    await get('quantity').fill('5');
    assert.equal(await get('accepted').textContent(),'5');
    await get('open-20').click();
    assert.equal(await get('product-id').textContent(),'20');
  });
  await run('components/view-syntax-names', async get => {
    const color = id => get(id).evaluate(el => getComputedStyle(el).color);
    const red = 'rgb(255, 0, 0)', blue = 'rgb(0, 0, 255)';
    for (const prefix of ['', 'child-']) {
      const toggle = get(prefix+'toggle'), files = get(prefix+'files');
      assert.equal(await toggle.getAttribute('role'), 'switch');
      assert.equal(await toggle.getAttribute('type'), 'checkbox');
      assert(await toggle.isChecked());
      assert.equal(await files.getAttribute('type'), 'file');
      assert(await files.evaluate(el => el.multiple));
      assert.equal(await get(prefix+'page').getAttribute('data-exact-scroll-document'), '');
      assert.equal(await color(prefix+'direct-false'), red);
      assert.equal(await color(prefix+'choice-true'), prefix ? blue : red);
      assert.equal(await color(prefix+'choice-false'), prefix ? red : blue);
    }
  });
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
    await get('title').getByText('Details',{exact:true}).waitFor();
    assert.equal(await get('title').textContent(),'Details');
    await get('back').click();
    await get('row-42').waitFor();
  });
} finally {
  await browser.close();
}
