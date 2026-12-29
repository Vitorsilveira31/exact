// The page of a script game in a browser: what a person's mouse, keys and fingers become, and what a drawing leaves.
import { afterAll, beforeAll, expect, setDefaultTimeout, test } from 'bun:test';
import { mkdtempSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { suiteBrowser } from '../../../tools/browser/launch.mjs';
import { gameOf } from '../runtime.mjs';
import { pageOf } from '../ship.mjs';
import { facesOf } from '../touch.mjs';
import { stockBytes } from './stock.mjs';

setDefaultTimeout(60_000); // a watchdog for a hang, and no bound on work
const HERE = join(import.meta.dir, '..');
let root, browser, made = 0;
beforeAll(async () => { root = mkdtempSync(join(tmpdir(), 'script-page-')); browser = await suiteBrowser(); });
afterAll(async () => { await browser.close(); rmSync(root, { recursive: true, force: true }); });

const written = (name, text) => { const file = join(root, name); writeFileSync(file, text); return file; };
/** A page of a game given by its source, 160 by 90 in a window twice that, with its errors. */
async function opened(html, options = {}) {
  const context = await browser.newContext({ viewport: { width: 320, height: 180 }, ...options }), page = await context.newPage(), errors = [];
  page.on('pageerror', error => errors.push(String(error)));
  await page.goto(`file://${written(`${made++}.html`, html)}`);
  await page.waitForFunction(() => exactGame.tick > 0);
  return { page, context, errors, state: () => page.evaluate(() => exactGame.state), ticks: async n => { const from = await page.evaluate(() => exactGame.tick); await page.waitForFunction(at => exactGame.tick >= at, from + n); } };
}
const game = source => pageOf(written(`${made++}.js`, `export default { size: [160, 90], draw() {}, ${source} };`), 'Game', { minify: false });

test('each mouse button is held from its press to its own release, in any order', async () => {
  const { page, state, ticks, context } = await opened(await game(`
    start: () => ({ log: [] }),
    update(s, g) { for (const name of ['mouse:0', 'mouse:2']) { if (g.pressed(name)) s.log.push('+' + name); if (g.released(name)) s.log.push('-' + name); } s.down = g.pointer.down; }`));
  await page.mouse.move(100, 100);
  for (const [way, button] of [['down', 'left'], ['down', 'right'], ['up', 'left'], ['up', 'right']]) { await page.mouse[way]({ button }); await ticks(2); }
  expect(await state()).toEqual({ log: ['+mouse:0', '+mouse:2', '-mouse:0', '-mouse:2'], down: false });
  await context.close();
});

test('Control is a key of a game that names it, and starts a shortcut in any other', async () => {
  const update = "update(s, g) { s.held = ['crouch', 'KeyR'].filter(name => g.down(name)); }";
  const crouching = await opened(await game(`controls: { crouch: ['ControlLeft'] }, start: () => ({}), ${update}`));
  await crouching.page.keyboard.down('ControlLeft'); await crouching.page.keyboard.down('KeyG'); await crouching.ticks(2);
  expect(await crouching.state()).toEqual({ held: ['crouch'] });
  const other = await opened(await game(`controls: { crouch: ['KeyC'] }, start: () => ({}), ${update}`));
  await other.page.keyboard.down('ControlLeft'); await other.page.keyboard.down('KeyC'); await other.ticks(2);
  expect(await other.state()).toEqual({ held: [] });
  await crouching.context.close(); await other.context.close();
});

test('the way to aim stays when its stick is let go, whatever the other thumb does', async () => {
  const source = 'start: () => ({}), update(s, g) { s.x = g.move.x; s.aim = g.aim(); }';
  const { page, state, ticks, context } = await opened(await game(source), { viewport: { width: 640, height: 360 }, hasTouch: true });
  const faces = facesOf(gameOf({ default: { start() {}, update() {}, draw() {} } }), new Set(['g.move', 'g.aim']), 640, 360), [move, aim] = ['g.move', 'g.aim'].map(name => faces.find(face => face.name === name));
  const devtools = await context.newCDPSession(page), touch = (type, ...points) => devtools.send('Input.dispatchTouchEvent', { type, touchPoints: points.map(([id, { x, y }, by = 0]) => ({ id, x: x + by, y })) });
  await page.touchscreen.tap(320, 60);
  await page.waitForFunction(() => [...document.querySelectorAll('div')].filter(face => face.style.display === 'grid').length >= 2);
  await touch('touchStart', [1, aim, 30]); await ticks(2);
  await touch('touchStart', [1, aim, 30], [2, move, -30]); await ticks(2);
  expect((await state()).aim).toEqual({ x: 1, y: 0, on: true });
  await touch('touchEnd', [1, aim, 30]);
  await touch('touchMove', [2, move, -40]); await ticks(2);
  const { x, aim: way } = await state();
  expect(x).toBeCloseTo(-40 / 60);
  expect(way).toEqual({ x: 1, y: 0, on: false });
  await context.close();
});

test('a view does not turn for what the mouse did while the game was paused', async () => {
  // Dragged, since not every browser without a window can lock its mouse.
  const html = await game("mouse: 'look', start: () => ({ far: 0 }), update(s, g) { s.far += Math.abs(g.look.x); }");
  const { page, state, ticks, context } = await opened(html.replace('<body>', '<body><script>Element.prototype.requestPointerLock = () => {};</script>'));
  await page.mouse.move(100, 100); await page.mouse.down(); await page.mouse.move(120, 100); await ticks(2);
  expect(await state()).toEqual({ far: 20 });
  await page.keyboard.press('KeyP');
  await page.mouse.move(300, 100); await page.mouse.move(20, 100);
  await page.keyboard.press('KeyG'); await page.mouse.move(25, 100); await page.mouse.move(28, 100); await ticks(2);
  expect(await state()).toEqual({ far: 23 });
  await context.close();
});

test('a drawing may keep its transform and put it back', async () => {
  const { page, context } = await opened(await game(`start: () => ({}), update() {},
    draw(ctx) { const kept = ctx.getTransform(); ctx.translate(50, 0); ctx.setTransform(kept); ctx.fillStyle = '#f00'; ctx.fillRect(10, 10, 10, 10); }`));
  const red = (x, y) => page.evaluate(([x, y]) => document.querySelector('canvas').getContext('2d').getImageData(x, y, 1, 1).data[0], [x, y]);
  expect([await red(30, 30), await red(50, 50)]).toEqual([255, 0]);
  await context.close();
});

test('what a game saved is there after the page is closed at once', async () => {
  const html = await game("start: g => ({ had: g.saved.best ?? 0 }), update(s, g) { if (g.pressed('a')) g.saved.best = 7; s.best = g.saved.best; }"), { page, state, context } = await opened(html);
  await page.evaluate(() => { const seen = exactGame.step; exactGame.step = function (...given) { seen.apply(this, given); if (this.state.best && !window.left) { window.left = true; location.reload(); } }; });
  await page.keyboard.press('Space');
  await page.waitForFunction(() => window.exactGame?.state.had === 7);
  expect((await state()).had).toBe(7);
  await context.close();
});

test('a stage that fails with two pictures waiting leaves one picture by hand, and a pixel score that is wiped each frame', async () => {
  const entry = written('stand.js', `
    import { open } from ${JSON.stringify(join(HERE, 'page.mjs'))}; import { gameOf } from ${JSON.stringify(join(HERE, 'runtime.mjs'))}; import { stand } from ${JSON.stringify(join(HERE, 'stand.mjs'))};
    Object.defineProperty(navigator, 'gpu', { value: { requestAdapter: async () => ({}) } });
    window.asked = 0;
    const failing = { show: () => { window.asked++; return new Promise((_, fail) => { const wait = () => window.asked < 2 ? setTimeout(wait) : fail(Error('the stage is gone')); wait(); }); } };
    const packed = ${JSON.stringify(Buffer.from(Bun.gzipSync(stockBytes)).toString('base64'))};
    window.exactGame = open(gameOf({ default: { size: [160, 90], pixelated: true, start: () => ({ x: 0 }), update(s) { s.x = Math.min(100, s.x + 1); }, scene(w) { w.box({ size: 3, color: '#f00' }); }, draw(ctx, s) { ctx.fillStyle = '#0f0'; ctx.fillRect(s.x, 0, 10, 10); } } }),
      { stand: (canvas, shapes) => stand(canvas, shapes, { open: async () => failing, worker: '', wasm: packed, stock: packed }) });`);
  const built = await Bun.build({ entrypoints: [entry], target: 'browser', format: 'iife' });
  const { page, ticks, errors, context } = await opened(`<!doctype html><body><script>${await built.outputs[0].text()}</script></body>`);
  await page.waitForFunction(() => exactGame.state.x === 100); await ticks(10);
  expect(await page.evaluate(() => {
    const [behind, over] = document.querySelectorAll('canvas'), seen = canvas => canvas.getContext('2d').getImageData(canvas.width / 2, canvas.height / 2, 1, 1).data;
    return { asked: window.asked, canvases: document.querySelectorAll('canvas').length, stopped: !!document.querySelector('pre'), box: seen(behind)[0] > seen(behind)[1] * 2, trail: over.getContext('2d').getImageData(10, 4, 1, 1).data[3], score: over.getContext('2d').getImageData(210, 4, 1, 1).data[3] };
  })).toEqual({ asked: 2, canvases: 2, stopped: false, box: true, trail: 0, score: 255 });
  expect(errors).toEqual([]);
  await context.close();
});
