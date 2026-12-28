import { beforeAll, describe, expect, test } from 'bun:test';
import { readFileSync } from 'node:fs';
import { engine } from '../src/motion-runtime.js';
import { publishGestures } from './support/browser.mjs';

let wasmBytes;
beforeAll(() => {
  ({wasmBytes} = publishGestures());
}, 60_000);

test('gestures with no position handler omit lift projection', () => {
  const exports = WebAssembly.Module.exports(new WebAssembly.Module(wasmBytes));
  expect(exports.map(e => e.name)).not.toContain('m_gp_tap_positions');
});

function makeFakeElement(id) {
  return {
    id,
    style: { cssText: '', touchAction: 'auto', translate: '0px 0px' },
    isConnected: true,
    listeners: new Map(),
    addEventListener(t, fn) { this.listeners.set(t, fn); },
    removeEventListener(t, fn) { if (this.listeners.get(t) === fn) this.listeners.delete(t); },
    dispatch(e) { this.listeners.get(e.type)?.(e); },
  };
}

describe('Real exact-web-motion WASM + web/src/motion-runtime.js E2E (LLP 1215.001 / 1215.002 / 1241 D4)', () => {
  test('executes real Rust WASM detent sheet, haptic, spring lowering, swipe, and visibility wiring', async () => {
    const animateOps = [];
    const sheet = makeFakeElement('sheet-7');
    const card = makeFakeElement('card-8');
    const views = new Map([[7, sheet], [8, card]]);
    const idMap = new Map([[sheet, 7], [card, 8]]);

    let translateWhenSpringAnimated = null;
    const prevFiles = globalThis.__files;
    globalThis.__files = (name) => (name === 'motion.wasm' ? wasmBytes : null);
    let mo;
    try {
      let nowMs = 0;
      mo = await engine({
        clock: { agent: true, get now() { return nowMs; } },
        wall: () => nowMs,
        views,
        viewId: (el) => idMap.get(el),
        controller: {
          animate: (op) => {
            if (op.id === 7 && op.values && op.values.length > 0) {
              translateWhenSpringAnimated = sheet.style.translate;
            }
            animateOps.push(op);
          },
          retire: () => {},
          destroy: () => {},
        },
        say: (msg) => { throw new Error(`unexpected motion error: ${msg}`); },
      });

      mo.observe(7, ['0px 0px', 1, 0, 1, 'translate -exact-spring(180, 12, 1)', null]);
      mo.flush();

      const lifecycle = [];
      const haptics = [];
      const presents = [];
      const detentCommits = [];
      sheet.$detentrelease = (target, velocity) => detentCommits.push([target, velocity]);
      const detach = mo.gesture(sheet, 'detents(translate, 0, 300, 600, resistance=0.2)', {
        onEvent: (ev) => lifecycle.push(ev),
        onHaptic: (ev) => haptics.push(ev),
        onPresent: (ev) => presents.push(ev),
      });
      expect(typeof detach).toBe('function');
      expect(mo.gesture(sheet, 'detents(translate, 0, 300, 600, resistance=0.2)')).toBe(detach);
      expect(sheet.style.touchAction).toBe('pan-x pinch-zoom');

      nowMs = 0;
      sheet.dispatch({ type: 'pointerdown', pointerId: 1, clientX: 50, clientY: 0, timeStamp: 0 });
      nowMs = 10;
      sheet.dispatch({ type: 'pointermove', pointerId: 1, clientX: 50, clientY: 16, timeStamp: 10 });
      nowMs = 40;
      sheet.dispatch({ type: 'pointermove', pointerId: 1, clientX: 50, clientY: 330, timeStamp: 40 });

      expect(lifecycle.some((e) => e.kind === 'began')).toBe(true);
      expect(presents.length).toBeGreaterThanOrEqual(2);
      expect(sheet.style.translate).not.toBe('0px 0px');
      expect(haptics.length).toBe(1);
      expect(haptics[0].kind).toBe('selection');

      nowMs = 60;
      sheet.dispatch({ type: 'pointerup', pointerId: 1, clientX: 50, clientY: 330, timeStamp: 60 });

      const ended = lifecycle.find((e) => e.kind === 'ended');
      expect(ended).toBeDefined();
      expect(ended.committedTarget[1]).toBe(600);
      expect(sheet.style.translate).toBe('0px 600px');
      expect(translateWhenSpringAnimated).toBe('0px 600px');
      expect(detentCommits.length).toBe(1);
      expect(detentCommits[0][0]).toBe(600);

      let swipeFired = 0;
      card.$swipe = () => { swipeFired += 1; };
      mo.observe(8, ['0px 0px', 1, 0, 1, 'translate -exact-spring(180, 12, 1)', null]);
      mo.flush();
      mo.swipe(card);
      expect(card.style.touchAction).toBe('pan-y pinch-zoom');
      // Starting inside the 20px leading edge yields to system back.
      nowMs = 100;
      card.dispatch({ type: 'pointerdown', pointerId: 2, clientX: 10, clientY: 50, timeStamp: 100 });
      nowMs = 115;
      card.dispatch({ type: 'pointermove', pointerId: 2, clientX: 25, clientY: 50, timeStamp: 115 });
      nowMs = 130;
      card.dispatch({ type: 'pointermove', pointerId: 2, clientX: 140, clientY: 50, timeStamp: 130 });
      nowMs = 145;
      card.dispatch({ type: 'pointerup', pointerId: 2, clientX: 140, clientY: 50, timeStamp: 145 });
      expect(swipeFired).toBe(0);
      // Starting past 20px recognizes & fires swipe.
      nowMs = 200;
      card.dispatch({ type: 'pointerdown', pointerId: 3, clientX: 40, clientY: 50, timeStamp: 200 });
      nowMs = 215;
      card.dispatch({ type: 'pointermove', pointerId: 3, clientX: 55, clientY: 50, timeStamp: 215 });
      nowMs = 230;
      card.dispatch({ type: 'pointermove', pointerId: 3, clientX: 170, clientY: 50, timeStamp: 230 });
      nowMs = 245;
      card.dispatch({ type: 'pointerup', pointerId: 3, clientX: 170, clientY: 50, timeStamp: 245 });
      expect(swipeFired).toBe(1);
      // Disabled element refuses commit dispatch (P13 guard).
      card.closest = (sel) => (sel.includes('[disabled]') ? card : null);
      nowMs = 300;
      card.dispatch({ type: 'pointerdown', pointerId: 4, clientX: 40, clientY: 50, timeStamp: 300 });
      nowMs = 315;
      card.dispatch({ type: 'pointermove', pointerId: 4, clientX: 55, clientY: 50, timeStamp: 315 });
      nowMs = 330;
      card.dispatch({ type: 'pointermove', pointerId: 4, clientX: 170, clientY: 50, timeStamp: 330 });
      nowMs = 345;
      card.dispatch({ type: 'pointerup', pointerId: 4, clientX: 170, clientY: 50, timeStamp: 345 });
      expect(swipeFired).toBe(1);
      card.closest = undefined;

      mo.setVisible(7, false);
      mo.setStill(true);
      mo.gone(7);
      expect(sheet.style.touchAction).toBe('auto');
      expect(sheet.listeners.size).toBe(0);
      mo.gone(8);
      expect(card.style.touchAction).toBe('auto');
      expect(card.listeners.size).toBe(0);
    } finally {
      mo?.close?.();
      globalThis.__files = prevFiles;
    }
  }, 60_000);
});

test('percentage translate springs settle in the untransformed border box', async () => {
  const previous = globalThis.__files;
  globalThis.__files = () => wasmBytes;
  try {
    const values = ['20px', '10%', '0px 50%'];
    const views = new Map(values.map((_, i) => [i + 1, { offsetWidth: 200, offsetHeight: 40 }]));
    const ops = [];
    const motion = await engine({
      views,
      clock: { agent: true, now: 0 },
      controller: { animate: op => ops.push(op) },
    });
    const spring = 'translate -exact-spring(300, 20, 1)';
    for (const [i, initial] of values.entries()) {
      motion.observe(i + 1, [initial, 1, 0, 1, spring]);
      motion.observe(i + 1, ['0px', 1, 0, 1, spring]);
    }
    motion.flush();
    expect(ops).toHaveLength(3);
    expect(ops[0].duration).toBeGreaterThan(0);
    expect(ops.map(op => op.duration)).toEqual(Array(3).fill(ops[0].duration));
  } finally {
    if (previous === undefined) delete globalThis.__files;
    else globalThis.__files = previous;
  }
});

async function translationFrames(cases) {
  const previous = globalThis.__files;
  globalThis.__files = () => wasmBytes;
  const views = new Map();
  const samples = [];
  let motion;
  try {
    motion = await engine({ views, clock: { agent: true, now: 0 } });
    for (const [i, [from, to, velocity, fn = '-exact-spring']] of cases.entries()) {
      const id = i + 1;
      views.set(id, {
        offsetWidth: 200, offsetHeight: 40,
        animate(frames, { duration }) {
          samples[i] = { frames: frames.map(frame => frame.translate), duration };
          return { cancel() {} };
        },
      });
      const transition = `translate ${fn}(300, 20, 1)`;
      motion.observe(id, [from, 1, 0, 1, transition]);
      motion.observe(id, [to, 1, 0, 1, transition, velocity]);
    }
    motion.flush();
    return samples;
  } finally {
    motion?.close?.();
    if (previous === undefined) delete globalThis.__files;
    else globalThis.__files = previous;
  }
}

test('the default player preserves percentages on both axes and on mixed frames', async () => {
  const [relative, mixed] = await translationFrames([['10% 50%', '0px'], ['20px', '-15%']]);
  expect(relative.frames[0]).toBe('10% 50%');
  expect(relative.frames.at(-1)).toBe('0px 0px');
  expect(mixed.frames[0]).toBe('20px 0px');
  expect(mixed.frames[1]).toMatch(/^calc\([\d.]+px - [\d.]+%\) 0px$/);
  expect(mixed.frames.at(-1)).toBe('-15% 0px');
});

test('spring velocity requires two CSS numbers', async () => {
  const [rest, dot, exp, fraction, whole] = await translationFrames(
    [null, '5. 0', '5.e1 0', '+.5e1 0', '5 0'].map(v => ['20px', '0px', v])
  );
  expect(dot).toEqual(rest);
  expect(exp).toEqual(rest);
  expect(fraction).toEqual(whole);
  expect(fraction.frames[1]).not.toEqual(rest.frames[1]);
});

test('the spring function is case insensitive when measuring a percentage', async () => {
  const [lower, upper] = await translationFrames([['10%', '0px'], ['10%', '0px', null, '-EXACT-SPRING']]);
  expect(upper.duration).toBe(lower.duration);
});

test('reduced motion skips swipe returns without changing tracking, commits or another session', async () => {
  const saved = {files: globalThis.__files, media: globalThis.matchMedia};
  globalThis.__files = () => wasmBytes;
  const sessions = [];
  async function card(reduced, explicit = false, legacy = false) {
    const media = new EventTarget();
    if (legacy) {
      media.addListener = media.addEventListener.bind(media, 'change');
      media.removeListener = media.removeEventListener.bind(media, 'change');
      media.addEventListener = media.removeEventListener = undefined;
    }
    media.matches = reduced;
    globalThis.matchMedia = () => media;
    const el = makeFakeElement(1);
    const commits = [];
    el.$swipe = () => commits.push('right');
    el.$swipeleft = () => commits.push('left');
    let active = false, now = 0;
    const mo = await engine({
      views: new Map([[1, el]]), viewId: () => 1, wall: () => now,
      controller: {animate(op) { active = op.duration > 0; }},
    });
    sessions.push(mo);
    mo.observe(1, ['0px 0px', 1, 0, 1, null]);
    mo.gesture(el, explicit ? 'swipe(both, knee=64, commit=110)' : 'swipe(both, knee=64)');
    const send = (type, x) => el.dispatch({type, clientX: 112 + x, clientY: 20, timeStamp: now += 10});
    send('pointerdown', -12);
    send('pointermove', 0);
    send('pointermove', 40);
    expect(parseFloat(el.style.translate)).toBe(40);
    return {
      set(value) {
        media.matches = value;
        media.dispatchEvent(new Event('change'));
      },
      release(x, cancel = false) {
        send('pointermove', x);
        if (x === 90) expect(parseFloat(el.style.translate)).toBeGreaterThan(64);
        send(cancel ? 'pointercancel' : 'pointerup', x);
      },
      read: () => [parseFloat(el.style.translate), active, commits],
    };
  }
  try {
    const a = await card(false), b = await card(false, false, true);
    a.set(true);
    expect(a.read()[0]).toBe(40);
    a.release(90);
    expect(a.read()).toEqual([0, false, ['right']]);
    b.release(40);
    expect(b.read()[1]).toBe(true);
    b.set(true);
    expect(b.read()).toEqual([0, false, []]);
    b.set(false);
    expect(b.read()).toEqual([0, false, []]);
    const short = await card(true);
    short.release(40);
    expect(short.read()).toEqual([0, false, []]);
    for (const explicit of [false, true]) {
      const c = await card(true, explicit);
      c.release(90);
      expect(c.read()).toEqual([explicit ? 110 : 0, false, ['right']]);
    }
    const cancelled = await card(true, true);
    cancelled.release(90, true);
    expect(cancelled.read()).toEqual([0, false, []]);
  } finally {
    for (const session of sessions) session.close();
    globalThis.__files = saved.files;
    globalThis.matchMedia = saved.media;
  }
});

test('a swipe drags from the authored place and returns to it', async () => {
  const saved = globalThis.__files;
  globalThis.__files = () => wasmBytes;
  let now = 0;
  try {
    for (const origin of [40, -40, 0]) for (const knee of ['64', '25%']) {
      const el = makeFakeElement(1), defaultView = makeFakeElement(0), commits = [];
      Object.assign(el, {offsetWidth: 256, setPointerCapture() {}, ownerDocument: {defaultView}, $swipe: () => commits.push('right'), $swipeleft: () => commits.push('left')});
      const mo = await engine({
        views: new Map([[1, el]]), viewId: () => 1, wall: () => now,
        controller: {animate() {}},
      });
      mo.observe(1, [`${origin}px 0px`, 1, 0, 1, null]);
      const swipe = more => mo.gesture(el, `swipe(both, resistance=1, knee=${knee}, cancel-press=knee${more})`);
      swipe('');
      const drag = (to, press, from = origin, rest = origin) => {
        const send = (type, x) => {
          const event = {type, clientX: 200 + x, clientY: 20, timeStamp: now += 200, pointerId: 1, isTrusted: true};
          for (const currentTarget of [defaultView, el]) currentTarget.dispatch({...event, currentTarget});
        };
        el.$press = null;
        send('pointerdown', -12 * Math.sign(to));
        el.$press = {pointer: 1};
        send('pointermove', 0);
        send('pointermove', to);
        expect(parseFloat(el.style.translate)).toBe(from + to);
        expect(el.$press === null).toBe(press);
        send('pointerup', to);
        expect(parseFloat(el.style.translate)).toBe(rest);
        now += 5000;
        mo.flush();
      };
      drag(40, false);
      drag(-40, false);
      expect(commits).toEqual([]);
      drag(100, true);
      drag(-100, true);
      expect(commits).toEqual(['right', 'left']);
      // A card that `commit=` has left aside returns, also at another width or with another gesture.
      for (const change of [() => el.offsetWidth += 40, () => swipe(', commit=120')]) {
        swipe(', commit=110');
        drag(100, true, origin, origin + 110);
        change();
        drag(-90, true, origin + 110);
      }
      mo.close();
    }
  } finally {
    globalThis.__files = saved;
  }
});

test('a percent knee takes the layout width that each contact begins with', async () => {
  const saved = globalThis.__files;
  globalThis.__files = () => wasmBytes;
  const el = makeFakeElement(1), views = new Map([[1, el]]), commits = [];
  el.$swipe = () => commits.push(el.offsetWidth);
  let now = 0, mo;
  try {
    mo = await engine({views, viewId: () => 1, wall: () => now, controller: {animate() {}}});
    for (const dsl of ['swipe(both, knee=25%)', 'swipe(both, knee=64)']) {
      mo.gesture(el, dsl);
      for (const [width, distance] of [[320, 75], [320, 85], [600, 145], [600, 155], [undefined, 145]]) {
        el.offsetWidth = width;
        const send = (type, x) => el.dispatch({type, clientX: 112 + x, clientY: 20, timeStamp: now += 200});
        send('pointerdown', -12);
        send('pointermove', 0);
        el.offsetWidth = 40;
        send('pointermove', distance);
        el.offsetWidth = width;
        send('pointerup', distance);
        now += 5000;
        mo.observe(1, ['0px 0px', 1, 0, 1, null]);
      }
      expect(commits.splice(0)).toEqual(dsl.includes('%') ? [320, 600] : [320, 320, 600, 600, undefined]);
    }
    // A second finger lands before the first one has moved. The knee stays at 80.
    mo.gesture(el, 'swipe(both, knee=25%)');
    const send = (type, pointerId, x) => el.dispatch({type, pointerId, clientX: 100 + x, clientY: 20, timeStamp: now += 200});
    el.offsetWidth = 320;
    send('pointerdown', 1, 0);
    el.offsetWidth = 600;
    send('pointerdown', 2, 50);
    for (const x of [12, 112]) send('pointermove', 1, x);
    send('pointerup', 1, 112);
    send('pointerup', 2, 50);
    expect(commits.splice(0)).toEqual([600]);
    for (const percent of ['0%', '101%', '-5%', 'x%']) expect(mo.gesture(el, `swipe(both, knee=${percent})`)).toBeNull();
  } finally {
    mo?.close();
    globalThis.__files = saved;
  }
});

test('motion can open and close with a static media query or an empty module', async () => {
  const {matchMedia, __files} = globalThis;
  try {
    globalThis.matchMedia = () => ({matches: true});
    globalThis.__files = () => wasmBytes;
    (await engine()).close();
    globalThis.matchMedia = () => Object.assign(new EventTarget(), {matches: true});
    globalThis.__files = () => Uint8Array.of(0, 97, 115, 109, 1, 0, 0, 0);
    (await engine()).close();
  } finally {
    globalThis.matchMedia = matchMedia;
    globalThis.__files = __files;
  }
});

test('a page plays the cues of a swipe as the motion crate does', async () => {
  const table = readFileSync(new URL('../../motion/tests/it/gesture/swipe-cues.txt', import.meta.url), 'utf8')
    .split('\n').filter(line => line && !line.startsWith('#'));
  expect(table.length).toBeGreaterThan(10);
  const saved = {files: globalThis.__files, vibrate: navigator.vibrate};
  globalThis.__files = () => wasmBytes;
  let now = 0, shown;
  const pulses = [];
  navigator.vibrate = pattern => pulses.push(pattern);
  try {
    for (const [knee, origin, line] of table.flatMap(line => {
      const own = line.match(/^knee=(\S+) (.*)/);
      return own ? [[own[1], 0, own[2]]] : [['64', 0, line], ['25%', 0, line], ['64', 40, line], ['25%', -40, line]];
    })) {
      const [side, first, ...steps] = line.split(' ');
      const swipe = choice => `swipe(${side}, haptic=${choice}, knee=${knee})`;
      const el = makeFakeElement(1);
      el.offsetWidth = 256;
      el.$swipe = () => shown.push('right');
      el.$swipeleft = () => shown.push('left');
      const mo = await engine({views: new Map([[1, el]]), viewId: () => 1, wall: () => now, controller: {animate() {}}});
      mo.observe(1, [`${origin}px 0px`, 1, 0, 1, null]);
      mo.gesture(el, swipe(first), {onHaptic: ({kind}) => { shown[shown.length - 1] += {'impact-light': '!', commit: '*'}[kind]; }});
      const send = (type, x) => el.dispatch({type, clientX: 105 + x, clientY: 20, timeStamp: now += 100});
      let x = 0;
      send('pointerdown', -5);
      send('pointermove', 0);
      shown = [side, first];
      for (const step of steps.slice(0, -1)) {
        if (step[0] === '=') {
          expect(mo.retune(el, swipe(step.slice(1)))).toBe(true);
          shown.push(step);
          continue;
        }
        shown.push(String(x = parseFloat(step)));
        send('pointermove', x);
      }
      const sent = shown.length;
      send('pointerup', x);
      if (shown.length === sent) shown.push('none');
      expect(shown.join(' '), `${knee} from ${origin}`).toBe(line);
      const cues = line.match(/[!*]/g) ?? [];
      expect(pulses.splice(0)).toEqual(cues.map(cue => cue === '!' ? 12 : [12, 60, 12]));
      for (const other of [`swipe(${side}, knee=65)`, `swipe(${side}, haptic=loud, knee=${knee})`, null]) {
        expect(mo.retune(el, other)).toBe(false);
      }
      expect(mo.gesture(el, `swipe(${side}, haptic=loud, knee=${knee})`)).toBeNull();
      mo.close();
    }
  } finally {
    globalThis.__files = saved.files;
    navigator.vibrate = saved.vibrate;
  }
});

test('each swipe of a node plays its own cues, and only a swipe takes the option', async () => {
  const saved = {files: globalThis.__files, vibrate: navigator.vibrate};
  globalThis.__files = () => wasmBytes;
  let now = 0;
  const pulses = [];
  navigator.vibrate = pattern => pulses.push(pattern);
  const el = makeFakeElement(1);
  el.offsetWidth = 256;
  const mo = await engine({views: new Map([[1, el]]), viewId: () => 1, wall: () => now, controller: {animate() {}}});
  const send = (type, x) => el.dispatch({type, clientX: 100 + x, clientY: 20, timeStamp: now += 100});
  try {
    mo.observe(1, ['0px 0px', 1, 0, 1, null]);
    for (const [first, second, expected] of [
      ['none', 'outward', []],
      ['both', 'outward', [12]],
      ['outward', 'none', [[12, 60, 12]]],
    ]) {
      mo.gesture(el, `swipe(right, haptic=${first}); swipe(left, haptic=${second})`);
      send('pointerdown', 0);
      send('pointermove', 5);
      send('pointermove', 95);
      send('pointerup', 95);
      expect(pulses.splice(0), `${first} ${second}`).toEqual(expected);
    }
    mo.gesture(el, 'swipe(haptic=both, knee=25%)');
    for (const [same, expected] of [
      ['swipe(knee=25%)', []],
      ['swipe( knee = 25% , haptic = none )', []],
      ['swipe(haptic=both,knee=25%)', [12, 12]],
    ]) {
      send('pointerdown', 0);
      send('pointerup', 0);
      expect(mo.retune(el, same), same).toBe(true);
      for (const x of [0, 5, 95, 35]) send(x ? 'pointermove' : 'pointerdown', x);
      send('pointerup', 35);
      expect(pulses.splice(0), same).toEqual(expected);
    }
    mo.gesture(el, 'swipe(right); detents(height, 1 20)');
    expect(mo.retune(el, 'swipe(right, haptic=both); detents(height, 120)')).toBe(false);
    for (const refused of ['pan(x, haptic=both)', 'swipe(right); detents(translate, 0, 300, haptic=none)']) {
      expect(mo.gesture(el, refused), refused).toBeNull();
    }
  } finally {
    mo.close();
    globalThis.__files = saved.files;
    navigator.vibrate = saved.vibrate;
  }
});

test('a held height takes only new targets from the page', async () => {
  const saved = globalThis.__files;
  globalThis.__files = () => wasmBytes;
  const sheet = makeFakeElement(1), changes = [];
  sheet.getAttribute = () => 'height:' + sheet.style.height + ';opacity:' + sheet.style.opacity;
  let mo, now = 0;
  try {
    mo = await engine({views: new Map([[1, sheet]]), viewId: () => 1, wall: () => now,
      controller: {animate: op => changes.push(op.property)}});
    mo.height(1, [80, null]);
    mo.gesture(sheet, 'detents(height, 60, 80, 200)');
    const send = (type, y) => sheet.dispatch({type, clientX: 100, clientY: y, timeStamp: now += 20});
    send('pointerdown', 40);
    send('pointermove', 46);
    send('pointermove', 36);
    expect(sheet.style.height).toBe('70px');
    // An opacity edit repeats the page's height. Only a new height cancels the return.
    changes.length = 0;
    Object.assign(sheet.style, {height: '80px', opacity: '0.5'});
    mo.restyle(sheet);
    expect(changes).not.toContain('height');
    expect(sheet.style.height).toBe('70px');
    // A new target can coincide with the height under the finger.
    sheet.style.height = '70px';
    mo.restyle(sheet);
    expect(changes.filter(p => p === 'height')).toHaveLength(1);
  } finally {
    mo?.close();
    globalThis.__files = saved;
  }
});
