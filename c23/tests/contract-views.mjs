// Exercise the Contract front end's standalone fixtures in their own
// documents. Do not supply any data from a live provider.
import assert from 'node:assert/strict';
import {execFileSync} from 'node:child_process';
import {readFileSync} from 'node:fs';
import {chromium} from 'playwright-core';
import {spring, springChecks, keyframes, motionFeel, presence, viewportMotion} from './view-motion.mjs';
import {viewportSegments,viewportGates} from './viewport-segments.mjs';
import {focusBubble} from './focus-bubble.mjs';
import {geometry} from './geometry.mjs';
import {pointerRows} from './pointer-rows.mjs';
import {wheel} from './wheel.mjs';
import {atomPress} from './atom-press.mjs';
import {selectionPopover} from './selection-popover.mjs';
import {buttonCaptions} from './button-captions.mjs';
import {wallClock,platformReads} from './wall-clock.mjs';
import {windowVisibility} from './window-visibility.mjs';
import {badge} from './badge.mjs';
import {widgetKeys} from './widget-keys.mjs';
import {dragHandles} from './drag-handles.mjs';
import {rangeViews} from './range-views.mjs';
import {fieldsets} from './fieldsets.mjs';
import {selects} from './selects.mjs';
import {guardedTurn} from './guarded-turn.mjs';
import {inbox} from './inbox.mjs';
import {queryWindow,queryList} from './query-window.mjs';
import {savedAddress,splitAddress} from './scroll-ownership.mjs';
import {declaredSplits,stackBranches} from './declared-splits.mjs';
import {coveredRows} from './covered-rows.mjs';
import {privateRows} from './private-rows.mjs';
import {replyVisits} from './reply-visits.mjs';
import {conditionalEditor} from './conditional-editor.mjs';
import {visitRequests} from './visit-requests.mjs';
import {openingViews} from './opening-answers.mjs';
import {storefront} from './storefront.mjs';
import {requestValues} from './request-values.mjs';
import {graphql} from './graphql.mjs';
import {visitInputs} from './visit-inputs.mjs';
import {boundDialogs} from './bound-dialogs.mjs';
import {dialogClosure} from './dialog-closure.mjs';
import {documentHeads} from './document-head.mjs';
import {checkWeb} from './contract-reference.mjs';

const listOnly=process.argv.includes('--list-controls');
const controls=process.argv.includes('--compare-controls');
const selected=new Set(process.argv.slice(2).filter(arg=>arg!=='--compare-controls' && arg!=='--list-controls'));
const missing=new Set(selected);
if (controls && !process.env.RUST_EXACT) throw Error('Set RUST_EXACT to the original Exact CLI');
const pixels=controls && await (await import('./contract-pixels.mjs')).contractPixels();
const browser=listOnly ? null : pixels ? pixels.browser : await chromium.launch({executablePath:process.env.CHROMIUM_PATH});
async function check(name, run, dir='contract/corpus', prepare, settle, sequence, options) {
  if (((controls || listOnly) && dir!=='web/tests') || (selected.size && !selected.has(name))) return;
  missing.delete(name);
  if (listOnly) { console.log(name); return; }
  const app='../'+dir+'/'+name+'.contract';
  execFileSync('make',['-s','web','APP='+app],{stdio:'inherit'});
  const body=readFileSync('build/web/index.html');
  if (pixels) {
    const rust=checkWeb(process.env.RUST_EXACT,app,true);
    assert.ok(rust.accepted,app+' refused by Rust');
    await pixels.compare(name,rust.html,body,rust.assets,settle,sequence,options?.beforeCapture);
  }
  const page=await browser.newPage(options?.context ?? {viewport:{width:390,height:810}});
  const errors=[];
  page.on('pageerror',error=>errors.push(error.message));
  page.setDefaultTimeout(5000);
  const url='https://views.invalid/';
  await page.route('**/*',route=>route.request().url()===url ?
    route.fulfill({body,contentType:'text/html'}) : route.abort());
  try {
    if (prepare) await prepare(page);
    await page.goto(url);
    await run(id=>page.getByTestId(id),page,body);
    assert.deepEqual(errors,[]);
    console.log('PASS '+dir+'/'+name);
  } finally { await page.close(); }
}
const css=(el,key)=>el.evaluate((e,k)=>e.style.getPropertyValue(k),key);

try {
  await check('fixtures/shortcuts/app',async (get,page)=>{
    const steps=async ()=>get('stepped').textContent();
    await page.keyboard.press('ArrowRight');
    assert.equal(await steps(),'0');
    await page.getByRole('button',{name:'Dialog'}).click();
    const modal=page.getByRole('dialog');
    assert.equal(await modal.isVisible(),true);
    await page.keyboard.press('ArrowRight');
    assert.equal(await modal.isVisible(),false);
    assert.equal(await steps(),'0');
    await page.keyboard.press('ArrowRight');
    assert.equal(await steps(),'0');
  },'web/tests');
  await check('routes/static-control-paint',async (get,page,body)=>{
    const links=readFileSync('build/web/links/index.html','utf8');
    const missing=readFileSync('build/web/404.html','utf8');
    for (const html of [body.toString(),missing,links]) assert.doesNotMatch(html,/<script\b/);
    for (const html of [body.toString(),missing]) assert.doesNotMatch(html,/:hover\{/);
    const rules=Array.from(links.matchAll(/:hover\{([^}]+)}/g),match=>match[1]);
    assert.equal(rules.length,2);
    const card=rules.find(rule=>rule.includes('#eeeeee'));
    for (const side of ['top','right','bottom','left']) assert.ok(card.includes('border-'+side+'-color:'));
    await page.setContent(links);
    const anchors=page.getByRole('link');
    assert.equal(await anchors.count(),3);
    for (let i=0;i<3;i++) {
      const link=anchors.nth(i);
      await link.hover();
      assert.equal(await link.evaluate(el=>getComputedStyle(el).backgroundColor),
        i===2 ? 'rgb(221, 238, 255)' : 'rgb(238, 238, 238)');
    }
  },'web/tests');
  await check('descriptions',async (get,page)=>{
    async function boxes() {
      return get('page').evaluate(root=>{
        const base=root.getBoundingClientRect();
        return Object.fromEntries([...root.querySelectorAll('[data-testid]')].map(el=>{
          const box=el.getBoundingClientRect();
          return [el.dataset.testid,[box.x-base.x,box.y-base.y,box.width,box.height]];
        }));
      });
    }
    for (let i=0;i<3;i++) {
      if (i) await page.getByRole('button',{name:'Change'}).click();
      const frame=await boxes(), days=i ? 3 : 2;
      assert.equal(frame.outer[3],64);
      assert.equal(frame['cleared-description'][0],48);
      assert.equal(frame['bound-description'][0],i===1 ? 48 : 20);
      assert.equal(frame['rtl-description'][2],392);
      assert.equal(frame.groups[1]-frame.rows[1],days*32+16);
      assert.deepEqual(frame['grouped-Mon'],[90,frame.groups[1],50,16]);
      assert.equal(await get('wide').getAttribute('colspan'),i===1 ? '1' : '2');
      assert.equal(await get('tall').getAttribute('rowspan'),i===1 ? '2' : '0');
      assert.equal(await get('cell-Mon').getAttribute('colspan'),'2');
      assert.equal(await get('cell-Tue').getAttribute('colspan'),'1');
    }
    await page.setViewportSize({width:1200,height:810});
    await page.waitForFunction(()=>document.querySelector('[data-testid=rtl-description]').offsetWidth===360);
  },'web/tests');
  await check('fixtures/snap-change',async (_,page)=>{
    const books=page.getByLabel('Books');
    const frame=()=>page.evaluate(()=>new Promise(resolve=>
      requestAnimationFrame(()=>requestAnimationFrame(()=>requestAnimationFrame(resolve)))));
    async function settle() {
      await frame();
      const label=books.locator('xpath=preceding-sibling::*[1]');
      assert.equal(await label.textContent(),'');
      for (const [left,id] of [[200,'b'],[0,'a']]) {
        await books.evaluate((el,x)=>el.scrollTo(x,0),left);
        await page.waitForFunction(expected=>
          document.querySelector('[aria-label="Books"]').previousElementSibling.textContent===expected,id);
      }
    }
    await settle();
    await page.addInitScript(()=>{
      for (const type of [Element,HTMLElement,Document,Window]) delete type.prototype.onscrollsnapchange;
    });
    await page.reload();
    assert.equal(await books.evaluate(el=>'onscrollsnapchange' in el),false);
    await settle();
  },'web/tests');
  await geometry(check);
  await pointerRows(check);
  await selectionPopover(check);
  await buttonCaptions(check);
  await wallClock(check);
  await platformReads(check);
  await windowVisibility(check);
  await badge(check);
  await widgetKeys(check);
  await dragHandles(check);
  await rangeViews(check);
  await fieldsets(check);
  await selects(check);
  await guardedTurn(check);
  await inbox(check);
  await queryWindow(check);
  await queryList(check);
  await atomPress(check);
  await savedAddress(check);
  await splitAddress(check);
  await declaredSplits(check);
  await stackBranches(check);
  await coveredRows(check);
  await privateRows(check);
  await visitInputs(check);
  await openingViews(check);
  await visitRequests(check);
  await conditionalEditor(check);
  await replyVisits(check);
  await check('fixtures/storefront/app',storefront,'web/tests');
  await graphql(check);
  await requestValues(check);
  await boundDialogs(check);
  await dialogClosure(check);
  await documentHeads(check);
  await check('styles',async get=>{
    assert.equal(await css(get('card'),'padding'),'16px');
    assert.equal(await css(get('card'),'gap'),'10px');
    assert.equal(await css(get('tight'),'padding'),'4px');
    assert.equal(await css(get('tight'),'background-color'),'rgb(0, 0, 0)');
    assert.equal(await get('chip').evaluate(e=>getComputedStyle(e).font===getComputedStyle(e.parentElement).font),true);
    assert.equal(await css(get('chip'),'opacity'),'0.5');
    assert.equal(await get('chip').evaluate(e=>getComputedStyle(e).padding),'0px');
    await get('chip').click();
    assert.equal(await css(get('chip'),'padding'),'12px');
    assert.equal(await css(get('chip'),'opacity'),'1');
    await get('chip').click();
    assert.equal(await get('chip').evaluate(e=>getComputedStyle(e).padding),'0px');
    assert.equal(await css(get('calc'),'width'),'calc(100% - 89px)');
  });
  await check('style-branches',async get=>{
    assert.equal(await css(get('sheet'),'margin-top'),'auto');
    assert.equal(await css(get('sheet'),'width'),'50%');
    assert.equal(await css(get('sheet'),'height'),'auto');
  });
  await check('grouped-touch',async get=>{
    assert.equal(await get('context-choice').isVisible(),false);
    await get('context-source').click({button:'right'});
    await get('context-choice').click();
    assert.equal(await get('context-choice').isVisible(),false);
    await get('toggle').click();
    await get('info').click();
    await get('open').click();
    assert.equal(await get('facts').textContent(),'true 1 1');
    await get('delete-item').click();
    await get('remove-confirm').click();
    assert.equal(await get('remove-confirm').isVisible(),false);
  });
  await check('viewport',async(get,page)=>{
    await get('narrow').waitFor();
    await page.setViewportSize({width:900,height:700});
    await get('wide').waitFor();
    assert.equal(await get('rail').getAttribute('aria-orientation'),'vertical');
    await page.setViewportSize({width:899,height:700});
    await get('narrow').waitFor();
  });
  await check('scroll',async (get,page)=>{
    const rows=get('rows');
    assert.equal(await css(rows,'scroll-behavior'),'smooth');
    assert.equal(await rows.evaluate(e=>e.scrollTop),0);
    await get('above').click();
    await page.waitForFunction(el=>el.scrollTop===600,await rows.elementHandle());
    await rows.evaluate(e=>e.scrollTo({top:120,behavior:'instant'}));
    await get('above').click();
    assert.equal(await rows.evaluate(e=>e.scrollTop),120);
  });
  await check('z-index',async get=>{
    for (const value of ['auto','0','2','-2']) {
      for (const id of ['flex-red','grid-red','positioned-red'])
        assert.equal(await css(get(id),'z-index'),value);
      assert.equal(await css(get('positioned-red'),'inset'),'');
      assert.equal(await css(get('flex-blue'),'margin-left'),'-100px');
      await get('advance').click();
    }
  });
  await check('accessibility',async get=>{
    await get('first').waitFor();
    assert.ok(await get('first').evaluate(async el=>{
      await new Promise(requestAnimationFrame);
      return el===document.activeElement && el.matches(':focus-visible');
    }));
    assert.equal(await get('first').getAttribute('autofocus'),'');
    assert.equal(await get('toggle').getAttribute('autofocus'),null);
    assert.equal(await get('mixed').getAttribute('aria-pressed'),'mixed');
    assert.equal(await get('inert-box').evaluate(e=>e.inert),true);
    assert.equal(await get('heading').evaluate(e=>e.localName),'h2');
    assert.equal(await get('level-only').evaluate(e=>e.localName),'div');
    assert.equal(await get('level-only').getAttribute('aria-level'),'2');
    assert.equal(await get('unnamed').getAttribute('aria-label'),'');
    assert.equal(await get('guide').evaluate(el=>el.localName),'a');
    assert.equal(await get('guide').getAttribute('href'),'https://example.com/');
    assert.equal(await get('guide').evaluate(el=>el.tabIndex),0);
    assert.equal(await get('destinations').getAttribute('role'),'list');
    assert.equal(await get('destinations').getByRole('link').count(),3);
    await get('other').click();
    assert.equal(await get('live-count').textContent(),'Count 1');
    await get('name-it').click();
    assert.equal(await get('unnamed').getAttribute('aria-label'),'Add');
    assert.equal(await get('live-count').getAttribute('aria-live'),'polite');
  });
  await check('routes/history-commits-native-cold',async (get,page)=>{
    async function checkTab(other) {
      // Both published pages keep the root's literal key "0". URL and
      // conditional controls change independently of the covered pane.
      await get('visit-home').waitFor();
      await get('back').waitFor({state:other?'visible':'hidden'});
      assert.equal(await get('visit-other').isVisible(),false);
      if (other) assert.equal(await get('visit-other').evaluate(e=>e.inert),true);
      assert.equal(new URL(page.url()).pathname,other?'/other':'/');
      assert.equal(await get('back').isVisible(),other);
    }
    await checkTab(false);
    await get('other-link').click();
    await checkTab(true);
    await page.goBack();
    await checkTab(false);
    await page.goForward();
    await checkTab(true);
    // A tab's root has no earlier visit in its own stack.
    await get('back').click();
    await checkTab(true);
    const html=readFileSync('build/web/other/index.html');
    await page.route('**/other',route=>route.fulfill({body:html,contentType:'text/html'}));
    await page.reload();
    await checkTab(true);
  },'web/tests');
  await check('routes/history-commits-split',async get=>{
    const route=get('route');
    assert.equal(await route.textContent(),'List');
    assert.equal(await route.evaluate(el=>el.localName),'h2');
    await get('detail').click();
    assert.equal(await route.textContent(),'Detail');
    assert.equal(await route.evaluate(el=>el.localName),'h2');
  },'web/tests');
  await check('tabs',async(get,page)=>{
    const location=()=>new URL(page.url()).pathname;
    await get('home-title').waitFor();
    await get('say').click();
    assert.equal(await get('toast').textContent(),'Saved');
    await get('toast').click();
    await get('open-1').click();
    assert.equal(location(),'/item/1');
    const title=page.locator('[data-testid^=item-title-]:visible');
    await title.waitFor();
    const visit=await title.getAttribute('data-testid');
    assert.equal(await title.innerText(),'Item 1');
    await get('tab-saved').click();
    await get('open-note').click();
    assert.equal(location(),'/note');
    await get('tab-home').click();
    assert.equal(await title.getAttribute('data-testid'),visit);
    await get('back-item').click();
    await get('open-full').click();
    assert.equal(await get('tabs').isVisible(),false);
    await get('back-full').click();
    await get('tab-saved').click();
    await get('note-title').waitFor();
    await get('back-note').click();
    await get('saved-title').waitFor();
  });
  await check('insets',async(get,page)=>{
    const meta=await page.locator('meta[name=viewport]').getAttribute('content');
    assert.match(meta,/viewport-fit=cover/);
    assert.match(meta,/interactive-widget=resizes-visual/);
    await get('idle').waitFor();
    const matches=(id,key,hex)=>get(id).evaluate((el,{key,hex})=>{
      const probe=document.createElement('span');
      probe.style.color=hex;
      document.body.append(probe);
      try { return getComputedStyle(el)[key]===getComputedStyle(probe).color; }
      finally { probe.remove(); }
    },{key,hex});
    assert.ok(await matches('retain','backgroundColor','#7676801f'));
    assert.ok(await matches('idle','color','#3c3c4399'));
    assert.ok(await matches('note','borderTopColor','#3c3c431f'));
    assert.equal(await get('retain').getAttribute('data-exact-retain-focus'),'');
    await page.emulateMedia({colorScheme:'dark'});
    assert.ok(await matches('retain','backgroundColor','#7676803d'));
    assert.ok(await matches('idle','color','#ebebf599'));
    assert.ok(await matches('note','borderTopColor','#54545880'));
    await page.emulateMedia({colorScheme:'light'});
    await get('note').fill('Draft');
    await get('editing').waitFor();
    await get('retain').click();
    assert.equal(await get('note').evaluate(e=>e===document.activeElement),true);
    await get('dismiss').click();
    await get('idle').waitFor();
    assert.equal(await get('note').inputValue(),'Draft');
    assert.equal(await get('under').getAttribute('aria-label'),'Under the note');
    assert.equal(await get('under').textContent(),'');
  });
  await check('let',async (get,page)=>{
    const press=id=>get(id).click();
    await press('step');
    assert.equal(await get('counts').textContent(),'6 5 5');
    await press('small');
    assert.equal(await get('label').textContent(),'small 3');
    await press('big');
    assert.equal(await get('label').textContent(),'big 30');
    await press('place');
    assert.equal(await get('spot').textContent(),'2,8');
    await press('clear');
    assert.equal(await get('spot').textContent(),'0,0');
    await press('read');
    assert.equal(await get('room').textContent(),'300 600');
    await page.locator('#bay').evaluate(el=>el.style.height='259.5px');
    await press('read');
    assert.equal(await get('room').textContent(),'259.5 519');
    await press('double');
    await press('say');
    assert.equal(await get('doubled').textContent(),'12');
    assert.equal(await get('said').textContent(),'child');
    assert.equal(await get('label').textContent(),'big 30');
  });
  await check('segments',viewportSegments);
  await viewportGates(check);
  await check('fixtures/mode-viewport/app',async (get,page)=>{
    const gap=()=>get('boundary').evaluate(el=>getComputedStyle(el).rowGap);
    await page.setViewportSize({width:640,height:400});
    await page.waitForFunction(()=>document.querySelector('[data-testid="width"]')?.textContent==='640');
    assert.equal(await gap(),'4px');
    await get('flip').click();
    assert.equal(await gap(),'8px');
    await page.setViewportSize({width:390,height:810});
    await page.waitForFunction(()=>document.querySelector('[data-testid="width"]')?.textContent==='390');
    assert.equal(await gap(),'8px');
    await get('flip').click();
    assert.equal(await gap(),'4px');
  },'web/tests');
  await viewportMotion(check);
  await check('caltrain-home/hover',async get=>{
    const state=()=>Promise.all(['count','hot','outer'].map(id=>get(id).textContent()));
    assert.deepEqual(await state(),['0','','false']);
    await get('first').hover();
    assert.deepEqual(await state(),['1','first','false']);
    await get('second').hover();
    assert.deepEqual(await state(),['3','second','true']);
    await get('panel').hover();
    assert.deepEqual(await state(),['4','','true']);
    await get('remove').click();
    assert.equal(await get('second').isVisible(),false);
    assert.deepEqual(await state(),['4','','false']);
    await get('first').hover();
    assert.deepEqual(await state(),['5','first','false']);
  },'web/tests');
  await check('root-styles',async get=>{
    const style=(key,prop)=>get(key).evaluate((el,p)=>getComputedStyle(el)[p],prop);
    const colors=['rgb(255, 0, 0)','rgb(0, 0, 255)','rgb(0, 128, 0)'];
    for (let i=0;i<3;i++) {
      if (i) await get('next').click();
      assert.equal(await style('choice','color'),colors[i]);
      assert.equal(await css(get('choice'),'width'),i?'40px':'20px');
      assert.equal(await style('row-red','color'),colors[0]);
      assert.equal(await style('row-blue','color'),colors[1]);
      assert.equal(await style('effects','rotate'),['none','y 30deg','0deg'][i]);
      assert.equal(await style('effects','filter'),i===1?'contrast(1.5) blur(2px)':'none');
    }
  },'web/tests');
  await check('svg-filters',async (_,page)=>{
    const filter=page.locator('svg filter');
    assert.equal(await filter.getAttribute('filterUnits'),'userSpaceOnUse');
    assert.equal(await filter.getAttribute('color-interpolation-filters'),'sRGB');
    assert.deepEqual(await filter.locator('feMergeNode').evaluateAll(nodes=>nodes.map(n=>n.getAttribute('in'))),
      ['SourceGraphic','dark','light']);
    assert.equal(await page.locator('svg path').getAttribute('filter'),'url(#raised)');
    assert.equal(await page.locator('svg').evaluate(el=>getComputedStyle(el).backgroundColor),'rgb(128, 128, 128)');
  },'web/tests');
  await check('fixtures/viewport/pixel-ratio',async (get,page)=>{
    const session=await page.context().newCDPSession(page);
    try {
      for (const deviceScaleFactor of [1.5,2.25,1.75]) {
        await session.send('Emulation.setDeviceMetricsOverride',{width:700,height:420,deviceScaleFactor,mobile:false});
        await session.send('Emulation.setEmulatedMedia',{features:[{name:'resolution',value:deviceScaleFactor+'dppx'}]});
        await page.waitForFunction(n=>document.querySelector('[data-testid=ratio]').textContent===String(n),deviceScaleFactor);
        assert.equal(await get('optional').textContent(),String(deviceScaleFactor));
        assert.equal(await get('width').textContent(),'700');
      }
      await page.evaluate(()=>dispatchEvent(new PageTransitionEvent('pagehide')));
      await session.send('Emulation.setDeviceMetricsOverride',{width:800,height:420,deviceScaleFactor:3,mobile:false});
      await page.waitForFunction(()=>window.innerWidth===800);
      await page.evaluate(()=>new Promise(resolve=>requestAnimationFrame(()=>requestAnimationFrame(()=>resolve()))));
      assert.equal(await get('ratio').textContent(),'1.75');
    } finally { await session.detach(); }
  },'web/tests');
  springChecks();
  await check('spring',spring);
  await check('transition',async get=>{
    const properties=await get('hello').evaluate(el=>getComputedStyle(el).transitionProperty);
    assert.deepEqual(properties.split(', '),['opacity','translate']);
    await get('toggle').click();
    assert.equal(await css(get('hello'),'opacity'),'0');
  });
  await check('keyframes',keyframes);
  await check('motion-feel',motionFeel);
  await check('presence',presence);
  await check('focus-bubble',focusBubble);
  await check('fixtures/wheel',wheel,'web/tests');
  await check('inline-image',async get=>{
    assert.equal(await css(get('dot'),'vertical-align'),'middle');
    assert.equal(await css(get('emoji-b'),'vertical-align'),'-0.2em');
    assert.equal(await get('emoji-b').getAttribute('alt'),':wave:');
    assert.equal(await get('message').textContent(),'hello  there');
  });
  assert.deepEqual([...missing],[],'Unknown Contract test names');
} finally { await browser?.close(); }
