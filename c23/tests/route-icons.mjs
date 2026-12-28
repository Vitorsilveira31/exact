// Compare the live controls from route-loading/data-split.test.mjs in an
// isolated publication. The C23 runtime lives in the document, so there
// is no external region download to hold before the first press.
import assert from 'node:assert/strict';
import {execFileSync,spawnSync} from 'node:child_process';
import {copyFileSync,cpSync,mkdtempSync,readFileSync,readdirSync,rmSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
import {chromium} from 'playwright-core';

const src='../web/tests/route-loading/icon-routes';
const dir=mkdtempSync(join(tmpdir(),'exact-symbols-'));
const app=join(dir,'app.contract');
const origin='https://icons.invalid';
async function run(browser,output) {
  const page=await browser.newPage({viewport:{width:390,height:810},colorScheme:'light'});
  const errors=[];
  page.on('pageerror',error=>errors.push(error.message));
  page.setDefaultTimeout(4000);
  const assets=new Map();
  for (const key of readdirSync(output,{recursive:true})) {
    const type=key.endsWith('.html') ? 'text/html' : key.endsWith('.js') ? 'text/javascript' :
      key.endsWith('.svg') ? 'image/svg+xml' : null;
    if (!type) continue;
    const path='/'+(key.endsWith('index.html') ? key.slice(0,-10).replace(/\/$/,'') : key);
    assets.set(origin+path,{contentType:type,body:readFileSync(join(output,key))});
  }
  for (const path of ['/','/items/one','/items/two']) assert.ok(assets.has(origin+path),path);
  assets.set(origin+'/photo.svg',{contentType:'image/svg+xml',body:readFileSync(src+'/assets/icons/plus.svg')});
  await page.route('**/*',route=>{
    const asset=assets.get(route.request().url());
    return asset ? route.fulfill(asset) : route.abort();
  });
  const held=Promise.withResolvers();
  await page.route('**/regions/**',async route=>{await held.promise; await route.fallback();});
  // Rust awaits a region request. The standalone C23 page awaits Wasm
  // instantiation. Delay only that boundary, keeping both pages unmodified.
  if (output==='build/web') await page.addInitScript(()=>{
    if (location.pathname!=='/' || performance.getEntriesByType('navigation')[0]?.type!=='navigate') return;
    const create=WebAssembly.instantiate;
    const ready=new Promise(resolve=>window.releaseIcons=resolve);
    WebAssembly.instantiate=async (...args)=>{await ready; return create(...args);};
  });
  const get=id=>page.getByTestId(id);
  const icon=id=>get(id).locator('svg,img');
  const capture=async ()=>{
    await page.mouse.move(-1,-1);
    await page.evaluate(()=>document.fonts.ready);
    await page.waitForFunction(()=>Array.from(document.images).every(i=>i.complete));
    return page.screenshot({animations:'disabled',caret:'hide'});
  };
  try {
    await page.goto(origin,{waitUntil:'domcontentloaded'});
    for (const id of ['photo','photo','symbol','symbol','add','add']) await icon(id).click();
    for (const id of ['star','note','own','inner']) await get(id).click();
    await icon('card').click();
    await icon('later').click();
    await get('later').evaluate(button=>button.inert=true);
    await icon('disabled').click();
    await get('disabled').evaluate(button=>button.disabled=true);
    await icon('badge').click();
    for (const id of ['plain','swap','swap','extra','more']) await get(id).click();
    assert.equal(await get('presses').textContent(),'');
    held.resolve();
    await page.evaluate(()=>window.releaseIcons?.());
    await page.waitForFunction(()=>document.querySelector('[data-testid=presses]')?.textContent);
    assert.equal(await get('presses').textContent(),'ffyyaasnoicbpww');
    await page.reload();
    await icon('photo').waitFor();
    assert.equal(await icon('photo').evaluate(el=>el.localName),'svg');
    assert.equal(await icon('symbol').evaluate(el=>el.localName),'img');
    const first=await capture();
    await icon('photo').click();
    assert.equal(await get('presses').textContent(),'f');
    assert.equal(await icon('photo').evaluate(el=>el.localName),'img');
    assert.equal(await icon('symbol').evaluate(el=>el.localName),'svg');
    const next=await capture();
    for (const id of ['photo','symbol','symbol','add','add']) await icon(id).click();
    for (const id of ['star','note','own','inner']) await get(id).click();
    await icon('card').click();
    for (const id of ['later','disabled','badge']) await icon(id).click();
    for (const id of ['plain','swap']) await get(id).click();
    assert.equal(await get('more').count(),0);
    for (const id of ['swap','extra','more']) await get(id).click();
    assert.equal(await get('presses').textContent(),'ffyyaasnoicldbpwwxm');
    assert.equal(await get('inner').getAttribute('aria-checked'),'true');
    await page.getByRole('link',{name:'One'}).click();
    await page.waitForURL(origin+'/items/one');
    await page.goBack();
    await page.waitForURL(origin+'/');
    await page.goto(origin+'/items/two');
    await get('own').click();
    assert.equal(await get('presses').textContent(),'o');
    assert.deepEqual(errors,[]);
    return [first,next];
  } finally { held.resolve(); await page.close(); }
}
try {
  execFileSync('make',['-s','build/contract'],{stdio:'inherit'});
  for (const file of ['app.contract','app.json']) copyFileSync(join(src,file),join(dir,file));
  function refused() {
    const result=spawnSync('build/contract',['--web',app],{encoding:'utf8'});
    assert.equal(result.status,1);
    return result.stderr;
  }
  assert.match(refused(),/icon\.plus/);
  copyFileSync(join(src,'app.forma'),join(dir,'app.forma'));
  assert.match(refused(),/icons\/plus\.svg/);
  cpSync(join(src,'assets'),join(dir,'assets'),{recursive:true});
  execFileSync('make',['-s','web','APP='+app],{stdio:'inherit'});
  const browser=await chromium.launch({executablePath:process.env.CHROMIUM_PATH,args:['--disable-partial-raster']});
  try {
    const actual=await run(browser,'build/web');
    if (process.argv.includes('--compare')) {
      const output=join(dir,'public');
      execFileSync(process.env.RUST_EXACT || 'exact',['--static-web','build',dir,'--out',output],{stdio:'inherit'});
      const reference=await run(browser,output);
      for (const [i,frame] of reference.entries()) assert.ok(frame.equals(actual[i]),'Frame '+i);
    }
  } finally { await browser.close(); }
  console.log('PASS Web route icons, image replacement, held and live presses, page links and missing declarations');
} finally { rmSync(dir,{recursive:true,force:true}); }
