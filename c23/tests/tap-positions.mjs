// Run both original Contracts through the Web publisher, including the
// action(TapEvent) prop and the mounted gesture's two-coordinate label.
import assert from 'node:assert/strict';
import {execFileSync} from 'node:child_process';
import {readFileSync} from 'node:fs';
import {chromium} from 'playwright-core';
import {checkWeb} from './contract-reference.mjs';
import {contractPixels} from './contract-pixels.mjs';

const compare=process.argv.includes('--compare');
if (compare && !process.env.RUST_EXACT) throw Error('Set RUST_EXACT to the original Exact CLI');
const pixels=compare && await contractPixels();
const browser=pixels ? pixels.browser : await chromium.launch({executablePath:process.env.CHROMIUM_PATH});
async function run(source,test) {
  const app='../'+source;
  execFileSync('make',['-s','web','APP='+app],{stdio:'inherit'});
  const body=readFileSync('build/web/index.html');
  const ready=page=>page.waitForFunction(()=>{
    const box=document.querySelector('[data-exact-gesture]');
    return !!box?.$gestureDetach || box?.style.touchAction==='manipulation';
  },null,{timeout:5000});
  if (pixels) {
    const rust=checkWeb(process.env.RUST_EXACT,app,true);
    assert.ok(rust.accepted,app+' refused by Rust');
    const name=source.split('/').at(-1).split('.')[0];
    return pixels.compare(name,rust.html,body,rust.assets,ready,
      (page,shot)=>test(page,id=>page.getByTestId(id),shot));
  }
  const page=await browser.newPage();
  page.setDefaultTimeout(5000);
  const errors=[];
  page.on('pageerror',error=>errors.push(error));
  const url='https://taps.invalid/';
  await page.route('**/*',route=>route.request().url()===url
    ? route.fulfill({contentType:'text/html',body}) : route.abort());
  try {
    await page.goto(url);
    await ready(page);
    await test(page,id=>page.getByTestId(id),()=>{});
    assert.deepEqual(errors,[]);
  } finally { await page.close(); }
}

async function taps(target,count=2) {
  await target.evaluate((el,n)=>{
    for (let j=0;j<n;j++) for (const type of ['pointerdown','pointerup']) {
      el.dispatchEvent(new PointerEvent(type,{pointerId:1,pointerType:'touch',clientX:10,clientY:10,bubbles:true}));
    }
  },count);
}

try {
  await run('contract/tests/fixtures/tap-positions.contract',async (page,id,shot)=>{
    const photos=page.locator('[data-exact-gesture]');
    const result=()=>id('result').textContent();
    await photos.first().dblclick({position:{x:32,y:20}});
    assert.equal(await result(),'32');
    await shot('direct');
    const box=await photos.last().boundingBox();
    const cdp=await page.context().newCDPSession(page);
    await cdp.send('Emulation.setTouchEmulationEnabled',{enabled:true,maxTouchPoints:2});
    // Chromium accepts timestamps in seconds. Keep the two contacts 120 ms
    // apart even when another compiler job delays the intermediate assertion.
    const start=Date.now()/1000;
    const touch=async timestamp=>{
      await cdp.send('Input.dispatchTouchEvent',{type:'touchStart',timestamp,touchPoints:[{x:box.x+42,y:box.y+25}]});
      await cdp.send('Input.dispatchTouchEvent',{type:'touchEnd',timestamp:timestamp+0.025,touchPoints:[]});
    };
    await touch(start);
    assert.equal(await result(),'32');
    await touch(start+0.12);
    assert.equal(await result(),'49');
    await shot('bound');
  });
  await run('web/tests/fixtures/mounted-taps.contract',async (page,id,shot)=>{
    const el=id('always');
    async function state(count,label) {
      assert.equal(await id('count').textContent(),String(count));
      assert.equal(await id('last').textContent(),label);
    }
    // Reproduce web/tests/mounted-taps-browser.test.mjs. The final up on
    // a child provides the position in the gesture owner's local space.
    await el.evaluate(box=>{
      box.parentElement.style.scale='1.5';
      box.style.translate='40px 10px';
      box.style.scale='2';
      const rect=box.getBoundingClientRect();
      for (const x of [72,73,74,75]) {
        box.firstElementChild.dispatchEvent(new PointerEvent(x%2 ? 'pointerup' : 'pointerdown',{
          pointerId:1,bubbles:true,clientX:rect.left+x,clientY:rect.top+45,
        }));
      }
      box.parentElement.style.scale='';
    });
    await state(1,'always 25,15');
    await shot('scaled');
    const turn=async (css,collapse=false)=>el.evaluate((box,{css,collapse})=>{
      box.style.cssText=css;
      const rect=box.getBoundingClientRect();
      for (let i=0;i<4;i++) {
        if (i===3 && collapse) box.style.scale='0';
        box.dispatchEvent(new PointerEvent(i%2 ? 'pointerup' : 'pointerdown',{
          pointerId:1,bubbles:true,clientX:rect.left+rect.width/4,clientY:rect.top+rect.height/4,
        }));
      }
      const label=document.querySelector('[data-testid=last]').textContent;
      return label.split(' ')[1].split(',').map(n=>Math.round(n*1000)/1000);
    },{css,collapse});
    for (const [angle,y] of [['x 60deg',10],['y 60deg',10],['.25turn',30]])
      assert.deepEqual(await turn('width:100px;height:40px;rotate:'+angle),[25,y]);
    assert.deepEqual(await turn('width:200.5px;height:80.5px'),[50.125,20.125]);
    const border='width:100px;height:60px;box-sizing:border-box;border:3px solid;padding:8px';
    assert.deepEqual(await turn(border),[22,12]);
    await turn(border,true);
    await state(6,'always 22,12');
    // Keep the interval between taps independent of the browser driver's
    // round trip. Read back every intermediate count, including the two
    // cases in which removing a gesture target cancels its first tap.
    const transitions=await page.evaluate(async ()=>{
      const byId=id=>document.querySelector('[data-testid="'+id+'"]');
      const history=[];
      for (const action of ['Toggle','later','Toggle','Toggle','later','later','b','Swap','b','b','Replace','c','c']) {
        if (/^[A-Z]/.test(action)) {
          [...document.querySelectorAll('button')].find(el=>el.textContent===action).click();
        } else {
          const target=byId(action);
          for (const type of ['pointerdown','pointerup'])
            target.dispatchEvent(new PointerEvent(type,{pointerId:1,pointerType:'touch',clientX:10,clientY:10,bubbles:true}));
        }
        await Promise.resolve();
        if (byId(action)) history.push([byId('count').textContent,byId('last').textContent]);
      }
      return history;
    });
    assert.deepEqual(transitions,[
      ['6','always 22,12'],['6','always 22,12'],['7','later'],
      ['7','later'],['8','b'],['8','b'],['8','b'],['9','c'],
    ]);
    await shot('replaced');
    // Cancellation or escaping the tap slop invalidates a pending
    // sequence, even if the final release is back on the original point.
    await id('c').evaluate(box=>{
      function sample(type,x=10) {
        box.dispatchEvent(new PointerEvent('pointer'+type,{
          pointerId:3,pointerType:'touch',bubbles:true,clientX:x,clientY:10,
        }));
      }
      sample('down'); sample('up');
      sample('down'); sample('cancel');
      sample('down'); sample('up');
      sample('down'); sample('move',20); sample('up');
      sample('down'); sample('up');
    });
    await state(9,'c');
    await page.evaluate(()=>dispatchEvent(new PageTransitionEvent('pagehide')));
    await taps(id('c'));
    await state(9,'c');
  });
  console.log('PASS tap-positions, mounted-taps'+(pixels ? ' (6 identical PNG pairs)' : ''));
} finally { await browser.close(); }
