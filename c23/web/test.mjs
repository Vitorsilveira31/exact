// Run from c23/. Exercise the original contracts, never a separate demo.
// Optional reference builds must be prebuilt by Exact's static-web emitter.
import assert from 'node:assert/strict';
import { chromium } from 'playwright-core';
import { execFileSync } from 'node:child_process';
import { existsSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { resolve, sep } from 'node:path';
import { brotliCompressSync } from 'node:zlib';
import { board, studio, studioOrigin } from './test-studio.mjs';
import { tryGestures } from './test-gestures.mjs';
import { tryStock, mockDevices } from './test-stock.mjs';
import { tryBadge } from './test-badge.mjs';
import { tryFrame, mockCamera } from './test-frame.mjs';
import { tryForms, mockInventory } from './test-forms.mjs';
import { tryCapture, mockDisplay } from './test-koma.mjs';
import { tryReports, mockReports } from './test-sentry.mjs';
import { tryCheck, tryReading } from './test-panes.mjs';
import { tryViewer, mockVideo } from './test-viewer.mjs';
import { meterPaint, tryMeter } from './test-meter.mjs';
import { tryTerminal } from './test-terminal.mjs';
import { tryFixture } from './test-fixture.mjs';
import { tryNotes, mockNotes } from './test-notes.mjs';
import { tryChat, mockChat } from './test-chat.mjs';
import { tryHistory, mockHistory } from './test-history.mjs';
import { tryPlayer, mockPlayer } from './test-player.mjs';
import { trySdui } from './test-sdui.mjs';
import { tryFieldbook, mockBook } from './test-fieldbook.mjs';
import { tryFiles, mockFiles } from './test-files.mjs';
import { trySheet, mockSheet } from './test-sheet.mjs';
import { tryShop, shopResponse } from './test-shop.mjs';
import { tryTrain } from './test-train.mjs';
import { tryDuo } from './test-duo.mjs';

const apps = ['hello', 'forma-starter', 'apple-tabs', 'apple-text', 'apple-alerts',
  'apple-vectors', 'product-tabs', 'apple-appearance', 'apple-fields', 'tier2-text',
  'process-identity','apple-images','surface-meter','apple-list','apple-navigation','studio','apple-gestures',
  'stocktake','badge','frame','navigation-forms','koma','sentry','form-check','reading-room','live-video','surface-terminal',
  'web-fixture','notes','local-chat','chat','player','sdui-demo','fieldbook','files','sheet','shop','caltrain','duo-lab'];
// Number of states per viewport with complete static Web references.
const parityFrames = {
  'apple-tabs':3, 'apple-alerts':3, 'apple-appearance':2, 'apple-list':3,
  'apple-vectors':2, 'forma-starter':2, hello:1, 'tier2-text':2,
  'process-identity':1, studio:3, stocktake:3, notes:4, 'web-fixture':6, shop:7,
};
const additionalFrames = {
  'apple-navigation':4, 'apple-text':2, 'apple-gestures':3, sentry:3,
  'product-tabs':2, 'surface-meter':2, 'navigation-forms':5, 'sdui-demo':6,
};
const parity = process.argv[2]==='--parity';
const reference = process.env.EXACT_REFERENCE;
if (parity) {
  assert.equal(process.argv.length,3,'--parity runs the full comparison');
  assert(reference,'Set EXACT_REFERENCE to the directory of Rust Web builds');
}
const selected = parity ? Object.keys(parityFrames) : process.argv.slice(2);
for (const sample of selected) assert(apps.includes(sample));
// Compare freshly painted pixels on both sides. A partial repaint can
// round native control edges differently depending on the previous tile.
// Use the software WebGPU backend from the upstream surface browser tests
// only for explicit comparisons with apps that publish Rust GPU workers.
const args = reference ? ['--disable-partial-raster'] : [];
const gpu = !!reference && selected.some(name=>name.startsWith('surface-'));
if (gpu)
  args.push('--enable-unsafe-webgpu','--use-webgpu-adapter=swiftshader','--use-angle=swiftshader',
    '--enable-features=Vulkan','--use-vulkan=swiftshader','--disable-vulkan-surface','--enable-gpu-rasterization');
const browser = await chromium.launch({
  headless: !(gpu && process.env.DISPLAY),
  executablePath: process.env.CHROMIUM_PATH,
  args,
});

async function exercise(sample, directory, width, scheme, variant, identities, reportIds, server) {
  const page = await browser.newPage({ viewport: { width, height: 810 }, colorScheme: scheme, reducedMotion: 'reduce' });
  // Building Shop's local catalog in unoptimized Wasm can take more
  // than 10 seconds while the native test suites are also compiling.
  page.setDefaultTimeout(server || sample==='shop' ? 60000 : 10000);
  // Duo includes a full-size local photo and thousands of controls. On a
  // busy build machine its standalone document can take longer to decode.
  if (sample==='duo-lab') page.setDefaultNavigationTimeout(30000);
  // Share the external inputs between the two documents. Keep the UUID
  // visible in the image and give each reload a different identity.
  if (identities) await page.addInitScript(ids=>{
    const index = Number(sessionStorage.getItem('visit') || 0);
    sessionStorage.setItem('visit', String(index+1));
    crypto.randomUUID = () => ids[index];
  },identities);
  const errors = [];
  const inventory = sample==='navigation-forms' && mockInventory();
  const origin = server ? server.origin : sample==='sentry' ? 'http://127.0.0.1:48761' :
    inventory ? inventory.origin : sample === 'studio' ? studioOrigin : 'https://exact.test';
  const control = sample === 'studio' && await board(page);
  if (sample === 'stocktake') await mockDevices(page);
  if (sample === 'frame') await mockCamera(page);
  if (sample === 'koma') await mockDisplay(page);
  if (sample==='local-chat') await mockChat(page);
  if (sample==='chat') await mockHistory(page);
  if (sample==='player') await mockPlayer(page);
  if (sample==='fieldbook') await mockBook(page);
  if (sample==='files') await mockFiles(page);
  if (sample==='sheet') await mockSheet(page);
  if (sample === 'live-video') await mockVideo(page);
  const reports=sample==='sentry' && await mockReports(page, variant, reportIds);
  const notes=sample==='notes' && mockNotes();
  const requests = [];
  let answer;
  const first = new Promise(resolve => { answer=resolve; });
  page.on('pageerror', err => { console.log(err.message); errors.push(err.message); });
  if (sample==='sdui-demo') page.on('console', m=>{
    if (m.type()==='error') { console.error(m.text()); errors.push(m.text()); }
  });
  if (sample === 'apple-images') {
    // Chromium rejects port 1 before Playwright can intercept a request.
    // Rewrite just this fixture's local addresses to the intercepted origin.
    await page.addInitScript(() => {
      const local = src => String(src).replace(/^http:\/\/127\.0\.0\.1:1\//, 'https://exact.test/mock/');
      const fetch = window.fetch.bind(window);
      window.fetch = (src, opts) => fetch(src instanceof Request ? src : local(src), opts);
      const proto = HTMLImageElement.prototype;
      const image = Object.getOwnPropertyDescriptor(proto,'src');
      Object.defineProperty(proto,'src',{...image,set(src) { image.set.call(this,local(src)); }});
    });
  }
  await page.route('**/*', async route => {
    const url = new URL(route.request().url());
    if (server && !(variant==='c23' && url.href===origin+'/')) {
      return url.origin===server.origin ? route.continue() : route.abort();
    }
    if (['sdui-demo','fieldbook','files','sheet','shop','caltrain','duo-lab'].includes(sample) && variant==='c23' && url.href!==origin+'/') {
      errors.push('Unexpected request to '+url.origin);
      return route.abort();
    }
    if (sample==='shop' && variant==='reference' && url.origin==='https://shop.example')
      return shopResponse(route,url);
    if (notes && url.origin==='https://notes.example') return notes.request(route,url);
    if (reports && reports.matches(url)) return reports.request(route);
    if (inventory && url.origin===origin && url.pathname.startsWith('/api/')) return inventory.request(route,url);
    if (url.origin === 'https://list.example' && sample === 'apple-list') {
      const headers = { 'access-control-allow-origin':'*' };
      requests.push(url.pathname);
      if (url.pathname === '/search/blue') return route.fulfill({ json:{ rows:[] }, headers });
      if (url.pathname === '/rows/1') await first;
      if (!['/rows/1','/rows/2'].includes(url.pathname)) return route.abort();
      const start = url.pathname === '/rows/2' ? 30 : 0;
      const rows = Array.from({length:30},(_,i)=>({id:String(start+i),title:'Tile '+(start+i)}));
      return route.fulfill({ json:{ rows, last:start===30 }, headers });
    }
    if (url.href === 'https://products.example/items' && sample === 'apple-tabs')
      return route.fulfill({ json: [{ id:1, title:'Boots' }, { id:2, title:'Scarf' }],
        headers: { 'access-control-allow-origin':'*' } });
    if (url.origin !== origin) return route.abort();
    if (control && url.pathname !== '/') return control.request(route, url);
    if (sample === 'apple-images' && url.pathname.startsWith('/mock/')) {
      if (url.pathname === '/mock/rows') return route.fulfill({json:Array.from({length:12},
        (_,id)=>({id,url:'http://127.0.0.1:1/photo-'+id}))});
      if (url.pathname === '/mock/fail') return route.fulfill({status:404,body:''});
      return route.fulfill({path:resolve('../apps/apple-images/assets/sample.png')});
    }
    let path=url.pathname==='/' ? '/index.html' : url.pathname;
    if (sample==='shop' && variant==='reference' && route.request().isNavigationRequest()) {
      if (path.startsWith('/collection/')) path='/routes/1.html';
      else if (path.startsWith('/product/')) path='/routes/2.html';
      else if (path==='/search' || path==='/cart') path+='/index.html';
    }
    if (notes && route.request().isNavigationRequest() && url.pathname!=='/')
      path=variant==='c23' ? '/index.html' : /^\/notes\/[^/]+$/.test(url.pathname) ? '/routes/1.html' : '/404.html';
    if (sample==='web-fixture' && route.request().isNavigationRequest()) {
      // C emits a single document, the optional reference emits a route manifest.
      path='/index.html';
      if (variant==='reference') {
        const routes=JSON.parse(readFileSync(resolve(directory,'routes.json'),'utf8'));
        const entry=routes.find(r=>r.url===url.pathname+url.search || r.pattern===url.pathname);
        path='/'+(entry?.document || '404.html');
      }
    }
    const file = resolve(directory, '.' + path);
    if (!file.startsWith(resolve(directory)+sep) || !existsSync(file)) return route.abort();
    return route.fulfill({ path: file });
  });
  const id = name => page.getByTestId(name);
  // The original unkeyed frames cover the Rust tab strip. Activate the
  // fixture through the DOM there. Keep real pointer clicks on the C app.
  const tap = name => sample==='apple-tabs' && variant==='reference'
    ? id(name).evaluate(el=>el.click()) : id(name).click();
  const click = label => page.getByText(label,{ exact:true }).click();
  const words = name => id(name).innerText();
  const frames = [];
  async function capture() {
    await page.mouse.move(-1, -1);
    await page.evaluate(() => document.fonts.ready);
    const screenshot = () => page.screenshot({ animations:'disabled', caret:'hide' });
    const data = reference && sample === 'product-tabs'
      ? await (await import('./test-progress.mjs')).atProgressStart(page,screenshot)
      : await screenshot();
    const folder = resolve('build/screens', sample, width+'-'+scheme);
    mkdirSync(folder,{recursive:true});
    writeFileSync(resolve(folder,variant+'-'+frames.length+'.png'),data);
    frames.push(data);
  }
  try {
    await page.goto(origin+'/');
    await page.waitForSelector('body > :not(script,style)');
    if (sample === 'surface-meter') await meterPaint(page,40,0.4,width-48);
    if (sample === 'apple-tabs') await id('row-2').waitFor();
    if (inventory) await id('item-1').waitFor();
    if (control) await control.settle();
    if (sample === 'form-check' || sample === 'reading-room')
      await page.frameLocator('#reference iframe').locator('h1').waitFor();
    if (sample === 'process-identity') await id('identity').waitFor();
    if (sample==='web-fixture') await id('hero-image').evaluate(el=>el.decode());
    if (notes) await id('row-2').waitFor();
    if (sample==='chat') await id('retry').waitFor();
    if (sample==='player') await page.getByRole('button',{name:'Choose tracks…'}).waitFor();
    if (sample==='files') await page.getByRole('button',{name:'Choose folder…'}).waitFor();
    if (sample==='sheet') await page.getByRole('button',{name:'Stock.tsv'}).waitFor();
    if (sample==='shop') await id('best-seller-0').filter({visible:true}).waitFor();
    if (sample==='caltrain') await id('logo').filter({visible:true}).evaluate(img=>img.decode());
    if (sample==='duo-lab') await id('fold-title').filter({visible:true}).waitFor();
    if (sample==='sdui-demo') await id('x3rs-meta').filter({hasText:'X3RS binary frame'}).waitFor();
    if (sample === 'apple-images') {
      await page.getByText('Bundled image loaded').waitFor();
      await page.getByText('Remote image: error').waitFor();
      await id('photo-11').waitFor();
      await page.evaluate(()=>Promise.all([...document.images].filter(img=>img.id!=='failed' &&
        img.dataset.testid !== 'failed' && img.src).map(img=>img.decode())));
    }
    await capture();
    if (sample === 'hello') {
      assert.equal(await page.locator('body').innerText(),'Hello world');
      assert.equal(await page.locator('script').count(),0);
      const bytes = readFileSync(resolve(directory,'index.html'));
      assert.equal(bytes.length,286);
      assert.equal(brotliCompressSync(bytes).length,118);
    } else if (sample === 'studio') {
      await studio(page, id, control, capture);
    } else if (sample === 'apple-gestures') {
      await tryGestures(page,id,capture);
    } else if (sample === 'stocktake') {
      await tryStock(page,id,capture);
    } else if (sample === 'badge') {
      await tryBadge(page,id,capture);
    } else if (sample === 'frame') {
      await tryFrame(page,id,capture);
    } else if (sample === 'navigation-forms') {
      await tryForms(page,id,inventory,capture);
    } else if (sample === 'koma') {
      await tryCapture(page,id,capture);
    } else if (sample === 'sentry') {
      await tryReports(page,id,reports,capture);
    } else if (sample === 'form-check') {
      await tryCheck(page,capture);
    } else if (sample === 'reading-room') {
      await tryReading(page,capture);
    } else if (sample === 'live-video') {
      await tryViewer(page,capture);
    } else if (sample === 'surface-terminal') {
      await tryTerminal(page,id,capture);
    } else if (sample === 'web-fixture') {
      await tryFixture(page,id,capture,variant);
    } else if (notes) {
      await tryNotes(page,id,notes,capture,variant);
    } else if (sample==='local-chat') {
      await tryChat(page,id,capture);
    } else if (sample==='chat') {
      await tryHistory(page,id,capture);
    } else if (sample==='player') {
      await tryPlayer(page,id,capture);
    } else if (sample==='sdui-demo') {
      await trySdui(page,id,capture,server);
    } else if (sample==='fieldbook') {
      await tryFieldbook(page,id,capture);
    } else if (sample==='files') {
      await tryFiles(page,id,capture);
    } else if (sample==='sheet') {
      await trySheet(page,id,capture);
    } else if (sample==='shop') {
      await tryShop(page,id,capture,variant);
    } else if (sample==='caltrain') {
      await tryTrain(page,id,capture);
    } else if (sample==='duo-lab') {
      await tryDuo(page,id,capture);
    } else if (sample === 'apple-navigation') {
      assert.equal(await id('external').getAttribute('href'),'https://example.com');
      await tap('chrome');
      await tap('pad');
      await tap('cover');
      assert.match(await page.locator('meta[name=viewport]').getAttribute('content'),/viewport-fit=cover/);
      await tap('reset');
      await tap('detail');
      await id('detail-ready').waitFor();
      assert.equal(await words('detail-moves'),'1 move');
      assert.equal(new URL(page.url()).pathname,'/detail');
      await capture();
      await page.goBack();
      await id('sheet').waitFor();
      await tap('sheet');
      const modal = page.locator('dialog[open]');
      await modal.waitFor();
      assert.equal(await modal.getAttribute('navigationdetent'),'medium');
      assert.equal(await page.getByText('1',{exact:true}).count(),1);
      await capture();
      if (width < 840) {
        const before = (await modal.boundingBox()).height;
        await page.getByRole('button',{name:'Resize',exact:true}).click();
        assert((await modal.boundingBox()).height>before);
      }
      await tap('sheet-cover');
      await tap('sheet-bar');
      await tap('sheet-reload');
      await tap('sheet-load');
      await page.keyboard.press('Escape');
      await modal.waitFor({state:'hidden'});
      await page.waitForURL('https://exact.test/');
      await tap('fit');
      await modal.waitFor();
      assert.equal(await modal.getAttribute('navigationdetent'),'fit-content');
      assert.equal(await page.getByText('2',{exact:true}).count(),1);
      const height = (await modal.boundingBox()).height;
      await click('Resize sheet');
      assert((await modal.boundingBox()).height>height);
      await click('Toggle bottom edge');
      await capture();
      await click('Close sheet');
      await page.waitForURL('https://exact.test/');
      await id('detail').waitFor();
    } else if (sample === 'apple-list') {
      const search = page.waitForResponse('https://list.example/search/blue');
      // Send a single burst. Driver round trips can exceed the real
      // 300 ms debounce on loaded builders and start a partial search.
      await id('search').evaluate(el => {
        el.focus();
        for (const char of 'blue') {
          el.value += char;
          el.dispatchEvent(new InputEvent('input',{bubbles:true,data:char,inputType:'insertText'}));
        }
      });
      await search;
      // Dispatch both events in one task. On a busy CI host a round trip
      // through the driver can take longer than the debounce itself.
      await id('search').evaluate(el => {
        el.value = 'cancelled';
        el.dispatchEvent(new InputEvent('input',{ bubbles:true }));
        document.querySelector('[data-testid="close-search"]').click();
      });
      await id('search').waitFor({state:'hidden'});
      // Let the cancelled 300 ms debounce expire before releasing page one.
      await page.waitForTimeout(350);
      assert.deepEqual(requests,['/rows/1','/search/blue']);
      answer();
      await id('row-0').waitFor();
      assert.equal(await words('row-0'),'Tile 0');
      assert(await page.locator('[data-testid^="row-"]').count()<30);
      await capture();
      const second = page.waitForResponse('https://list.example/rows/2');
      await id('rows').evaluate(el=>{ el.scrollTop = el.scrollHeight; });
      await second;
      await page.getByText(/^60\|3\|true\|/).waitFor();
      await id('rows').evaluate(el=>{ el.scrollTop = el.scrollHeight; });
      await id('row-59').waitFor();
      assert.equal(await words('row-59'),'Tile 59');
      assert.equal(await id('row-0').count(),0);
      assert.deepEqual(requests,['/rows/1','/search/blue','/rows/2']);
      await capture();
    } else if (sample === 'surface-meter') {
      await tryMeter(page,id,width,capture);
    } else if (sample === 'process-identity') {
      const initial = await words('identity');
      assert.match(initial,/^[\da-f]{8}-[\da-f]{4}-4[\da-f]{3}-[89ab][\da-f]{3}-[\da-f]{12}$/);
      await tap('refresh');
      await id('identity').waitFor();
      assert.equal(await words('identity'),initial);
      await page.reload();
      await id('identity').waitFor();
      assert.notEqual(await words('identity'),initial);
    } else if (sample === 'apple-images') {
      assert(await id('asset').evaluate(el=>el.naturalWidth > 0));
      assert.equal(await id('photo-2').evaluate(el=>getComputedStyle(el).objectFit),'cover');
      await tap('repoint');
      await id('photo-11').evaluate(el=>el.decode());
      assert.match(await id('photo-11').getAttribute('src'),/\/fast$/);
      await tap('cache');
      await tap('retire');
      await id('photo-0').waitFor({state:'hidden'});
      await capture();
    } else if (sample === 'forma-starter') {
      for (const [j,name] of ['primary','secondary','tertiary','icon'].entries()) {
        await tap('starter-'+name);
        assert.equal(await words('starter-count'), (j+1)+(j===0?' action':' actions'));
      }
      await capture();
    } else if (sample === 'apple-tabs') {
      await tap('row-2');
      await id('detail-title').waitFor();
      if (variant==='c23') {
        const behind = id('screen-home');
        assert(await behind.isVisible());
        assert(await behind.evaluate(el=>el.inert));
        assert(await id('screen-detail').evaluate(el=>el===document.activeElement));
        assert.equal(await behind.evaluate(el=>el.getBoundingClientRect().height),page.viewportSize().height);
      }
      await capture();
      await tap('tab-search');
      await id('search-title').waitFor();
      await tap('tab-saved');
      await id('saved-title').waitFor();
      await tap('tab-home');
      await id('detail-title').waitFor();
      await tap('cover');
      await id('cover-panel').waitFor();
      await capture();
      await tap('uncover');
      await id('cover-panel').waitFor({state:'hidden'});
    } else if (sample === 'apple-text') {
      assert.equal(await id('opacity').evaluate(el=>getComputedStyle(el).opacity),'0.5');
      assert.equal(await id('paragraph').evaluate(el=>el.style.lineHeight),'1.5');
      for (const name of ['definition','long-definition'])
        assert.equal((await id(name).boundingBox()).height,(await id('no-definition').boundingBox()).height);
      assert(await id('disabled').isDisabled());
      assert.equal(await words('pre-wrap'),'  Preserved   spacing  ');
      assert.equal(await id('strip').evaluate(el => getComputedStyle(el).scrollSnapType),'x mandatory');
      assert.equal(await id('second').evaluate(el => getComputedStyle(el).scrollSnapAlign),'start');
      const fits = await id('strip').evaluate(el => {
        el.scrollLeft = el.scrollWidth;
        return el.scrollWidth <= el.clientWidth;
      });
      if (!fits) assert(await id('strip').evaluate(el => el.scrollLeft>0));
      else {
        await page.keyboard.press("Tab");
        assert(await id("next-word").evaluate(el=>el.matches(":focus-visible")));
      }
      await capture();
    } else if (sample === 'apple-alerts') {
      await tap('open');
      await id('alert').waitFor();
      await capture();
      await tap('keep');
      // A native dialog dispatches close in a later task.
      await id('state').filter({hasText:/^keep\|1$/}).waitFor();
      assert.equal(await words('state'),'keep|1');
      await tap('widen');
      await click('Disable action');
      await tap('open');
      assert.equal(await words('keep'),'Another action');
      assert(await id('remove').isDisabled());
      await tap('cancel');
      await tap('open-guarded');
      await page.keyboard.press('Escape');
      await id('guarded').waitFor();
      assert.equal(await words('cancels'),'cancels:1');
      await click('Done guarded');
      await tap('open-sheet');
      await click('Resize');
      await capture();
      await tap('close-sheet');
      await id('state').filter({hasText:'keep|4'}).waitFor();
    } else if (sample === 'apple-vectors') {
      assert.equal(await page.locator('[data-testid^="list-row-"]').count(),8);
      await tap('icon-button');
      assert.equal(await words('status'),'Pressed');
      await tap('disable');
      assert(await id('disabled-button').isDisabled());
      await tap('unrelated');
      assert.equal(await words('ticks'),'1');
      await capture();
    } else if (sample === 'product-tabs') {
      await click('Stock');
      await page.getByText('12 in stock.').waitFor();
      await click('Open');
      assert.equal(await page.getByRole('radio',{name:'Open'}).getAttribute('aria-checked'),'true');
      await click('Sort by price');
      await click('Upload more');
      assert.equal(await page.getByLabel('Upload').getAttribute('value'),'0.8');
      await click('Reload');
      await click('Hide promo');
      await click('Delete item');
      await page.getByRole('alertdialog').waitFor();
      await capture();
      await click('Cancel');
      await page.getByRole('alertdialog').waitFor({state:'hidden'});
    } else if (sample === 'apple-appearance') {
      await tap('transparent-hit');
      await tap('restored');
      assert.equal(await words('count'),'2');
      assert(await id('styled-disabled').isDisabled());
      await tap('toggle-disabled');
      await tap('styled-disabled');
      await tap('advance');
      assert.equal(await words('count'),'3');
      assert.equal(await id('faded').evaluate(el => getComputedStyle(el).opacity),'0.5');
      await capture();
      await page.getByText('Valleys').hover();
      await page.getByText('Lake',{exact:true}).waitFor();
      await page.mouse.move(0,0);
      await page.getByText('Water',{exact:true}).waitFor();
    } else if (sample === 'apple-fields') {
      assert.equal(await id('name').getAttribute('placeholder'),'Your name');
      await id('name').fill('Ana');
      await tap('advance');
      assert.equal(await id('name').getAttribute('placeholder'),'Full name');
      assert.equal(await id('name').getAttribute('inputmode'),'email');
      assert.equal(await id('tinted').evaluate(el=>getComputedStyle(el,'::placeholder').color),'rgb(0, 0, 255)');
      assert.equal(await page.getByLabel('Draft').getAttribute('type'),'search');
      await capture();
      await tap('advance');
      assert.equal(await id('name').getAttribute('enterkeyhint'),'done');
    } else if (sample === 'tier2-text') {
      assert(await page.locator('strong').count());
      assert(await page.locator('em').count());
      for (const n of [190,270,330]) {
        await click(n+' pt');
        await page.getByText('exact-text · '+n+' pt',{exact:false}).waitFor();
      }
      await capture();
    }
    assert.deepEqual(errors,[]);
    return frames;
  } finally {
    answer();
    await page.close();
  }
}

let matched = 0;
try {
  for (const sample of selected.length ? selected : apps) {
    try {
      const dir = 'build/web';
      const connected = reference && sample==='sdui-demo';
      execFileSync('make',['web','APP=../apps/'+sample+'/app.contract',
        'SDUI_BACKEND='+(connected ? 'server' : 'local')]);
      for (const [width, scheme] of [[390,'light'],[1024,'dark']]) {
        const identities = sample==='process-identity' && reference
          ? [crypto.randomUUID(), crypto.randomUUID()] : null;
        // The SDK draws extra trace IDs. Record the UUID inputs used for
        // receipts without depending on its internal allocation order.
        const reportIds = sample==='sentry' && reference ? [] : null;
        const reports = reportIds && await exercise(sample,resolve(reference,sample),width,scheme,'reference',identities,reportIds);
        const pair = connected && await (await import('./test-server.mjs')).demoPair(
          (variant,server)=>exercise(sample,dir,width,scheme,variant,null,null,server));
        const actual = pair ? pair[0] : await exercise(sample,dir,width,scheme,'c23',identities,reportIds);
        if (reference) {
          const expected = pair ? pair[1] : reports ?? await exercise(sample,resolve(reference,sample),width,scheme,'reference',identities);
          const count = parityFrames[sample] ?? additionalFrames[sample];
          if (count) assert.equal(expected.length,count,sample+' frame count at '+width);
          assert.equal(actual.length,expected.length);
          for (let i=0;i<actual.length;i++) assert(actual[i].equals(expected[i]), sample+' frame '+i+' differs at '+width);
          matched += actual.length;
        }
      }
      console.log('PASS',sample);
    } catch (err) {
      process.exitCode=1;
      console.error('FAIL',sample,err);
    }
  }
  if (parity) assert.equal(matched,84,'Exact 3 Web screenshot pairs');
  if (reference) console.log('Identical PNG pairs:',matched);
} finally { await browser.close(); }
