import { expect, test } from 'bun:test';
import { existsSync, mkdtempSync, readFileSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { resolve } from 'node:path';
import { cdpBrowser } from '../../tools/browser/launch.mjs';
import { firstPresentationAfter } from './bar-frames.mjs';
import { fixtureReady, scriptIn } from './support/browser.mjs';
import {
  byId, afterFrame, contract, publishedPage, publish, browserPage, input, releaseVelocity, drag, measureMove,
  seedOnce, transitionSource, controlledAnimation, timedReadings, transitionDrag, springDeclaration,
  springFrames, springWritesAcrossFrames,
} from './height-drag.mjs';

test('height presentation can follow a later main frame carrying the paint', () => {
  const id = (source_id, sequence_number) => ({source_id, sequence_number});
  const request = (key, frame) => ({
    name: 'AnimationFrame', ph: 'b', args: {id: key, animation_frame_timing_info: {begin_frame_id: frame}},
  });
  const receipt = (key, frame, ts) => ({
    name: 'AnimationFrame::Presentation', ts, args: {id: key, begin_frame_id: frame},
  });
  const painted = {sequence: 20, paint: 100, commit: 105};
  const requests = [request('old', id(4, 19)), request('painted', id(4, 20)),
    request('other', id(5, 21)), request('later', id(4, 21))];
  const unrelated = [...requests, receipt('painted', id(4, 20), 104),
    receipt('other', id(5, 21), 106), receipt('old', id(4, 21), 107)];
  expect(firstPresentationAfter(unrelated, painted)).toBeUndefined();
  expect(firstPresentationAfter([...unrelated, receipt('later', id(4, 22), 108),
    receipt('painted', id(4, 20), 109)], painted)).toBe(108);
  expect(firstPresentationAfter([...unrelated, receipt('painted', id(4, 20), 108)], painted)).toBe(108);
});

const delivery = 'deliver({height: shown, velocity, stopPropagation() {}});';
const write = "target.style.setProperty('height', value + 'px', 'important');";
const seeds = [
  ['move turn', 'plain', 'follow(next);',
    'follow(next); deliver({height: shown, velocity: 0, stopPropagation() {}});', 'zero turns'],
  ['twice', 'plain', delivery, `${delivery} ${delivery}`, 'release delivers once'],
  ['cancel delivers', 'touch-cancel', "end.type !== 'pointerup' || ", '', 'aborted gesture delivers no release'],
  ['stuck height', 'bound', 'settle(shown, velocity);',
    "target.style.setProperty('height', shown + 'px', 'important');", 'settled height agrees'],
  ['velocity sign', 'plain', delivery,
    'deliver({height: shown, velocity: -velocity, stopPropagation() {}});', 'weighted CSS pixels per second'],
  ['ignores max-height', 'bounded', write, `target.style.maxHeight = 'none'; ${write}`, 'height after move'],
  ['contact listener leak', 'removed', 'listeners.abort();', '', 'retirement removes contact listeners'],
  ['ineligible target', 'content-box', 'if (!live() || !Number.isFinite(eligibleHeight())) return cancel();',
    '', 'an ineligible target retires capture before release'],
  ['extra target style write', 'plain', write, `target.style.opacity = '0.5'; ${write}`,
    'one target height write and zero turns, bindings or other writes per move'],
];

test('published photo handles measure the clip and drive their named ancestor', async () => {
  const dir = mkdtempSync(resolve(tmpdir(), 'exact-photo-geometry-'));
  const source = readFileSync(resolve(import.meta.dir, 'fixtures/gestures-extra.contract'), 'utf8');
  const browser = await cdpBrowser();
  let out;
  const server = Bun.serve({hostname:'127.0.0.1', port:0, fetch(request) {
    const path = new URL(request.url).pathname;
    return new Response(Bun.file(resolve(out, path === '/' ? 'index.html' : path.slice(1))));
  }});
  try {
    for (const dev of [false,true]) {
      const name = dev ? 'development' : 'release';
      await publish(dir, name, source, dev);
      out = resolve(dir, name, 'out');
      const page = await browserPage(browser, server.url.href, byId('geometry'));
      try {
        await fixtureReady(page, 'initial transform geometry', `${byId('geometry')}.textContent==='200/200/200/200'`);
        const count = 'document.querySelector("[data-transformdragfor]").textContent';
        expect(await page.evaluate(count)).toBe('1');
        expect(await page.evaluate("getComputedStyle(document.querySelector('[data-transformdragfor]')).touchAction")).toBe('none');
        await page.evaluate("const photo=document.getElementById('photo'), clip=photo.parentElement; photo.style.scale='1.5';photo.style.translate='10px 2px'");
        await page.evaluate(afterFrame);
        expect(await page.evaluate(count)).toBe('1');
        await page.evaluate(`const sheet=document.head.appendChild(document.createElement('style'));
          const width=value=>{sheet.textContent=':has(> #photo){width:'+value+'px!important}'};width(160.5)`);
        await fixtureReady(page, 'resized transform geometry', `${byId('geometry')}.textContent==='160.5/200/160.5/200'`);
        expect(await page.evaluate(count)).toBe('2');
        await page.evaluate("const handle=photo.querySelector('[data-transformdragfor]');handle.remove();width(140)");
        await page.evaluate(afterFrame);
        expect(await page.evaluate(`${byId('geometry')}.textContent`)).toBe('160.5/200/160.5/200');
        await page.evaluate('photo.append(handle)');
        await fixtureReady(page, 'remounted transform geometry', `${byId('geometry')}.textContent==='140/200/140/200'`);
        expect(await page.evaluate(count)).toBe('3');
        await page.evaluate("sheet.textContent+='#photo{width:230.75px!important;height:135.5px!important}'");
        await fixtureReady(page, 'clip precedes the larger photo in geometry',
          `${byId('geometry')}.textContent==='140/200/230.75/135.5'`);
        expect(await page.evaluate(count)).toBe('4');
        await page.evaluate("sheet.textContent+=':has(> #photo){box-sizing:content-box;padding-left:9.25px}'");
        await fixtureReady(page, 'clip padding contributes to the viewport',
          `${byId('geometry')}.textContent==='149.25/200/230.75/135.5'`);
      } finally { await page.close(); }
      await checkPhotoInput(browser,server.url.href);
    }
    const start = source.indexOf('      column overflow='), end = source.indexOf('      text size',start);
    const repeated = source.slice(0,start) + '      for row in [1, 2] key=row:\n' +
      source.slice(start,end).replace(/^ +/gm, spaces => spaces + '  ') + source.slice(end);
    await publish(dir, 'rows', repeated.replace('height=320','height=600'), false);
    out = resolve(dir,'rows','out');
    const rows = await browserPage(browser,server.url.href,byId('geometry'));
    try {
      await fixtureReady(rows, 'both mounted rows receive geometry',
        `document.querySelector('[data-transformdragfor]')?.textContent==='2'`);
      expect(await rows.evaluate(`const handles=[...document.querySelectorAll('[data-transformdragfor]')];
        handles.length===2 && handles.every(h=>h.getAttribute('data-transformdragfor')===h.parentElement.id) &&
        handles[0].parentElement.id!==handles[1].parentElement.id`)).toBe(true);
      await rows.evaluate(`const [first,second]=handles.map(h=>h.parentElement), sheet=document.head.appendChild(document.createElement('style'));
        const width=value=>{sheet.textContent='#'+CSS.escape(second.id)+'{width:'+value+'px!important}'}; width(140.5)`);
      await fixtureReady(rows, 'resized photo in the second active row',
        `${byId('geometry')}.textContent==='200/200/140.5/200'`);
      expect(await rows.evaluate('handles[0].textContent')).toBe('3');
      const [x,y] = await rows.evaluate('const box=handles[1].getBoundingClientRect(); [box.x+18,box.y+box.height/2]');
      const mouse = input(rows, false, x, y, 'real');
      await mouse('down',0,0);
      await mouse('move',0,16,12);
      await mouse('move',0,36,60);
      expect(await rows.evaluate('[first,second].map(n=>parseFloat(getComputedStyle(n).translate))')).toEqual([0,48]);
      await mouse('up',0,58,60);
      expect(await rows.evaluate(`${byId('release')}.textContent`)).toBe('1|48|0|1');
      await rows.evaluate("first.remove(); width(136.25)");
      await fixtureReady(rows, 'surviving row receives its next geometry',
        `${byId('geometry')}.textContent==='200/200/136.25/200'`);
    } finally { await rows.close(); }
  } finally { await browser.close(); server.stop(true); rmSync(dir,{recursive:true,force:true}); }
}, 30000);

async function checkPhotoInput(browser,address) {
  const page = await browserPage(browser,address,byId('release'));
  try {
    await fixtureReady(page,'photo handle mounted',`${byId('geometry')}.textContent==='200/200/200/200'`);
    const pose = () => page.evaluate(`${byId('release')}.textContent.split('|').map(Number)`);
    const origin = await page.evaluate("let target=document.getElementById('photo'),handle=target.querySelector('[data-transformdragfor]');const r=handle.getBoundingClientRect();[r.x+15,r.y+r.height/2]");
    await page.evaluate("const calls=[]; const release=handle.$trelease; handle.$trelease=(...values)=>{calls.push(values); release(...values)}");
    const [x,y] = origin;
    const mouse = input(page,false,x,y,'real');
    await mouse('down',0,0);
    await mouse('move',0,16,12);
    await mouse('move',0,36,60);
    // The first movement crosses the recognition threshold and anchors the photo.
    expect(await page.evaluate('parseFloat(getComputedStyle(target).translate)')).toBe(48);
    expect(await pose()).toEqual([0,0,0,1]);
    await mouse('up',0,58,60);
    expect(await pose()).toEqual([1,48,0,1]);
    expect(await page.evaluate("calls.length===1 && calls[0].length===6 && calls[0].every(Number.isFinite)")).toBe(true);
    expect(await page.evaluate("handle.style.translate")).toBe('');
    expect(await page.evaluate("getComputedStyle(target).rotate")).toBe('none');
    await page.evaluate("document.head.appendChild(document.createElement('style')).textContent='#photo{width:150px!important}'");
    await fixtureReady(page, 'a narrower photo is ready for pinch', `${byId('geometry')}.textContent==='200/200/150/200'`);
    await page.call('Emulation.setTouchEmulationEnabled',{enabled:true,maxTouchPoints:2});
    const touch = (type,points) => page.call('Input.dispatchTouchEvent',{
      type, touchPoints:points.map(([px,py],i)=>({x:px,y:py,id:i+1})),
    });
    await touch('touchStart',[[90,y]]);
    await touch('touchStart',[[90,y],[140,y]]);
    for (const spread of [30,36,43,50]) {
      await touch('touchMove',[[115-spread,y-2],[115+spread,y+2]]);
    }
    const ratio = Math.hypot(100,4)/50;
    await fixtureReady(page,'last pinch sample presented',`Math.abs(Number(getComputedStyle(target).scale)-${ratio})<0.0001`);
    const pinched = await page.evaluate('Number(getComputedStyle(target).scale)');
    expect(pinched).toBeCloseTo(ratio,4);
    expect(await page.evaluate("getComputedStyle(target).rotate")).toBe('none');
    expect((await pose())[0]).toBe(1);
    await touch('touchEnd',[]);
    const settled = await pose();
    expect(settled[0]).toBe(2);
    expect(settled[3]).toBeCloseTo(pinched,4);
    expect(settled[1]).toBeCloseTo(40 + (48-40)*ratio,1);
    expect(settled[2]).toBeCloseTo((y-100)*(1-ratio),1);
    const authored = await page.evaluate('[target.style.translate,target.style.scale]');
    const pos = await page.evaluate('const clip=target.parentElement.getBoundingClientRect();[clip.x+100,clip.y+10]');
    const finger = input(page,true,...pos,'real');
    await finger('down',0,0);
    await finger('move',15,16);
    await finger('move',45,40);
    expect(await page.evaluate('target.style.translate')).not.toBe(authored[0]);
    await finger('cancel',45,60);
    expect(await pose()).toEqual(settled);
    expect(await page.evaluate('[target.style.translate,target.style.scale]')).toEqual(authored);
    for (const owner of ['handle','target','target.parentElement']) {
      await page.evaluate("target=document.getElementById('photo');handle=target.querySelector('[data-transformdragfor]')");
      await finger('down',0,0);
      await finger('move',15,16);
      await finger('move',45,40);
      await fixtureReady(page,`${owner} drag moved the photo`,`target.style.translate!==${JSON.stringify(authored[0])}`);
      await page.evaluate(`${owner}.setAttribute('data-k','new-generation')`);
      await fixtureReady(page,'recycled owner released the photo',`target.style.translate===${JSON.stringify(authored[0])}`);
      await finger('up',45,60);
      expect(await pose()).toEqual(settled);
    }
    expect(page.errors).toEqual([]);
  } finally { await page.close(); }
}

test('published height drags follow trusted pointer samples and release once', async () => {
  const dir = mkdtempSync(resolve(tmpdir(), 'exact-height-drag-'));
  const products = new Map();
  let browser, server;
  try {
    const down = [[10, 10], [60, 27], [100, 46]];
    const cases = [
      { name: 'plain', moves: [[-10, 10], [-30, 45], [-50, 80]], releaseOutside: true },
      { name: 'bounded', bounds: true, moves: [[-8, 10], [-120, 24], [175, 39], [200, 55]] },
      { name: 'bound', bound: true, count: 8, moves: [[10, 10], [75, 24], [100, 40]] },
      { name: 'bound-large', bound: true, count: 64, moves: down },
      { name: 'touch-cancel', touch: true, cancelled: 'cancel', moves: down },
      { name: 'touch-scroller', touch: true, scroller: true, marker: true, moves: down },
      { name: 'touch-scroller-large', touch: true, scroller: true, count: 64, moves: down },
      { name: 'keyed', keyed: true, moves: down },
      { name: 'keyed-large', keyed: true, count: 64, moves: down },
      { name: 'one-route', routes: 1, moves: down },
      { name: 'one-route-large', routes: 1, count: 64, moves: down },
      { name: 'two-routes', routes: 2, moves: down, entry: 'other/index.html' },
      { name: 'two-routes-large', routes: 2, count: 64, moves: down, entry: 'other/index.html' },
      { name: 'pen', pen: true, moves: down },
      { name: 'removed', removed: true, moves: down },
      { name: 'content-box', invalidated: true, moves: down },
      { name: 'refused', refused: true, moves: down },
      { name: 'second-pointer', touch: true, cancelled: 'second', moves: down },
      { name: 'escape', cancelled: 'escape', moves: down },
      { name: 'lost', cancelled: 'lost', moves: down },
    ];
    const failures = [];
    for (const dev of [false, true]) for (const fixture of cases) {
      const name = `${dev ? 'dev' : 'release'}-${fixture.name}`;
      try { products.set(name, await publish(dir, name, contract(fixture), dev, fixture.entry)); }
      catch (error) { failures.push(error.message); }
    }
    expect(failures.join('\n'), 'generated publication refusals').toBe('');
    expect(products.size, 'accepted publication floor').toBe(cases.length * 2);
    server = Bun.serve({ hostname: '127.0.0.1', port: 0, fetch(request) {
      return new Response(products.get(new URL(request.url).searchParams.get('fixture')), { headers: { 'content-type': 'text/html' } });
    }});
    browser = await cdpBrowser({ needs: ['perf'] });
    function address(name, fixture = {}) {
      const url = new URL(fixture.entry ? '/other' : '/', server.url);
      url.searchParams.set('fixture', name);
      return url.href;
    }
    async function compare(name, fixture, dev, count) {
      const page = await browserPage(browser, address(name, fixture));
      try {
        const result = await drag(page, fixture, count);
        if (result) {
          const coldName = `${name}-cold`;
          products.set(coldName, await publish(dir, coldName,
            contract({ ...fixture, cold: [result.settled, 1, result.reached, result.velocity] }), dev, fixture.entry));
          const cold = await browserPage(browser, address(coldName, fixture));
          try {
            const selector = byId(fixture.target ?? 'sheet');
            const expected = await cold.evaluate(`${selector}.getBoundingClientRect().height`);
            expect(await result.height(), 'settled height agrees with cold publication').toBe(expected);
            expect(await page.evaluate(`${selector}.style.height`), 'ordinary style owns height after release')
              .toBe(await cold.evaluate(`${selector}.style.height`));
            expect(await page.evaluate(`${selector}.style.getPropertyPriority('height')`)).toBe('');
            const preName = `${coldName}-before-activation`;
            products.set(preName, await new HTMLRewriter().on('script', {element: script => script.remove()})
              .transform(new Response(products.get(coldName))).text());
            const pre = await browserPage(browser, address(preName, fixture));
            try {
              expect(await pre.evaluate(`${selector}.getBoundingClientRect().height`), 'height before and after activation agrees').toBe(expected);
            } finally { await pre.close(); }
          } finally { await cold.close(); }
        }
      } finally { await page.close(); }
    }
    const costCases = ['plain', 'bound', 'bound-large', 'touch-scroller', 'touch-scroller-large',
      'keyed', 'keyed-large', 'one-route', 'one-route-large', 'two-routes', 'two-routes-large'];
    let accepted = 0;
    for (const dev of [false, true]) for (const fixture of cases) {
      const name = `${dev ? 'dev' : 'release'}-${fixture.name}`;
      try { await compare(name, fixture, dev, dev && costCases.includes(fixture.name)); }
      catch (error) { throw Error(`${name}: ${error.message}`, {cause: error}); }
      accepted++;
    }
    expect(accepted, 'completed trusted input floor').toBe(cases.length * 2);
    for (const dev of [false, true]) for (const [name, source, anchor, replacement, failure] of seeds) {
      // The work counters ship only in development. Release exercises the move seed through state.
      const mode = dev ? 'dev' : 'release';
      const product = products.get(`${mode}-${source}`);
      const fixture = cases.find(candidate => candidate.name === source);
      const seeded = `${mode}-seed-${name}`;
      products.set(seeded, seedOnce(product, anchor, replacement));
      const reason = !dev && name === 'move turn' ? 'a move leaves action state unchanged' :
        !dev && name === 'extra target style write' ? 'a drag move leaves the other target styles unchanged' : failure;
      await expect(compare(seeded, fixture, dev, dev && ['move turn', 'extra target style write'].includes(name)), seeded).rejects.toThrow(reason);
      console.info(`height drag seed refused ${seeded}: ${reason}`);
    }
    for (const bad of ['absent', 'anchor anchor']) expect(() => seedOnce(bad, 'anchor', 'changed')).toThrow('needs one');
    for (const mode of ['release', 'dev']) for (const name of ['plain', 'bound']) {
      const page = await browserPage(browser, address(`${mode}-${name}`));
      try {
        const {inputMs, writeMs} = await measureMove(page, name === 'plain');
        console.info(`height drag ${mode}/${name} input-to-presented-frame: ${inputMs} ms (${writeMs} ms from height write)`);
      }
      finally { await page.close(); }
    }
  } finally {
    await browser?.close();
    server?.stop(true);
    rmSync(dir, { recursive: true, force: true });
  }
}, 90000);

for (const dev of [false, true]) {
  const mode = dev ? 'development' : 'release';
  const moves = [[10, 10], [60, 27], [100, 46]];
  const cases = [
    ['press', {press: true}, async (page, send) => {
      await send('down', 0, 0);
      await send('up', 0, 1);
      expect(await page.evaluate(`${byId('presses')}.textContent`), 'an ordinary handle tap reaches press').toBe('1');
      await send('down', 0, 2);
      await send('move', 10, 10);
      await send('move', 20, 25);
      await send('up', 20, 40);
      expect(await page.evaluate(`${byId('receipt')}.textContent.split('|')[0]`)).toBe('1');
      expect(await page.evaluate(`${byId('presses')}.textContent`), 'a completed drag does not also press').toBe('1');
      await send('down', 0, 50);
      await send('up', 0, 51);
      expect(await page.evaluate(`${byId('presses')}.textContent`), 'the next tap reaches press').toBe('2');
    }],
    ['Escape', {}, async (page, send) => {
      await send('down', 0, 0);
      await send('move', 10, 10);
      await page.call('Input.dispatchKeyEvent', {type:'keyDown', key:'Escape', code:'Escape', windowsVirtualKeyCode:27});
      await send('up', 10, 30);
      expect(await page.evaluate(`${byId('receipt')}.textContent.split('|')[0]`), 'Escape leaves the pointer contact running').toBe('1');
    }],
    ['second pointer', {touch: true}, async (page, send) => {
      await send('down', 0, 0);
      await send('move', 10, 10);
      await page.evaluate(afterFrame);
      await send('second', 10, 20);
      await send('up', 10, 30);
      expect(await page.evaluate(`${byId('receipt')}.textContent.split('|')[0]`), 'a second pointer leaves the primary contact running').toBe('1');
    }],
    ['release sample', {}, async (page, send) => {
      await send('down', 0, 0);
      for (const move of moves) await send('move', ...move);
      await page.evaluate(`document.styleSheets[0].insertRule('[data-testid=sheet]{max-height:190px!important}')`);
      expect(await page.evaluate(`${byId('sheet')}.getBoundingClientRect().height`)).toBe(190);
      await send('up', 100, 56);
      const [releases, height, speed] = (await page.evaluate(`${byId('receipt')}.textContent`)).split('|').map(Number);
      expect(releases).toBe(1);
      expect(height, 'release resamples the displayed height after the constraint changed').toBe(190);
      expect(Math.abs(speed - releaseVelocity([[10,320],[27,270],[46,230],[56,190]], 56)),
        'velocity includes the changed release height').toBeLessThan(8);
    }],
    ...['sheet', 'handle'].map(target => [`ineligible ${target}`, {}, async (page, send) => {
      await send('down', 0, 0);
      await send('move', 10, 10);
      await page.evaluate(`document.styleSheets[0].insertRule('[data-testid=${target}]{visibility:hidden!important}')`);
      await send('up', 10, 30);
      expect(await page.evaluate(`${byId('receipt')}.textContent`), 'a stylesheet-hidden contact cancels at release').toBe('0|0|0|false');
    }]),
  ];
  for (const [name, options, check] of cases) {
    test(`height drag input / ${mode} / ${name}`, async () => {
      const dir = mkdtempSync(resolve(tmpdir(), 'exact-height-input-'));
      let browser, server;
      try {
        const product = await publish(dir, 'app', contract(options), dev);
        server = Bun.serve({hostname:'127.0.0.1',port:0, fetch:() => new Response(product, {headers:{'content-type':'text/html'}})});
        browser = await cdpBrowser({needs:['perf']});
        const page = await browserPage(browser, server.url.href);
        const [x, y] = await page.evaluate(`(()=>{const b=${byId('handle')}.getBoundingClientRect();return [b.x+20,b.y+15]})()`);
        await check(page, input(page, options.touch, x, y));
        expect(page.errors).toEqual([]);
      } finally {
        await browser?.close();
        server?.stop(true);
        rmSync(dir, {recursive:true, force:true});
      }
    }, 15000);
  }
}

test('timed style transitions publish and settle on the browser clock', async () => {
  const dir = mkdtempSync(resolve(tmpdir(), 'exact-timed-transition-'));
  const products = new Map();
  const server = Bun.serve({hostname:'127.0.0.1',port:0, fetch(request) {
    return new Response(products.get(new URL(request.url).pathname), {headers:{'content-type':'text/html'}});
  }});
  let browser;
  const failures = [];
  let accepted = 0;
  try {
    browser = await cdpBrowser({needs:['perf']});
    for (const dev of [false, true]) for (const property of ['height','opacity'])
      for (const duration of [120, 240]) for (const easing of ['linear','ease','cubic-bezier(0.2, 0.3, 0.7, 0.8)'])
        for (const delay of [0, 40]) for (const drag of [false,true]) {
      if (drag && property !== 'height') continue;
      const name = `timed-${dev}-${property}-${duration}-${easing.split('(')[0]}-${delay}-${drag}`;
      const declaration = `${property} 16ms linear, ${property} ${duration}ms ${easing} ${delay}ms`;
      let page;
      try {
        const product = await publish(dir,name,transitionSource(declaration,{drag}),dev);
        products.set('/'+name,product);
        page = await browserPage(browser,new URL(name,server.url).href);
        await controlledAnimation(page);
        const [from,to] = property === 'height' ? [drag ? 270 : 320,200] : [1,0.25];
        if (drag) {
          await transitionDrag(page, from);
        } else {
          await page.evaluate(`${byId('change')}.click()`);
        }
        await timedReadings(page,property,easing,duration,delay,from,to);
        const coldName=name+'-cold';
        products.set('/'+coldName,await publish(dir,coldName,transitionSource(declaration,{drag,done:true}),dev));
        const cold=await browserPage(browser,new URL(coldName,server.url).href);
        try {
          expect(await page.evaluate(`getComputedStyle(${byId('sheet')})[${JSON.stringify(property)}]`), 'settled value agrees with cold publication')
            .toBe(await cold.evaluate(`getComputedStyle(${byId('sheet')})[${JSON.stringify(property)}]`));
        } finally {await cold.close();}
        accepted++;
      } catch (error) {
        failures.push(error.message);
      } finally {await page?.close();}
    }
    expect(failures.join('\n'), 'generated timed transition matrix').toBe('');
    expect(accepted, 'completed timed transition floor').toBe(72);
  } finally {
    await browser?.close();
    server.stop(true);
    rmSync(dir,{recursive:true,force:true});
  }
}, 120000);

test('timed transition checks refuse missing, wrong and unsuspended CSS', async () => {
  const dir = mkdtempSync(resolve(tmpdir(), 'exact-timed-seeds-'));
  const products = new Map();
  const server = Bun.serve({hostname:'127.0.0.1',port:0, fetch(request) {
    return new Response(products.get(new URL(request.url).pathname), {headers:{'content-type':'text/html'}});
  }});
  let browser;
  try {
    browser = await cdpBrowser({needs:['perf']});
    async function exercise(name, html, check) {
      const url = new URL(name,server.url);
      products.set(url.pathname,html);
      const page = await browserPage(browser,url.href);
      try {
        await controlledAnimation(page);
        return await check(page);
      } finally {await page.close();}
    }
    for (const dev of [false,true]) {
      const plain = await publish(dir,`plain-${dev}`,transitionSource('height 120ms ease'),dev);
      const drag = await publish(dir,`drag-${dev}`,transitionSource('height 120ms ease',{drag:true}),dev);
      if (dev) {
        const control = await publish(dir,'schema-control',transitionSource(''),dev);
        const mapped = /const hostStyleSchema=\{[^;]*"transition":\[[^\]]*,true\]/;
        expect(control,'an unused transition has no CSS mapping').not.toMatch(mapped);
        expect(plain,'the inspector can read the emitted transition').toMatch(mapped);
      }
      const button = async page => {
        await page.evaluate(`${byId('change')}.click()`);
        await timedReadings(page,'height','ease',120,0,320,200);
      };
      const reduced = async page => {
        await page.call('Emulation.setEmulatedMedia',{features:[{name:'prefers-reduced-motion',value:'reduce'}]});
        expect(await page.evaluate("matchMedia('(prefers-reduced-motion: reduce)').matches")).toBe(true);
        await button(page);
      };
      await exercise(`reduced-${dev}`,plain,reduced);
      const opacity = await publish(dir,`opacity-drag-${dev}`,transitionSource('opacity 120ms ease',{drag:true}),dev);
      await exercise(`opacity-drag-${dev}`,opacity,async page => {
        await transitionDrag(page,270);
        await timedReadings(page,'opacity','ease',120,0,1,0.25);
      });
      for (const [name, product, anchor, replacement, check, reason] of [
        ['absent',plain,'transition:height 0.12s ease 0s;', '',button,'the declared CSS property animates exactly once'],
        ['wrong',plain,'transition:height 0.12s ease 0s;', 'transition:width 0.12s ease 0s;',button,'the declared CSS property animates exactly once'],
        ['during drag',drag,'{transition:height 0s!important}', '{}',page=>transitionDrag(page,270),'drag writes present without height interpolation'],
        ['ignores authored timing under reduced preference',plain,'transition:height 0.12s ease 0s;', 'transition:height 0s ease 0s;',reduced,'the declared CSS property animates exactly once'],
      ]) {
        // Release pages share one CSS rule between initial paint and updates.
        if (!dev || name === 'during drag') {
          await expect(exercise(`${name}-${dev}`,seedOnce(product,anchor,replacement),check)).rejects.toThrow(reason);
        } else {
          let edits = 0;
          const html = await new HTMLRewriter().on('[data-testid=sheet]', {
            element(node) {
              const value=node.getAttribute('style');
              node.setAttribute('style',seedOnce(value,anchor,replacement));
              edits++;
            },
          }).transform(new Response(product)).text();
          expect(edits,'seed edits exactly one emitted styled element').toBe(1);
          // Change the live template too, since activation patches the cold node.
          const live=seedOnce(html,anchor,replacement);
          await expect(exercise(`${name}-${dev}`,live,check)).rejects.toThrow(reason);
        }
        console.info(`timed seed refused ${dev ? 'development' : 'release'} / ${name}: ${reason}`);
      }
      for (const [property, pose, end] of [
        ['translate', 'left=0 translate=(done ? "50% 0px" : "10px 0px")', 260 / 2],
        ['rotate', 'rotate=(done ? "90deg" : "10deg")', 90],
        ['filter', 'filter=(done ? "blur(40px) contrast(2)" : "blur(10px) contrast(1)")', 40],
      ]) {
        const name = `${property}-${dev}`;
        const html = await publish(dir, name, transitionSource(`${property} 200ms ease`, {pose}), dev);
        await exercise(name, html, async page => {
          await page.evaluate(`${byId('change')}.click()`);
          await timedReadings(page, property, 'ease', 200, 0, 10, end);
        });
      }
      for (const [property, reason] of [['d', 'property "d"'], ['width', '`width` is a CSS layout property']]) {
        const source = transitionSource(`${property} 120ms ease`);
        await expect(publish(dir, `refused-${dev}-${property}`, source, dev)).rejects.toThrow(reason);
      }
    }
    for (const count of [8,64]) {
      const counts = [];
      for (const declaration of ['','height 120ms ease']) {
        const name = `work-${count}-${!!declaration}`;
        const html = await publish(dir,name,transitionSource(declaration,{drag:true,count}),true);
        counts.push(await exercise(name,html,async page => {
          const measured=await transitionDrag(page,270,{measure:true});
          expect(await page.evaluate(`${byId('sheet')}.getAnimations().length`)).toBe(declaration ? 1 : 0);
          return measured;
        }));
      }
      expect(counts[1],'timing adds no turn, binding evaluation or target style write').toEqual(counts[0]);
    }
  } finally {
    await browser?.close();
    server.stop(true);
    rmSync(dir,{recursive:true,force:true});
  }
}, 30000);

test('spring from rest publishes a CSS linear curve over a 400 pixel change', async () => {
  const dir=mkdtempSync(resolve(tmpdir(),'exact-rest-spring-'));
  const products=new Map();
  const server=Bun.serve({hostname:'127.0.0.1',port:0,fetch(request) {
    return new Response(products.get(new URL(request.url).pathname),{headers:{'content-type':'text/html'}});
  }});
  let browser;
  try {
    browser=await cdpBrowser({needs:['perf']});
    for (const dev of [false,true]) for (const config of [[300,30,1],[100,20,1],[100,40,1]]) {
      const name=`rest-${dev}-${config[1]}`;
      const html=await publish(dir,name,transitionSource(springDeclaration(config),{travel:400}),dev);
      expect(html,'a CSS spring ships no velocity solver').not.toContain('function heightSpring(');

      products.set('/'+name,html);
      const page=await browserPage(browser,new URL(name,server.url).href);
      try {
        await controlledAnimation(page);
        await page.evaluate(`${byId('change')}.click()`);
        expect(await page.evaluate(`${byId('sheet')}.getAnimations()[0]?.transitionProperty`),'a resting spring is a CSS transition').toBe('height');
        await springFrames(page,config,600,200,0,true);
      } finally {await page.close();}
      if (config[1] === 30) {
        const seeded = await browserPage(browser,new URL(name,server.url).href);
        try {
          await controlledAnimation(seeded);
          await seeded.evaluate(`document.styleSheets[0].insertRule('[data-testid=sheet]{transition-timing-function:linear!important}');
            ${byId('change')}.click()`);
          await expect(springFrames(seeded,config,600,200,0,true))
            .rejects.toThrow('spring height follows the closed form');
          console.info(`spring CSS seed refused ${dev ? 'development' : 'release'}: spring height follows the closed form`);
        } finally {await seeded.close();}
      }
    }
  } finally {
    await browser?.close();
    server.stop(true);
    rmSync(dir,{recursive:true,force:true});
  }
}, 20000);

test('drag release settles with measured velocity and the next contact takes the shown height', async () => {
  const dir=mkdtempSync(resolve(tmpdir(),'exact-release-spring-'));
  const products=new Map();
  const server=Bun.serve({hostname:'127.0.0.1',port:0,fetch(request) {
    return new Response(products.get(new URL(request.url).pathname),{headers:{'content-type':'text/html'}});
  }});
  let browser;
  async function exercise(name,{direction, unchanged, refused, interrupt, seed, count = 8},dev) {
    const hostOptions={drag:true,unchanged,refused,count};
    const config=[300,30,1];
    const product=await publish(dir,name,transitionSource(springDeclaration(config),hostOptions),dev);
    products.set('/'+name,seed ? seedOnce(product,"base = shown;","base = Number.parseFloat(target.style.height);") : product);
    const page=await browserPage(browser,new URL(name,server.url).href);
    try {
      await controlledAnimation(page);
      const [x,y]=await page.evaluate(`(()=>{const b=${byId('handle')}.getBoundingClientRect();return [b.x+20,b.y+15]})()`);
      const send=input(page,false,x,y);
      await send('down',0,0);
      await send('move',10,10);
      await send('move',direction<0?60:-40,30);
      await page.evaluate(`document.addEventListener('pointerup', () => {
        document.body.releaseTaskAnimations = ${byId('sheet')}.getAnimations().length;
      }, {once:true})`);
      await send('up',direction<0?60:-40,direction===0?150:40);
      expect(await page.evaluate('document.body.releaseTaskAnimations'), 'settle starts in the pointer-up task').toBe(1);
      const [releases,committedSpeed]=(await page.evaluate(`${byId('release-receipt')}.textContent`)).split('|').map(Number);
      expect(releases,'the release commits its action records together').toBe(refused ? 0 : 1);
      const from=direction<0?270:370, to=unchanged||refused?320:200;
      const velocity=refused ? releaseVelocity([[10,320],[30,from],[40,from]],40) : committedSpeed;
      expect(Math.sign(velocity),'the release carries the intended velocity sign').toBe(direction);
      if (interrupt) {
        const [shown,x,y]=await page.evaluate(`(() => {
          const target=${byId('sheet')},handle=${byId('handle')};
          target.getAnimations()[0].currentTime=70;
          const b=handle.getBoundingClientRect();return [target.getBoundingClientRect().height,b.x+20,b.y+15];
        })()`);
        const another=input(page,false,x,y);
        await another('down',0,0);
        await another('move',10,10);
        const held=await page.evaluate(`${byId('sheet')}.getBoundingClientRect().height`);
        expect(Math.abs(held-shown),'the next contact starts without a jump').toBeLessThanOrEqual(0.05);
        await another('up',10,20);
      } else {
        await springFrames(page,config,from,to,velocity);
      }
    } finally {await page.close();}
  }
  try {
    browser=await cdpBrowser({needs:['perf']});
    for (const dev of [false,true]) {
      const unrelated = transitionSource('',{drag:true}) +
        '      column height=90 transition="height -exact-spring(300, 30, 1)"\n';
      const skipped = await publish(dir,`unrelated-${dev}`,unrelated,dev);
      expect(skipped,'an unrelated spring does not include the drag velocity solver')
        .not.toContain('function heightSpring(');
      for (const direction of [-1,0,1]) {
        await exercise(`release-${dev}-${direction}`,{direction},dev);
      }
      await exercise(`unchanged-${dev}`,{direction:-1,unchanged:true},dev);
      await exercise(`refused-${dev}`,{direction:-1,refused:true},dev);
      await exercise(`large-${dev}`,{direction:-1,count:64},dev);
      await exercise(`interrupt-${dev}`,{direction:-1,interrupt:true},dev);
      await expect(exercise(`jump-${dev}`,{direction:-1,interrupt:true,seed:true},dev))
        .rejects.toThrow('the next contact starts without a jump');
      console.info(`spring release seed refused ${dev ? 'development' : 'release'}: the next contact starts without a jump`);
    }
  } finally {
    await browser?.close();
    server.stop(true);
    rmSync(dir,{recursive:true,force:true});
  }
}, 30000);


const springScenarios = [
  {name:'late mount', seed:['[data-exact-hold-height]{transition:height 0s!important}',
    '[data-missing-hold]{transition:height 0s!important}', 'moves hold the displayed height']},
  {name:'drawless'},
  {name:'clamped', seed: ['settle(shown, velocity);', 'settle(held, velocity);', 'spring duration']},
  {name:'cancel', seed: ['settle(heightShown(target), 0);', 'settle(320, 0);', 'one spring animation']},
  {name:'lost capture', seed: ['settle(heightShown(target), 0);', 'settle(320, 0);', 'one spring animation']},
  {name:'later height', seed: ['if (target.style.height === bound && next === config) return;', 'return;', 'spring duration']},
  {name:'overdamped', seed: ['/ (r1 - r2);', '/ (r2 - r1);', 'spring duration']},
  {name:'frame writes'},
];

for (const dev of [false, true]) {
  const mode = dev ? 'development' : 'release';
  for (const {name: scenario, seed} of springScenarios) {
    test(`height drag / ${mode} / ${scenario}`, async () => {
      const dir = mkdtempSync(resolve(tmpdir(), 'exact-sheet-'));
      const config = scenario === 'overdamped' ? [100,40,1] : [300,30,1];
      const routed = scenario === 'late mount', clamped = scenario === 'clamped';
      const drawless = scenario === 'drawless';
      const cancelling = ['cancel', 'lost capture'].includes(scenario);
      let browser, server, product, detail;
      async function exercise(direction) {
        const page = await browserPage(browser, server.url.href, routed ? `!!${byId('open-sheet')}` : undefined);
        try {
          if (routed) {
            expect(await page.evaluate(`!!${byId('sheet')}`)).toBe(false);
            await page.evaluate(`${byId('open-sheet')}.click()`);
            await fixtureReady(page, 'the sheet on its route', `location.pathname === '/detail' && !!${byId('sheet')}`);
            await page.evaluate(afterFrame);
            const cold = await browserPage(browser, new URL('/detail', server.url).href);
            try {
              const height = `${byId('sheet')}.getBoundingClientRect().height`;
              expect(await page.evaluate(height), 'the mounted sheet agrees with the cold sheet')
                .toBe(await cold.evaluate(height));
            } finally { await cold.close(); }
          }
          if (drawless) expect(await page.evaluate('document.querySelector("canvas")')).toBeNull();
          if (scenario !== 'frame writes') await controlledAnimation(page);
          const [x,y] = await page.evaluate(`(() => {
            const box = ${byId('handle')}.getBoundingClientRect();
            return [box.x + 20, box.y + 15];
          })()`);
          const send = input(page, scenario === 'cancel', x, y);
          const offset = clamped ? -270 : direction < 0 ? 60 : -40;
          await send('down', 0, 0);
          await send('move', 10, 10);
          await send('move', offset, 30);
          const from = await page.evaluate(`${byId('sheet')}.getBoundingClientRect().height`);
          if (clamped) expect(await page.evaluate(`${byId('sheet')}.style.height`)).toBe('600px');
          expect(from, 'moves hold the displayed height')
            .toBe(clamped ? 390 : routed ? 340 : direction < 0 ? 270 : 370);
          if (scenario === 'cancel') await send('cancel', offset, 40);
          else if (scenario === 'lost capture') {
            await page.evaluate(`${byId('handle')}.releasePointerCapture(1)`);
            await send('up', offset, 40);
          } else await send('up', offset, direction === 0 ? 150 : 40);
          const [releases, speed] = (await page.evaluate(`${byId('release-receipt')}.textContent`)).split('|').map(Number);
          expect(releases, 'the accepted release runs exactly once and cancellation never delivers').toBe(cancelling ? 0 : 1);
          if (!cancelling) expect(Math.sign(speed), 'release carries measured velocity').toBe(clamped ? 1 : direction);
          if (scenario === 'frame writes') {
            await springWritesAcrossFrames(page);
            await expect(springWritesAcrossFrames(page,true))
              .rejects.toThrow('zero inline style writes across frames');
          } else if (scenario === 'later height') {
            await page.evaluate(`${byId('sheet')}.getAnimations()[0].currentTime = 50`);
            const shown = await page.evaluate(`${byId('sheet')}.getBoundingClientRect().height`);
            await page.evaluate(`${byId('change')}.click()`);
            await page.evaluate(afterFrame);
            await springFrames(page,config,shown,240,0);
          } else {
            await springFrames(page,config,from,cancelling || drawless ? 320 : 200,speed,false,clamped ? 390 : Infinity);
          }
          expect(page.errors).toEqual([]);
        } finally { await page.close(); }
      }
      try {
        server = Bun.serve({hostname:'127.0.0.1',port:0, fetch:request => new Response(
          new URL(request.url).pathname === '/detail' ? detail : product,
          {headers:{'content-type':'text/html'}})});
        browser = await cdpBrowser({needs:['perf']});
        for (const count of scenario === 'frame writes' ? [8, 64] : [8]) {
          let source = transitionSource(springDeclaration(config), {
            drag:true, bounds:clamped || routed, routed, count, travel:routed ? 200 : 120,
            later:scenario === 'later height', onlyDrag:drawless, unchanged:drawless,
          });
          if (drawless) {
            source = source.replace('      text `', '      if false\n        canvas surface=paint() width=20 height=20\n      text `');
          }
          product = await publish(dir, `app-${count}`, source, dev, 'index.html', drawless);
          const out = resolve(dir, `app-${count}`, 'out');
          if (routed) detail = publishedPage(out, 'detail/index.html');
          if (drawless) expect(existsSync(resolve(out, 'drawers')), 'the publication carries a declared drawer').toBe(true);
          for (const direction of scenario === 'overdamped' ? [-1, 0, 1] : [-1]) await exercise(direction);
        }
        if (seed || drawless) {
          const [anchor, replacement, reason] = seed ?? [null, null, 'moves hold the displayed height'];
          if (drawless) {
            product = await new HTMLRewriter().on('script', {element: script => script.remove()})
              .transform(new Response(product)).text();
          } else {
            product = seedOnce(product, anchor, replacement);
          }
          await expect(exercise(-1)).rejects.toThrow(reason);
          console.info(`height drag seed refused ${mode}/${scenario}: ${reason}`);
        }
        if (routed) {
          const source = transitionSource(springDeclaration(config), {drag:true, bounds:true, routed, travel:200});
          const unseeded = await publish(dir, 'without-solver', source, dev);
          product = seedOnce(unseeded, 'function heightSpring(', 'function unusedHeightSpring(');
          await expect(exercise(-1)).rejects.toThrow('spring duration');
          console.info(`height drag seed refused ${mode}/late mount: spring duration`);
        }
      } finally {
        await browser?.close();
        server?.stop(true);
        rmSync(dir, {recursive:true, force:true});
      }
    }, 20000);
  }
}

test('height handles bind to their named ancestor in each mounted row', async () => {
  const dir = mkdtempSync(resolve(tmpdir(), 'exact-height-rows-'));
  let browser, server, page, html;
  const app = `component App
  state rows = [1, 2]
  state spring = true
  state outerPx = 180
  state innerPx = 100
  state innerTiming = "opacity 75ms linear"
  state received = ""
  action outerRelease(height: number, velocity: number)
    received = "outer"
  action innerRelease(height: number, velocity: number)
    received = "inner"
  action toggle
    spring = !spring
  action remove
    rows = [2]
  view
    column
      button "Remove" press=remove testId="remove"
      button "Toggle spring" press=toggle testId="toggle"
      text received testId="receipt"
      for item in rows key=item
        column id="outer" testId="outer" height=outerPx transition=(spring ? "height -exact-spring(180, 20, 1)" : received == "outer" ? "none" : "opacity 120ms ease")
          column id="inner" testId="inner" height=innerPx box-sizing="border-box" transition=innerTiming
            column heightDragFor="outer" heightrelease=outerRelease testId="outer-handle" height=35
            column heightDragFor="inner" heightrelease=innerRelease testId="inner-handle" height=35
`;
  try {
    server = Bun.serve({hostname: '127.0.0.1', port: 0, fetch: () => new Response(html, {headers: {'content-type': 'text/html'}})});
    browser = await cdpBrowser();
    for (const dev of [false, true]) {
      html = await publish(dir, dev ? 'dev' : 'release', app, dev);
      page = await browserPage(browser, server.url.href, `document.querySelectorAll('[data-testid="outer-handle"]').length === 2`);
      const nodes = id => `Array.from(document.querySelectorAll('[data-testid="${id}"]'))`;
      const heights = id => page.evaluate(`${nodes(id)}.map(n => n.getBoundingClientRect().height)`);
      const drag = async (id, index) => {
        const [x, y] = await page.evaluate(`((b) => [b.x+10,b.y+10])(${nodes(id)}[${index}].getBoundingClientRect())`);
        const send = input(page, false, x, y);
        await send('down', 0, 0);
        await send('move', -8, 20);
        await send('move', -28, 40);
        return send;
      };
      const outer = await drag('outer-handle', 1);
      expect(await heights('outer')).toEqual([180, 200]);
      expect(await heights('inner')).toEqual([100, 100]);
      await outer('up', -28, 60);
      expect(await page.evaluate(`${byId('receipt')}.textContent`)).toBe('outer');
      expect(await page.evaluate(`${nodes('outer')}[1].getAnimations().length`)).toBe(1);
      const inner = await drag('inner-handle', 1);
      expect(await page.evaluate(`getComputedStyle(${nodes('inner')}[1]).transitionProperty`)).toBe('opacity, height');
      expect(await heights('inner')).toEqual([100, 120]);
      await inner('up', -28, 60);
      expect(await page.evaluate(`${byId('receipt')}.textContent`)).toBe('inner');
      expect(await heights('inner')).toEqual([100, 100]);
      await page.evaluate(`${byId('toggle')}.click()`);
      const plain = await drag('outer-handle', 0);
      expect(await page.evaluate(`getComputedStyle(${nodes('outer')}[0]).transitionProperty`)).toBe('opacity, height');
      await plain('up', -28, 60);
      expect(await heights('outer')).toEqual([180, 180]);
      expect(await page.evaluate(`getComputedStyle(${nodes('outer')}[0]).transitionDuration`)).toBe('0s');
      expect(await page.evaluate(`${nodes('outer')}[0].getAnimations().length`)).toBe(0);
      const retired = await drag('outer-handle', 0);
      await page.evaluate(`${byId('remove')}.click()`);
      await page.evaluate(`${afterFrame}`);
      await retired('up', -28, 60);
      expect(await page.evaluate(`${byId('receipt')}.textContent`)).toBe('outer');
      expect(await heights('inner')).toEqual([100]);
      const survivor = await drag('inner-handle', 0);
      expect(await heights('inner')).toEqual([120]);
      await survivor('up', -28, 60);
      expect(page.errors).toEqual([]);
      await page.close();
      page = undefined;
    }
  } finally {
    await page?.close();
    await browser?.close();
    server?.stop();
    rmSync(dir, {recursive: true, force: true});
  }
}, 30000);

for (const optIn of [false, true]) test(`layout pan sends movement to the touched row, cancellation handler=${optIn}`, async () => {
  const dir = mkdtempSync(resolve(tmpdir(), 'exact-layout-pan-'));
  let browser, server;
  try {
    const html = await publish(dir, 'layout-pan', `component App:
  state x = 0
  state y = 0
  state releases = 0
  state vx = 0
  state vy = 0
  state outer = 0
  action move(dx: number, dy: number):
    x = x + dx
    y = y + dy
  action finish(dx: number, dy: number):
    releases = releases + 1
    vx = dx
    vy = dy
  action restore:
    y = 10
  action parent(dx: number, dy: number):
    outer = outer + 1
  view:
    column pan=parent width=140:
      column pan=move panrelease=finish ${optIn ? 'pancancel=restore ' : ''}testId="handle" width=80 height=60 touch-action="none":
        box width=80 height=60
      text \`\${x}|\${y}|\${releases}|\${vx}|\${vy}|\${outer}\` testId="receipt"
`, false);
    server = Bun.serve({hostname:'127.0.0.1', port:0, fetch(request) {
      const asset = resolve(dir, 'layout-pan/out', new URL(request.url).pathname.slice(1) || 'index.html');
      return new Response(Bun.file(asset));
    }});
    browser = await cdpBrowser();
    const page = await browserPage(browser, server.url.href);
    const receipt = () => page.evaluate(`${byId('receipt')}.textContent.split('|').map(Number)`);
    const mouse = input(page, false, 16, 16);
    await mouse('down', 0, 0);
    await mouse('move', 12, 10, 7);
    expect(await receipt()).toEqual([7, 12, 0, 0, 0, 0]);
    await mouse('move', 22, 20, 16);
    await mouse('up', 77, 30, 19);
    const [x,y,releases,vx,vy,outer] = await receipt();
    expect([x,y,releases,outer]).toEqual([19,77,1,0]);
    expect(vx).toBeGreaterThan(0);
    expect(vy).toBeGreaterThan(0);
    await page.call('Emulation.setTouchEmulationEnabled', {enabled:true});
    const touch = input(page, true, 16, 16);
    await touch('down', 0, 0);
    await touch('move', 32, 16);
    await touch('move', 44, 28);
    await fixtureReady(page, 'second touch movement before release',
      `${byId('receipt')}.textContent.startsWith('19|121|1|')`);
    await touch('cancel', 0, 40);
    await fixtureReady(page, 'canceled touch',
      `${byId('receipt')}.textContent.startsWith('${optIn ? '19|10|1|' : '19|121|2|'}')`);
    expect(await receipt()).toEqual(optIn ? [19,10,1,vx,vy,0] : [19,121,2,0,0,0]);
    await touch('down', 0, 50);
    await touch('up', 0, 55);
    expect(await receipt()).toEqual(optIn ? [19,10,1,vx,vy,0] : [19,121,2,0,0,0]);
    expect(page.errors).toEqual([]);
    expect(html).not.toContain('/exact-motion.');
    expect(scriptIn(resolve(dir, 'layout-pan/out'), 'motion.*.wasm')).toBeUndefined();
  } finally {
    await browser?.close();
    server?.stop(true);
    rmSync(dir, {recursive:true, force:true});
  }
});
