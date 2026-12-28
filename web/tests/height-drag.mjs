import { expect } from 'bun:test';
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { resolve } from 'node:path';
import { traceStart } from './bar-driver.mjs';
import {
  firstPaintAfter, firstPresentationAfter, frameCategories, paintCategory, rendererAt, rendererFrames,
} from './bar-frames.mjs';
import { webPublisher } from './support/browser.mjs';
import { inlineDevelopment } from './support/route-scripts.mjs';

const root = resolve(import.meta.dir, '../..');
const exact = webPublisher(process.env.EXACT_HEIGHT_DRAG_PUBLISHER || undefined);
const byId = id => `document.querySelector('[data-testid="${id}"]')`;
const overdamped = JSON.parse(readFileSync(resolve(import.meta.dir, 'fixtures/height-drag-overdamped.json')));
const afterFrame = 'new Promise(done => requestAnimationFrame(() => requestAnimationFrame(done)))';
const manifest = { name: 'Height drag', app: { id: 'dev.exact.web.height-drag', name: 'Height drag' } };

function contract({ bounds = false, count = 8, cold = null, scroller = false,
  keyed = false, removed = false, refused = false, marker = false, routes = 0,
  invalidated = false, bound = false, press = false } = {}) {
  const [settled, releases, reached, velocity] = cold ?? [false, 0, 0, 0];
  const layout = scroller
    ? 'scroll height=700 width=800 position="relative" testId="scroll"'
    : 'column height=700 width=800 position="relative"';
  const indent = removed || keyed ? '        ' : '      ';
  const sizing = invalidated ? '(shown ? "border-box" : "content-box")' : '"border-box"';
  const paths = routes > 1 ? '  tab other "/other" render=build\n' : '';
  const header = routes ? `routes nav\n  tab start "/" render=build\n${paths}\n` : '';
  const stop = bound ? 'fn snapStop(projected: number) -> number = projected < 270 ? 220 : 320\n\n' : '';
  return `${header}${stop}component App
  state sheetPx = ${bound && settled ? 220 : 320}
  state settled = ${settled}
  state releases = ${releases}
  state reached = ${reached}
  state speed = ${velocity}
  state shown = true
${press ? '  state presses = 0\n  action hit\n    presses = presses + 1\n' : ''}  action remove
    shown = false
${routes ? '  action follow(url: string)\n    nav = go(nav, url)\n' : ''}  action snap(height: number, velocity: number)
    settled = height + velocity * 0.15 < 270
    releases = releases + 1
    reached = ${refused ? 'height / (height - height)' : 'height'}
    speed = velocity
${bound ? '    sheetPx = snapStop(height + velocity * 0.15)\n' : ''}  view
    ${layout}${routes ? ' navigationKey=`\${top(nav).id}` navigate=follow' : ''}
${press ? '      text (presses.toString()) testId="presses"\n' : ''}${routes ? '      text top(nav).name testId="location"\n' : ''}      text \`\${releases}|\${reached}|\${speed}|\${settled}\` testId="receipt"
      for item in range(${count}) key=item
        text "retained" testId="sibling"
${removed || invalidated ? '      button press=remove testId="remove"\n        text "Change"\n' : ''}${removed ? '      if shown\n' : ''}${keyed ? '      for row in [1] key=row\n' : ''}${indent}column id="sheet" ${press ? 'role="button" aria-label="Sheet" press=hit ' : ''}testId="sheet" height=sheetPx width=260 position="absolute" bottom=0 left=0 box-sizing=${sizing} background-color="#ddeeff" transition="none"${bounds ? ' min-height=180 max-height=390' : ''}
${indent}  column heightDragFor="sheet" heightrelease=snap testId="handle" height=40 width=160 background-color="#8899aa"
${marker ? '      text "function attachHeightDrag(handle, deliver) {" testId="marker"\n' : ''}`;
}

const publishedPage = (out, entry) => inlineDevelopment(out, readFileSync(resolve(out, entry), 'utf8'));

async function publish(dir, name, text, dev, entry = 'index.html', drawer = false) {
  const app = resolve(dir, name), out = resolve(app, 'out');
  mkdirSync(app);
  const metadata = drawer ? {...manifest, web_drawers:{paint:{wasm:'paint.wasm', memory_pages:1}}} : manifest;
  writeFileSync(resolve(app, 'app.json'), JSON.stringify(metadata));
  if (drawer) {
    // An empty rectangle drawer with the version 3 signature for paint().
    writeFileSync(resolve(app, 'paint.wasm'), Buffer.from(
      'AGFzbQEAAAABDAJgAAF/YAN/f38BfwMDAgABBQQBAQEBBgcBfwBBgAgLBzEEBm1lbW9yeQIAC19faGVhcF9iYXNlAwALZHJhd19sYXlvdXQAAAhkcmF3X3J1bgABCg8CCABB5tLg5gYLBABBAAsAKxNleGFjdC5kcmF3ZXIubGF5b3V0eyJ2ZXJzaW9uIjozLCJhcmdzIjpbXX0=',
      'base64'));
  }
  writeFileSync(resolve(app, 'app.contract'), text);
  const child = Bun.spawn([exact, '--static-web', 'build', app, '--out', out, ...(dev ? ['--dev'] : []), '--json'],
    { cwd: root, stdout: 'pipe', stderr: 'pipe' });
  const [stdout, stderr, code] = await Promise.all([
    new Response(child.stdout).text(), new Response(child.stderr).text(), child.exited,
  ]);
  if (code) {
    const envelope = JSON.parse(stdout);
    throw Error(`${name} publication failed: ${envelope.findings.map(finding => finding.message).join(', ')}${stderr}`);
  }
  return publishedPage(out, entry);
}

async function browserPage(browser, url, ready = `(!!${byId('handle')}||!!${byId('other-handle')})`) {
  const {targetId, sessionId} = await browser.page();
  const call = (method, params) => browser.cdp.send(method, params, sessionId);
  async function evaluate(expression) {
    const result = await call('Runtime.evaluate', { expression, returnByValue: true, awaitPromise: true });
    if (result.exceptionDetails) throw Error(result.exceptionDetails.exception?.description ?? result.exceptionDetails.text);
    return result.result.value;
  }
  const errors = [];
  const listener = message => {
    if (message.sessionId === sessionId && message.method === 'Runtime.exceptionThrown') {
      errors.push(message.params.exceptionDetails.exception?.description);
    }
  };
  browser.cdp.listeners.push(listener);
  const page = { browser, call, evaluate, errors, async close() {
    browser.cdp.listeners.splice(browser.cdp.listeners.indexOf(listener), 1);
    await browser.cdp.send('Target.closeTarget', { targetId });
  }};
  try {
    await call('Page.enable');
    await call('Runtime.enable');
    await call('Emulation.setDeviceMetricsOverride', { width: 960, height: 840, deviceScaleFactor: 1, mobile: false });
    await call('Page.navigate', { url });
    for (let i = 0; i < 100; i++) {
      if (await evaluate(`document.readyState==='complete'&&(${ready})`)) return page;
      await Bun.sleep(10);
    }
    throw Error('Height-drag publication did not load');
  } catch (error) {
    await page.close();
    throw error;
  }
}

function input(page, touch, x, y, clock = 'controlled', pen = false) {
  const start = Date.now() / 1000;
  return (type, offset, ms, across = 0) => {
    const timestamp = clock === 'controlled' ? start + ms / 1000 : Date.now() / 1000;
    if (touch) {
      const touchPoints = ['down', 'move', 'second'].includes(type) ? [{ x, y: y + offset, id: 1 }] : [];
      if (type === 'second') touchPoints.push({ x: x + 60, y, id: 2 });
      const name = { down: 'touchStart', move: 'touchMove', up: 'touchEnd', cancel: 'touchCancel', second: 'touchStart' }[type];
      return page.call('Input.dispatchTouchEvent', { type: name, touchPoints, timestamp });
    }
    const name = { down: 'mousePressed', move: 'mouseMoved', up: 'mouseReleased' }[type];
    return page.call('Input.dispatchMouseEvent', {
      type: name, x: x + across, y: y + offset, button: 'left', pointerType: pen ? 'pen' : 'mouse',
      buttons: type === 'up' ? 0 : 1, clickCount: type === 'move' ? 0 : 1, timestamp,
    });
  };
}

async function listeners(page, expression) {
  const {result} = await page.call('Runtime.evaluate', {expression});
  try {
    const {listeners} = await page.call('DOMDebugger.getEventListeners', {objectId: result.objectId});
    return listeners.map(listener => listener.type).sort();
  } finally {
    await page.call('Runtime.releaseObject', {objectId: result.objectId});
  }
}

async function countMoves(page) {
  await page.evaluate(`globalThis.dragWork = (() => {
    const work = document.body.turnWork;
    if (!work) throw Error('development turn counters are missing');
    const target = ${byId('sheet')};
    const own = target.style;
    const original = CSSStyleDeclaration.prototype.setProperty;
    let height = 0, outside = 0, records = [];
    CSSStyleDeclaration.prototype.setProperty = function(name, ...args) {
      if (this === own && name === 'height') height++;
      else outside++;
      return original.call(this, name, ...args);
    };
    new MutationObserver(changes => records.push(...changes)).observe(document.body, {
      childList: true, characterData: true, attributes: true, subtree: true,
    });
    return () => {
      const result = {turns:work.turns, bindings:work.bindings, height, outside,
        targetStyle:records.filter(record => record.target === target && record.attributeName === 'style').length,
        unrelated:records.filter(record => record.target !== target ||
          !['style', 'data-exact-hold-height'].includes(record.attributeName)).length,
        holds: records.filter(record => record.target === target && record.attributeName === 'data-exact-hold-height').length};
      height = outside = 0;
      records = [];
      return result;
    };
  })()`);
  return () => page.evaluate('dragWork()');
}

// Independent weighted regression using the definition as pairwise differences.
// Units are CSS pixels per second. The last sixteen displayed samples can contribute.
function releaseVelocity(samples, now) {
  const recent = samples.slice(-16).filter(([time]) => now - time < 100);
  let covariance = 0, variance = 0;
  for (const [i, [time, height]] of recent.entries()) {
    for (const [earlier, previous] of recent.slice(0, i)) {
      const weights = (100 - now + earlier) * (100 - now + time);
      covariance += weights * (time - earlier) * (height - previous);
      variance += weights * (time - earlier) ** 2;
    }
  }
  return variance ? 1000 * covariance / variance : 0;
}

async function drag(page, { moves, touch, bounds, cancelled = '', refused = false,
  scroller = false, removed = false, pen = false, releaseOutside = false, invalidated = false },
  observeWork = false) {
  const { evaluate } = page;
  const handle = 'handle', target = 'sheet';
  const [x, y] = await evaluate(`(()=>{const b=${byId(handle)}.getBoundingClientRect();return [b.x+20,b.y+15]})()`);
  const height = () => evaluate(`${byId(target)}.getBoundingClientRect().height`);
  const receipt = () => evaluate(`${byId('receipt')}.textContent`);
  const before = await height(), send = input(page, touch, x, y, 'controlled', pen), samples = [];
  const opacity = () => evaluate(`getComputedStyle(${byId(target)}).opacity`);
  const ordinaryOpacity = await opacity();
  const work = observeWork ? await countMoves(page) : undefined;
  const atRest = await listeners(page, 'document');
  expect(await listeners(page, byId(handle)), 'only the handle has a drag listener at rest')
    .toContain('pointerdown');
  const start = await work?.();
  const refusedBefore = refused ? await evaluate('document.body.turnWork?.turns ?? null') : null;
  await evaluate(`{
    const handle = ${byId(handle)};
    const timestamps = window.heightDragTimestamps = [];
    for (const type of ['pointermove', 'pointerup']) {
      window.addEventListener(type, event => {
        if (event.isTrusted && event.isPrimary && event.target === handle) {
          timestamps.push([event.type, event.timeStamp]);
        }
      }, {capture: true, passive: true});
    }
  }`);
  await send('down', 0, 0);
  expect(await listeners(page, 'document'), 'height drag needs no document listeners').toEqual(atRest);
  const started = performance.now();
  const [origin] = moves[0];
  const readings = [];
  for (const [offset, time] of moves) {
    await send('move', offset, time);
    if (touch) await evaluate(afterFrame);
    // Recognition takes over at the first vertical move past four pixels.
    const wanted = Math.max(bounds ? 180 : 0, Math.min(bounds ? 390 : Infinity, before - offset + origin));
    expect(Math.abs(await height() - wanted), `height after move to ${offset}px`).toBeLessThanOrEqual(0.05);
    if (work) {
      const measured = await work();
      readings.push(measured);
      expect(measured, 'one target height write and zero turns, bindings or other writes per move')
        .toEqual({ turns: start.turns, bindings: start.bindings, height: 1, outside: 0, targetStyle: 1, unrelated: 0, holds: readings.length === 1 ? 1 : 0 });
    }
    expect(await opacity(), 'a drag move leaves the other target styles unchanged').toBe(ordinaryOpacity);
    expect(await receipt(), 'a move leaves action state unchanged').toBe('0|0|0|false');
    if (scroller) expect(await evaluate(`${byId('scroll')}.scrollTop`), 'the scroller keeps its offset').toBe(0);
    samples.push(wanted);
  }
  const [last, time] = moves.at(-1), end = time + 10;
  if (removed) {
    await evaluate(`globalThis.detachedSheet=${byId(target)};${byId('remove')}.click()`);
    expect(await evaluate(byId(handle))).toBeNull();
    expect(await evaluate('detachedSheet.style.height'), 'retirement releases the old inline height').toBe(`${before}px`);
    expect(await listeners(page, 'document'), 'removed handle leaves no document listeners').toEqual(atRest);
    expect(await listeners(page, 'detachedSheet.firstElementChild'), 'retirement removes contact listeners')
      .toEqual(['click', 'pointerdown']);
  } else if (invalidated) {
    await evaluate(`${byId('remove')}.click()`);
    expect(await evaluate(`${byId(handle)}.hasPointerCapture(1)`),
      'an ineligible target retires capture before release').toBe(false);
    expect(await height(), 'an ineligible target shows the accepted binding').toBe(before);
  } else if (cancelled === 'escape' || cancelled === 'second') {
    if (cancelled === 'second') await send('second', last, end - 5);
    else     await page.call('Input.dispatchKeyEvent', { type: 'keyDown', key: 'Escape', code: 'Escape', windowsVirtualKeyCode: 27 });
  } else if (cancelled === 'lost') {
    await evaluate(`${byId(handle)}.releasePointerCapture(1)`);
    await send('move', last + 1, end - 5);
  }
  await send(cancelled === 'cancel' ? 'cancel' : 'up', last, end, releaseOutside ? 240 : 0);
  if (touch) await evaluate(afterFrame);
  expect(await listeners(page, 'document'), 'released contact leaves no document listeners').toEqual(atRest);
  if (['cancel', 'lost'].includes(cancelled) || removed || refused || invalidated) {
    expect(await receipt(), 'aborted gesture delivers no release').toBe('0|0|0|false');
    if (!removed && !invalidated) expect(await height(), 'aborted gesture restores the authored height').toBe(before);
    if (refusedBefore !== null) {
      expect(await evaluate('document.body.turnWork.turns'), 'the refused action attempts one turn').toBe(refusedBefore + 1);
    }
    expect(page.errors).toEqual([]);
    return null;
  }
  const fields = (await receipt()).split('|');
  const timestamps = await evaluate('window.heightDragTimestamps');
  expect(timestamps.map(([type]) => type), 'one trusted pointer sample for each move and release')
    .toEqual([...moves.map(() => 'pointermove'), 'pointerup']);
  const reached = samples.at(-1);
  const heights = [...samples, reached];
  const velocity = releaseVelocity(timestamps.map(([, time], i) => [time, heights[i]]), timestamps.at(-1)[1]);
  expect(Number(fields[0]), 'release delivers once').toBe(1);
  expect(Math.abs(Number(fields[1]) - reached), 'release carries displayed height').toBeLessThanOrEqual(0.05);
  expect(Math.abs(Number(fields[2]) - velocity), 'release carries weighted CSS pixels per second').toBeLessThanOrEqual(8);
  expect(fields[3], 'action uses measured release velocity').toBe(String(reached + velocity * 0.15 < 270));
  expect(page.errors).toEqual([]);
  if (work) {
    const terminal = await work();
    expect(terminal.turns - start.turns, 'one turn per release').toBe(1);
    console.info(JSON.stringify({rows: await evaluate("document.querySelectorAll('[data-testid=sibling]').length"),
      moves: readings.length, styleWrites: readings.reduce((sum, row) => sum + row.height, 0),
      moveTurns: 0, moveBindings: 0, outsideWrites: 0, releaseEvents: 1, releaseTurns: 1, ms: performance.now() - started}));
  }
  return { height, reached, velocity: Number(fields[2]), settled: fields[3] === 'true' };
}

const missingPresentation = 'Chromium presentation feedback for the new height';

async function waitForHeightPresentation(evaluate, expectedHeight) {
  // Element Timing delivers the visible probe's render time after compositor feedback.
  // The probe is painted while the target is still held at the measured height.
  let timer;
  try {
    const height = await Promise.race([
      evaluate(`(async () => {
        await ${afterFrame};
        const height = ${byId('sheet')}.getBoundingClientRect().height;
        if (height !== ${expectedHeight}) return height;
        await new Promise(resolve => {
          const probe = document.createElement('span');
          probe.setAttribute('elementtiming', 'height-drag-presentation');
          probe.style.cssText = 'position:fixed;top:0;left:0;pointer-events:none;color:black;background:white';
          probe.textContent = '.';
          const observer = new PerformanceObserver(list => {
            if (!list.getEntries().some(entry => entry.element === probe && entry.renderTime > 0)) return;
            observer.disconnect();
            resolve();
          });
          observer.observe({type:'element'});
          requestAnimationFrame(() => document.body.append(probe));
        });
        return height;
      })()`),
      new Promise((_, reject) => {
        timer = setTimeout(() => reject(Error(`${missingPresentation}: Chromium presented nothing within 10 seconds`)), 10000);
      }),
    ]);
    expect(height).toBe(expectedHeight);
  } finally { clearTimeout(timer); }
}

function presentedHeightFrame(trace, renderer, id, writtenAt) {
  const frame = firstPaintAfter(rendererFrames(trace, renderer, [id]), writtenAt);
  expect(frame, 'Chromium paints after the height write').toBeDefined();
  const shown = firstPresentationAfter(renderer, frame);
  expect(Number.isFinite(shown), missingPresentation).toBe(true);
  expect(shown).toBeGreaterThanOrEqual(frame.paint);
  expect(frame.paintNodes, 'the presented frame paints the resized target').toContain(id);
  return shown;
}

async function measureMove(page, checkMissingFeedback) {
  const { evaluate } = page;
  const [x, y] = await evaluate(`(()=>{const b=${byId('handle')}.getBoundingClientRect();return [b.x+20,b.y+15]})()`);
  const send = input(page, false, x, y, 'real');
  await send('down', 0);
  await send('move', -10);
  await evaluate(afterFrame);
  const stop = await traceStart(page, [...frameCategories, paintCategory]);
  let trace;
  try {
    const reading = await evaluate(`(() => {
      const sheet = ${byId('sheet')};
      performance.mark('height-drag-clock');
      const before = sheet.getBoundingClientRect().height;
      const observer = new MutationObserver(() => performance.mark('height-drag-write'));
      observer.observe(sheet, {attributes: true, attributeFilter: ['style']});
      document.addEventListener('pointermove', event => {
        if (event.isTrusted) performance.mark('height-drag-input');
      }, {capture: true, once: true});
      return {before, id: sheet.id};
    })()`);
    await send('move', -45);
    await waitForHeightPresentation(evaluate, reading.before + 35);
    trace = await stop();
    const { renderer } = rendererAt(trace, 'height-drag-clock');
    const delivery = renderer.find(event => event.name === 'height-drag-input');
    const writeMark = renderer.find(event => event.name === 'height-drag-write');
    const native = trace.filter(event => event.name === 'InputLatency::MouseMove' && event.ph === 'b');
    expect(native.length, 'one traced Chromium mouse move').toBe(1);
    expect(delivery?.ts, 'trusted pointer delivery in the renderer').toBeGreaterThanOrEqual(native[0].ts);
    expect(writeMark?.ts, 'height write in the renderer').toBeGreaterThanOrEqual(delivery.ts);
    const shown = presentedHeightFrame(trace, renderer, reading.id, writeMark.ts);
    if (checkMissingFeedback) {
      const withoutFeedback = trace.filter(event => event.name !== 'AnimationFrame::Presentation');
      const unpresented = rendererAt(withoutFeedback, 'height-drag-clock').renderer;
      expect(() => presentedHeightFrame(withoutFeedback, unpresented, reading.id, writeMark.ts))
        .toThrow(missingPresentation);
      console.info(`height drag trace seed refused: ${missingPresentation}`);
    }
    return {inputMs: (shown - native[0].ts) / 1000, writeMs: (shown - writeMark.ts) / 1000};
  } finally {
    try { if (!trace) await stop(); }
    finally { await send('up', -45); }
  }
}

function seedOnce(html, anchor, text) {
  if (html.split(anchor).length !== 2) throw Error(`Height drag seed needs one ${JSON.stringify(anchor)} hook`);
  return html.replace(anchor, text);
}

function transitionSource(declaration, {drag = false, done = false, count = 8, unchanged = false, pose = '',
  refused = false, travel = 120, bounds = false, routed = false, later = false, onlyDrag = false} = {}) {
  const routing = routed ? 'routes nav\n  tab home "/" render=build\n    detail "/detail" render=build\n  tab other "/other" render=build\n  notfound render=build\n\n' : '';
  const binding = drag ? 'sheetPx' : `(done ? 200 : ${200 + travel})`;
  const destination = routed ? 'stop(height + velocity * 0.15)' : 'stop(0)';
  const scripts = drag ? `fn stop(projected: number) -> number = projected < 300 ? 200 : ${routed ? 400 : 200 + travel}\nfn changeStop(projected: number) -> number = projected < 300 ? ${later ? 240 : 200} : ${200 + travel}\n\n` : '';
  const countRelease = refused ? 'released / (height - height)' : 'released + 1';
  const pane = routed ? '      for t in nav.tabs key=t.name\n        for entry in t.stack key=entry.id\n          column navigationKey=`\${entry.id}`\n            if entry.name == "detail"\n' : '';
  const indent = routed ? '              ' : '      ';
  return `${routing}${scripts}component App
${drag ? `  state sheetPx = ${done ? 200 : 200 + travel}\n` : ''}  state done = ${done}
  state released = 0
  state speed = 0
  action change
    done = true
${drag ? `    sheetPx = changeStop(0)\n` : ''}${routed ? '  action openSheet\n    nav = push(nav, "/detail")\n  action follow(url: string)\n    nav = go(nav, url)\n' : ''}  action release(height: number, velocity: number)
    done = ${unchanged ? 'false' : 'true'}
    released = ${countRelease}
    speed = velocity
${drag && !unchanged ? `    sheetPx = ${destination}\n` : ''}  view
    column width=640 height=600 position="relative"${routed ? ' navigationKey=`\${top(nav).id}` navigationBack="back" navigate=follow' : ''}
${routed ? '      button press=openSheet testId="open-sheet"\n        text "Open sheet"\n' : ''}${onlyDrag ? '' : '      button press=change testId="change"\n        text "Change"\n'}      text \`\${released}|\${speed}\` testId="release-receipt"
      for item in range(${count}) key=item
        text "retained"
${pane}${indent}column id="sheet" testId="sheet" height=${binding}${bounds ? ' max-height=390' : ''} opacity=(done ? 0.25 : 1) width=260 position="absolute" ${routed ? 'top=120' : 'bottom=0'} box-sizing="border-box"${declaration ? ` transition="${declaration}"` : ''}${pose ? ' '+pose : ''}
${indent}  ${drag ? 'column heightDragFor="sheet" heightrelease=release testId="handle" height=40 width=160 touch-action="none"' : 'text "Sheet" testId="handle"'}
`;
}

async function controlledAnimation(page) {
  await page.call('Animation.enable');
  await page.call('Animation.setPlaybackRate', {playbackRate:0});
  await page.evaluate(afterFrame);
}

async function timedReadings(page, property, easing, duration, delay, from, to) {
  const sample = await page.evaluate(`(() => {
    const target=${byId('sheet')};
    const animations=target.getAnimations();
    const running=animations.find(animation=>animation.transitionProperty===${JSON.stringify(property)});
    if (!running) return {properties:animations.map(animation=>animation.transitionProperty)};
    const normalized=document.createElement('span');
    const reference=normalized.animate([{opacity:0},{opacity:1}], {
      duration:${duration}, easing:${JSON.stringify(easing)}, fill:'both'
    });
    reference.pause();
    const readings=[0,.25,.5,.75,1].map(fraction=>{
      running.currentTime=${delay}+fraction*${duration};
      reference.currentTime=fraction*${duration};
      const value = running.transitionProperty === 'translate'
        ? target.getBoundingClientRect().x
        : getComputedStyle(target)[running.transitionProperty];
      return [value, reference.effect.getComputedTiming().progress];
    });
    reference.cancel();
    const {duration,delay}=running.effect.getTiming();
    return {readings,duration,delay,properties:animations.map(animation=>animation.transitionProperty)};
  })()`);
  expect(sample.properties, 'the declared CSS property animates exactly once').toEqual([property]);
  expect([sample.duration, sample.delay], 'the last matching duration and delay govern').toEqual([duration, delay]);
  for (const [value, progress] of sample.readings) {
    let actual = parseFloat(value);
    if (property === 'filter') {
      const list = value.match(/^blur\(([\d.]+)px\) contrast\(([\d.]+)\)$/);
      expect(list, 'both filters stay in application order').not.toBeNull();
      actual = Number(list[1]);
      expect(Math.abs(Number(list[2]) - (1 + progress)), 'contrast follows the same easing').toBeLessThan(0.001);
    }
    expect(Math.abs(actual - (from + (to - from) * progress)),
      'the presented transition follows the browser easing').toBeLessThan(property === 'height' ? 0.05 : 0.001);
  }
}

async function transitionDrag(page, from, {measure = false} = {}) {
  const [x,y] = await page.evaluate(`(()=>{const b=${byId('handle')}.getBoundingClientRect();return [b.x+20,b.y+15]})()`);
  const send = input(page,false,x,y);
  const work = measure ? await countMoves(page) : undefined;
  const started = performance.now();
  const start = await work?.();
  await send('down',0,0);
  await work?.(); // The contact can suspend its transition before its first move.
  for (const [offset, at] of [[10,10],[60,30]]) {
    await send('move',offset,at);
    if (work) {
      const counts = await work();
      expect(counts, 'a timed drag move writes one height with no turn or binding evaluation')
        .toEqual({turns:start.turns,bindings:start.bindings,height:1,outside:0,targetStyle:1,unrelated:0,holds:offset===10 ? 1 : 0});
    }
  }
  expect(await page.evaluate(`${byId('sheet')}.getBoundingClientRect().height`),
    'drag writes present without height interpolation').toBe(from);
  await send('up',60,40);
  expect(await page.evaluate(`${byId('release-receipt')}.textContent.split('|')[0]`)).toBe('1');
  if (work) {
    const end = await work();
    const counts = {turns:end.turns-start.turns,bindings:end.bindings-start.bindings,targetStyle:end.targetStyle};
    expect(counts.turns).toBe(1);
    console.info(JSON.stringify({event:'timed drag', ms:performance.now()-started, ...counts}));
    return counts;
  }
}

// Closed form in terms of damping ratio and natural frequency, independent
// of the browser samples and the dispatched property.
function oscillator([stiffness,damping,mass], displacement, velocity, seconds) {
  const frequency=Math.sqrt(stiffness/mass), ratio=damping/(2*mass*frequency);
  const alpha=ratio*frequency, initial=velocity+alpha*displacement;
  const exp=Math.exp(-alpha*seconds);
  if (Math.abs(ratio-1)<=1e-12) {
    const inner=displacement+initial*seconds;
    return [exp*inner,exp*(initial-alpha*inner)];
  }
  const f=frequency*Math.sqrt(Math.abs(1-ratio*ratio)), phase=f*seconds;
  const under=ratio<1;
  const c=under?Math.cos(phase):Math.cosh(phase), s=under?Math.sin(phase):Math.sinh(phase);
  const value=displacement*c+initial*s/f;
  return [exp*value,exp*(initial*c+(under?-1:1)*displacement*f*s-alpha*value)];
}

function springDuration(config, displacement, velocity) {
  for (let step=0;step<2400;step++) {
    const [moved,speed]=oscillator(config,displacement,velocity,step/240);
    if (Math.abs(moved)<0.001 && Math.abs(speed)<0.001) return step/240;
  }
  return 10;
}

function springDeclaration(config) {
  return `height -exact-spring(${config.join(', ')})`;
}

async function springFrames(page, config, from, to, velocity, unit = false, max = Infinity) {
  const started = performance.now();
  const duration=springDuration(config,unit?1:from-to,velocity);
  const rust = !unit && config.every((value, i) => value === overdamped.config[i])
    ? overdamped.rows : [];
  const samples=await page.evaluate(`(() => {
    const sheet=${byId('sheet')};
    const animations=sheet.getAnimations();
    if(animations.length!==1)return {count:animations.length};
    const a=animations[0];
    const times=Array.from({length:401},(_,i)=>i/400*${duration});
    const values=times.map(t=>{
      a.currentTime=t*1000;
      return sheet.getBoundingClientRect().height;
    });
    const reference = ${JSON.stringify(rust.map(([seconds]) => seconds))}.map(seconds => {
      a.currentTime = seconds * 1000;
      return sheet.getBoundingClientRect().height;
    });
    return {count:animations.length,duration:a.effect.getTiming().duration,values,times,
      frames:a.effect.getKeyframes().length,reference};
  })()`);
  expect(samples.count,'one spring animation owns the height').toBe(1);
  expect(Math.abs(samples.duration-duration*1000),'spring duration is the first rest sample or cap').toBeLessThan(0.01);
  if (!unit) expect(samples.frames,'release samples at most 2400 steps and one final value').toBeLessThanOrEqual(2401);
  let worst=0;
  for (const [index,seconds] of samples.times.entries()) {
    const [moved]=oscillator(config,from-to,velocity,seconds);
    const wanted=index===samples.times.length-1?to:Math.max(0,Math.min(max,to+moved));
    worst = Math.max(worst,Math.abs(samples.values[index]-wanted));
  }
  expect(worst,'spring height follows the closed form within 0.5 pixels').toBeLessThanOrEqual(0.5);
  for (const [index, [, [rest, toward, away]]] of rust.entries()) {
    const velocityOffset = velocity < 0
      ? (toward-rest) * velocity / overdamped.velocities[1]
      : (away-rest) * velocity / overdamped.velocities[2];
    const expected = to + rest * (from-to) / overdamped.displacement + velocityOffset;
    expect(Math.abs(samples.reference[index] - expected), 'overdamped browser frame agrees with Rust sampler')
      .toBeLessThanOrEqual(0.5);
  }
  console.info(JSON.stringify({event:unit?'spring from rest':'spring release',config,from,to,velocity,duration,worst,frames:samples.frames,ms:performance.now()-started}));
}

async function springWritesAcrossFrames(page, seed = false) {
  const result = await page.evaluate(`(async () => {
    const sheet = ${byId('sheet')};
    const animation = sheet.getAnimations()[0];
    if (!animation) throw Error('no running spring');
    const observer = new MutationObserver(records => writes += records.length);
    let writes = 0, frames = 0;
    observer.observe(sheet, {attributes: true, attributeFilter: ['style']});
    const started = performance.now();
    const times = [];
    for (; frames < 4; frames++) {
      await new Promise(done => requestAnimationFrame(done));
      if (${seed}) sheet.style.opacity = (frames + 1) / 5;
      times.push(animation.currentTime);
    }
    await new Promise(done => requestAnimationFrame(done));
    observer.disconnect();
    return {writes, frames, times, ms: performance.now() - started};
  })()`);
  expect(result.frames, 'the write check spans four animation frames').toBe(4);
  expect(result.times.every((time, index) => time !== null &&
    (index === 0 || time > result.times[index - 1])), 'the spring advances on each observed frame').toBe(true);
  expect(result.writes, 'the running spring makes zero inline style writes across frames').toBe(0);
  console.info(JSON.stringify({event:'spring frame work', ...result}));
}

export {
  byId, afterFrame, contract, publishedPage, publish, browserPage, input, releaseVelocity, drag, measureMove,
  seedOnce, transitionSource, controlledAnimation, timedReadings, transitionDrag, springDeclaration,
  springFrames, springWritesAcrossFrames,
};
