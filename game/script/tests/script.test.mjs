// The script game's runtime, check and drive, each held to a game that breaks its rule.
import { afterAll, beforeAll, expect, test } from 'bun:test';
import { mkdirSync, mkdtempSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { check, drive } from '../play.mjs';
import { chance, gameOf, Play, unplain } from '../runtime.mjs';
import { make, stageSources } from '../new.mjs';
import { told } from '../tool.mjs';
import { facesOf } from '../touch.mjs';

let root, made = 0;
beforeAll(() => { root = mkdtempSync(join(tmpdir(), 'script-game-')); });
afterAll(() => rmSync(root, { recursive: true, force: true }));

/** A game in a folder of its own: a square the arrows move, with the parts a test replaces. */
const write = parts => {
  const dir = join(root, String(made++)), file = join(dir, 'game.js');
  mkdirSync(dir);
  const all = {
    start: '() => ({ x: 20 })',
    update: '(s, g) => { s.x += g.move.x; }',
    draw: "(ctx, s) => { ctx.fillStyle = '#fff'; ctx.fillRect(s.x, 20, 10, 10); }",
    ...parts,
  };
  writeFileSync(file, `${all.top ?? ''}\nexport default { size: [160, 90], ${Object.entries(all).filter(([name]) => name !== 'top').map(([name, text]) => `${name}: ${text}`).join(', ')} };\n`);
  return [dir, file];
};
const problems = async parts => (await check(...write(parts))).problems;

test('a sound game has no problems, and its controls are found to work', async () => {
  const said = await check(...write({}));
  expect(said.problems).toEqual([]);
  expect(said.controls.sort()).toEqual(['left', 'right']);
});

test.each([
  ['changes outside the state', { top: 'let n = 0;', update: '(s, g) => { n += 1; s.x += g.move.x + n % 7; }' }, /same play from tick 0 ended differently \(s\.x/],
  ['reads the clock', { update: '(s, g) => { s.x += g.move.x; s.at = performance.now(); }' }, /ended differently \(s\.at/],
  ['changes the state while drawing', { draw: "(ctx, s) => { s.x += 1; ctx.fillStyle = '#fff'; ctx.fillRect(s.x, 0, 9, 9); }" }, /draw\(\) changes the state/],
  ['shows nothing', { draw: '() => {}' }, /one flat colour/],
  ['cuts its text', { draw: "(ctx, s) => { ctx.fillStyle = '#fff'; ctx.font = '20px sans-serif'; ctx.fillText('a long line of words', 90, 40); }" }, /cut off at the right edge/],
  ['draws text over text', { draw: "(ctx, s) => { ctx.fillStyle = '#fff'; ctx.font = '20px sans-serif'; ctx.fillText('score', 10, 40); ctx.fillText('lives', 12, 42); }" }, /"lives" at 12,42 is drawn over "score", at tick 0/],
])('check finds a game that %s', async (_, parts, said) => {
  expect((await problems(parts)).join('\n')).toMatch(said);
});

test('a control that changes nothing is noted, and one that matters only on the move is not', async () => {
  const said = await check(...write({ controls: "{ jump: ['KeyJ'], run: ['KeyR'] }", update: "(s, g) => { s.x += g.move.x * (g.down('run') ? 2 : 1); g.down('jump'); }" }));
  expect(said.problems).toEqual([]);
  expect(said.notes.filter(note => note.startsWith('control'))).toEqual([expect.stringMatching(/^control "jump" changed nothing/)]);
});

test('a control this run never asked for is noted, since a later part may read it', async () => {
  const said = await check(...write({ controls: "{ throw: ['KeyT'] }", update: "(s, g) => { s.x += g.move.x; if (s.x > 1e6) g.down('throw'); }" }));
  expect(said.problems).toEqual([]);
  expect(said.notes).toContainEqual(expect.stringMatching(/^controls names "throw", and nothing asked for it in this run/));
});

test.each([
  ['NaN', { update: '(s, g) => { s.x += g.nothing; }' }, /s\.x is NaN at tick/],
  ['a class instance', { start: '() => ({ x: 0, at: new URL("http://a/") })' }, /s\.at is a URL instance/],
  ['an undeclared control', { update: "(s, g) => { g.down('jump'); }" }, /control "jump", which it does not declare; fix: add it/],
  ['a misspelled part', { updte: '() => {}' }, /no part named "updte"/],
  ['a sound with no loudness', { update: "(s, g) => { g.sound('hit', { volume: s.x / 0 * 0 }); }" }, /the sound "hit" has volume NaN; fix: give it a number/],
  ['a sound with a note that is none', { update: "(s, g) => { g.sound({ notes: ['C5', 'H5'] }); }" }, /"H5" is not a note/],
  ['a tune with no tempo', { update: "(s, g) => { g.music({ tempo: 0, lead: 'C4' }); }" }, /a tune has tempo 0/],
  ['a place on the last picture in update', { update: '(s, g) => { s.x = g.project([0, 0, 0]).x; }' }, /pass the camera too, as g\.project/],
  ['a document', { draw: '() => { document.body.append(1); }' }, /reads document\.body/],
])('check refuses %s', async (_, parts, said) => {
  await expect(check(...write(parts))).rejects.toThrow(said);
});

test('a new game refuses a name it cannot use and a folder that holds something', async () => {
  const [dir] = write({});
  await expect(make(join(dir, 'My Game'))).rejects.toThrow(/"My Game" cannot name a game; fix: name the folder in lowercase/);
  const full = join(dir, 'full'); mkdirSync(full); writeFileSync(join(full, 'mine.txt'), 'keep');
  await expect(make(full)).rejects.toThrow(/is not empty/);
});

test('update may ask where a place is through a camera it names', () => {
  const play = new Play(gameOf({ default: { size: [160, 90], start: () => ({}), update: (s, g) => { s.on = [0, 9].map(x => g.project([0, 0, 0], { at: [x, 0, 9], look: [x, 0, 0] }).x); }, draw() {} } }));
  play.step();
  expect(play.state.on[0]).toBeCloseTo(80);
  expect(play.state.on[1]).toBeLessThan(40);
});

test('dev serves a game that makes a path beside its export, and names the line of one that fails', async () => {
  const served = async parts => {
    const [dir] = write(parts), child = Bun.spawn(['bun', join(import.meta.dir, '../tool.mjs'), 'dev', '0', '--dir', dir], { stdout: 'pipe' });
    try {
      const { value } = await child.stdout.getReader().read();
      return await (await fetch(/http\S+/.exec(new TextDecoder().decode(value))[0])).text();
    } finally { child.kill(); await child.exited; }
  };
  const [sound, broken] = await Promise.all([served({ top: "const SHIP = new Path2D('M0 0L9 5Z');" }), served({ top: '\nnone.x = 1;' })]);
  expect(sound).toContain('exactGame');
  expect(broken).toMatch(/none is not defined[^]*game\.js:2:\d+\n    none\.x = 1;/);
});

test('the stage is old when a file it is built from is newer', () => {
  const root = join(import.meta.dir, '../../..'), named = stageSources(root);
  for (const name of ['game/3d/src/effects.rs', 'game/3d/src/patterns/squares.wgsl', 'game/web/build.mjs', 'game/script/stage/src/lib.rs', 'game/Cargo.lock']) expect(named).toContain(name);
  expect(named.filter(name => /\/dist\/|^game\/starter/.test(name))).toEqual([]);
});

test('an error names the line of the game it came from', async () => {
  const [dir, file] = write({ update: '(s) => { s.none.x = 1; }' });
  const error = await check(dir, file).catch(caught => caught);
  expect(told(error, dir)).toMatch(/at game\.js:2:\d+\n {4}export default/);
  const inside = join(dir, '.engine/tool.mjs');
  mkdirSync(join(dir, '.engine'), { recursive: true }); writeFileSync(inside, 'the engine');
  expect(told({ name: 'GameError', message: 'no', stack: `at add (${inside}:1:2)\nat scene (${join(dir, 'game.js')}:1:2)` }, dir)).toMatch(/^refused: no\n {2}at game\.js:1:2\n/);
});

test('a drive holds, waits, looks, sets and judges', async () => {
  const parts = { mouse: "'look'", start: '() => ({ x: 20, turn: 0, taps: 0 })', update: '(s, g) => { s.x += g.move.x; s.turn += g.look.x; s.taps += Number(g.pointer.pressed); }' };
  const said = await drive(...write(parts), 'right 30; expect s.x === 50; until [left] s.x < 45; look 12,0; tap 5,5; do s.x = 7; expect s.x === 7 && s.turn === 12 && s.taps === 1');
  expect(said.failed).toBe(false);
  expect(said.lines).toHaveLength(3);
  expect((await drive(...write(parts), 'right 5; expect s.x > 99; right 5')).lines).toEqual(['FAIL  tick 5  s.x > 99']);
  await expect(drive(...write(parts), 'rihgt 30')).rejects.toThrow(/no step "rihgt"; fix: hold a control/);
});

test('a play file is a player: it reads the state, chooses each tick, and tries other seeds', async () => {
  const [dir, file] = write({ start: '(g) => ({ x: 20, goal: 40 + Math.floor(g.random(30)) })' });
  writeFileSync(join(dir, 'win.js'), `export default player => {
    const goals = [1, 2].map(seed => { player.again(seed); player.expect(player.until(s => s.x === s.goal, s => s.x < s.goal ? 'right' : 'left'), 'reached the goal'); return player.s.goal; });
    player.print('two goals', new Set(goals).size);
    player.again(1); player.hold('wait', 9); player.expect(player.s.x === 20 && player.tick === 9, 'waited');
    player.expect(player.until(s => s.x > 999, 'left', 50), 'far right');
  };`);
  const said = await drive(dir, file, 'win.js');
  expect(said.picture).toBe('shots/win.png');
  expect(said.lines.map(line => line.replace(/tick \d+ {2}/, ''))).toEqual(['ok    reached the goal', 'ok    reached the goal', 'two goals 2', 'ok    waited', 'until stopped after 50 ticks, not done', 'FAIL  far right']);
  expect(said.failed).toBe(true);
});

test('one seed gives one run, a saved run goes on as it would have, and drawing moves neither', () => {
  const game = gameOf({ default: { start: () => ({ n: 0 }), update: (s, g) => { s.n = s.n * 31 % 1e6 + Math.random() + g.random(5); }, draw: () => { Math.random(); } } });
  const play = seed => new Play(game, { seed }), run = (made, ticks) => { for (let i = 0; i < ticks; i++) made.step(); return made.state.n; };
  const straight = run(play(3), 40), halved = play(3), resumed = play(9);
  run(halved, 20);
  halved.draw({ save() {}, restore() {}, fillRect() {} });
  resumed.load(halved.save());
  expect(run(resumed, 20)).toBe(straight);
  expect(run(play(4), 40)).not.toBe(straight);
});

test('chance is even, bounded and restored by its state', () => {
  const roll = chance(1), said = Array.from({ length: 4000 }, () => roll(2, 6));
  expect(Math.min(...said)).toBeGreaterThanOrEqual(2);
  expect(Math.max(...said)).toBeLessThan(6);
  expect(said.reduce((a, b) => a + b) / said.length).toBeCloseTo(4, 1);
  const at = roll.state, next = roll();
  roll.state = at;
  expect(roll()).toBe(next);
});

test('unplain finds what a save could not keep', () => {
  expect(unplain({ a: [1, { b: 2 }], c: new Map([['k', 1]]), d: new Float32Array(2) })).toBeUndefined();
  expect(unplain({ a: [1, { b: NaN }] })).toEqual(['s.a[1].b', 'NaN']);
  expect(unplain({ go() {} })).toEqual(['s.go', 'a function']);
});

test('a play file finds the mistakes of the moments it reaches', async () => {
  const parts = { update: '(s, g) => { s.x += g.move.x; if (g.pressed("KeyR")) s.far = true; if (s.x > 200) s.x = NaN; }', draw: `(ctx, s) => { ctx.fillStyle = '#fff'; ctx.fillText(s.far ? 'far far far far far far' : 'near', 90, 20); }` };
  expect((await drive(...write(parts), 'right 70')).problems).toEqual([]);
  expect((await drive(...write(parts), 'KeyR; right 70')).problems).toEqual([expect.stringContaining('is cut off at the right edge')]);
  await expect(drive(...write(parts), 'right 240')).rejects.toThrow(/s\.x is NaN at tick 240/);
});

test('press lets a held control go first, so it is a new press', async () => {
  const [dir, file] = write({ start: '() => ({ x: 0, jumps: 0 })', update: '(s, g) => { s.x += 1; s.jumps += Number(g.pressed("a")); }' });
  writeFileSync(join(dir, 'twice.js'), "export default player => { player.until(s => s.x > 9, 'a'); player.press('a'); player.expect(player.s.jumps === 2, 'two jumps'); };");
  expect((await drive(dir, file, 'twice.js')).failed).toBe(false);
});

test('the way to aim is the last thing that aimed: the pointer, or a stick, which keeps its way when let go', () => {
  const play = new Play(gameOf({ default: { size: [160, 90], start: () => ({}), update: (s, g) => { s.aim = g.aim({ x: 80, y: 45 }); }, draw() {} } })), step = input => { play.step({ codes: new Set(), ...input }); return play.state.aim; };
  expect(step({ pointer: { x: 80, y: 85, down: true } })).toEqual({ x: 0, y: 1, on: true });
  expect(step({ aim: { x: -0.5, y: 0 } })).toEqual({ x: -1, y: 0, on: true });
  const kept = play.save();
  expect(step({})).toEqual({ x: -1, y: 0, on: false });
  expect(step({ pointer: { x: 90, y: 45, down: false } })).toEqual({ x: 1, y: 0, on: false });
  play.load(kept);
  expect(step({})).toEqual({ x: -1, y: 0, on: false });
});

test('fingers get one button for each thing a game reads, or the ones it chooses', () => {
  const game = parts => gameOf({ default: { controls: { jump: ['Space'] }, start: () => ({}), update() {}, draw() {}, ...parts } }), names = (made, ...asked) => facesOf(made, new Set(asked), 844, 390).map(({ name, label }) => label ? `${name}: ${label}` : name);
  expect(names(game(), 'g.move', 'a', 'jump', 'b')).toEqual(['g.move', 'jump: jump', 'b: b', 'g.pause: II']);
  expect(names(game({ touch: { b: 'Dash' } }), 'left', 'jump', 'b')).toEqual(['g.move', 'b: Dash', 'g.pause: II']);
  const placed = facesOf(game(), new Set(['g.move', 'g.aim', 'jump', 'b']), 844, 390);
  for (const a of placed) for (const b of placed) if (a !== b) expect(Math.hypot(a.x - b.x, a.y - b.y)).toBeGreaterThanOrEqual((a.size + b.size) / 2);
  expect(names(game({ controls: { aim: ['KeyQ'] } }), 'aim')).toEqual(['aim: aim', 'g.pause: II']);
  expect(() => game({ touch: { fly: 'Fly' } })).toThrow(/touch has the button fly/);
});

test('a window taller than it is wide shows the portrait size', () => {
  const made = gameOf({ default: { size: [160, 90], portrait: [90, 160], start: () => ({}), update() {}, draw() {} } }), play = new Play(made, { size: made.portrait });
  expect([play.g.width, play.g.height]).toEqual([90, 160]);
  expect(() => gameOf({ default: { portrait: [90], start: () => ({}), update() {}, draw() {} } })).toThrow(/portrait is \[90\]/);
});

test('a hum is counted by its name, and refused where it is no number', async () => {
  const humming = from => write({ update: `(s, g) => { s.x += g.move.x; g.hum('engine', { from: ${from} }); }` });
  expect((await drive(...humming(90), 'right 5')).sounds).toEqual({ 'hum engine': 5 });
  await expect(drive(...humming('s.nothing * 2'), 'right 5')).rejects.toThrow(/a hum has from NaN/);
});

test('a play file may play in the portrait size, and a game knows what the player holds', async () => {
  const [dir, file] = write({ portrait: '[90, 160]', start: '(g) => ({ x: 20, tall: g.height, using: g.using })', update: '(s, g) => { s.using = g.using; }' });
  writeFileSync(join(dir, 'tall.js'), "export default player => { player.hold(); player.print(player.s.tall, player.s.using); player.again(1, { portrait: true }); player.print(player.s.tall); };");
  expect((await drive(dir, file, 'tall.js')).lines).toEqual(['tick 1  90 keys', 'tick 0  160']);
});
