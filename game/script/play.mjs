// Plays a script game with no window: a check that finds what is wrong, and a drive that shows what happens.
import { mkdirSync, writeFileSync } from 'node:fs';
import { join, resolve } from 'node:path';
import { serialize } from 'node:v8';
import { flat, layer, lend, painted, phones, sheet, watched } from './canvas.mjs';
import { render, stockOf } from './raster.mjs';
import { chance, GameError, gameOf, isCode, Play, unplain } from './runtime.mjs';
import { Scene, shapesOf } from './scene.mjs';
import { staged } from './ship.mjs';
import { humOf, soundOf, tuneOf } from './sound.mjs';
import { facesOf } from './touch.mjs';

const refuse = (what, fix) => { throw new GameError(`${what}; fix: ${fix}`); };
const same = (a, b) => serialize(a).equals(serialize(b));

/** Loads the game's file, saying where a mistake in it is. */
export async function load(file) {
  lend(refuse);
  return gameOf(await import(file));
}

/** A running game with a canvas, counts of what it sounded, and the mistakes `found` in what it draws. */
function opened(game, seed, found, size = game.size) {
  const [width, height] = size, canvas = layer(width, height), ctx = canvas.getContext('2d'), sounds = new Map();
  const play = new Play(game, { seed, size, layer, sound: (name, options) => { soundOf(name, options); const key = typeof name === 'string' ? name : 'described'; sounds.set(key, (sounds.get(key) ?? 0) + 1); }, hum: (name, options) => { humOf(options); sounds.set(`hum ${name}`, (sounds.get(`hum ${name}`) ?? 0) + 1); }, music: tune => { if (tune) { tuneOf(tune); sounds.set('music', 1); } } });
  const watch = watched(ctx, width, height, found, () => `, at tick ${play.tick}`), pen = layer(1, 1).getContext('2d'), own = game.scene && shapesOf(game.shapes, pen), scene = game.scene && new Scene(own, pen), stock = game.scene && stockOf(staged('stock.bin'), own);
  const draw = () => {
    watch.frame(); ctx.setTransform(1, 0, 0, 1, 0, 0);
    if (scene) { play.pose(scene); ctx.clearRect(0, 0, width, height); }
    play.draw(ctx);
  };
  const shot = label => {
    draw();
    const kept = layer(width, height), pen = kept.getContext('2d');
    let seen;
    if (scene) { const w = Math.min(640, width), h = Math.round(height * w / width), picture = render(scene, stock, w, h); pen.drawImage(painted(picture.bytes, w, h), 0, 0, width, height); seen = picture.seen; }
    pen.drawImage(canvas, 0, 0);
    return { canvas: kept, label, seen };
  };
  /** The state now, on a phone held each way, with the sticks and buttons fingers get. */
  const phone = () => phones([[844, 390], [390, 844]].map(([wide, high]) => {
    const { size: kept, using } = play, size = play.size = game.portrait && high > wide ? game.portrait : game.size, box = layer(...size), pen = box.getContext('2d'), room = Math.min(wide / size[0], high / size[1]);
    play.using = 'touch';
    if (scene) play.pose(scene);
    play.draw(pen);
    Object.assign(play, { size: kept, using });
    const behind = scene && layer(wide, high);
    if (behind) behind.getContext('2d').drawImage(painted(render(scene, stock, wide / 2, high / 2, high / (size[1] * room)).bytes, wide / 2, high / 2), 0, 0, wide, high);
    return { wide, high, box, room, behind, faces: facesOf(game, play.fingers, wide, high) };
  }), game.background);
  return { play, draw, shot, phone, sounds, watch, scene };
}

/** The first place two states part, as `s.player.x: 3 or 4`. */
function parting(a, b, path = 's') {
  if (Object.is(a, b)) return undefined;
  if (typeof a !== 'object' || typeof b !== 'object' || !a || !b) return `${path}: ${JSON.stringify(a)} or ${JSON.stringify(b)}`;
  if (Array.isArray(a) && a.length !== b.length) return `${path}.length: ${a.length} or ${b.length}`;
  for (const key of new Set([...Object.keys(a), ...Object.keys(b)])) { const found = parting(a[key], b[key], Array.isArray(a) ? `${path}[${key}]` : `${path}.${key}`); if (found) return found; }
  return undefined;
}

/** A state in one line: long lists by their length, numbers to two places. */
export function brief(value, depth = 0) {
  if (typeof value === 'number') return String(Math.round(value * 100) / 100);
  if (Array.isArray(value)) return value.length > 4 || (depth > 1 && !value.every(Number.isFinite)) ? `[${value.length}]` : `[${value.map(item => brief(item, depth + 1)).join(', ')}]`;
  if (value instanceof Map || value instanceof Set) return `${value.constructor.name}(${value.size})`;
  if (ArrayBuffer.isView(value)) return `${value.constructor.name}(${value.length})`;
  if (value && typeof value === 'object') return depth > 2 ? '{…}' : `{ ${Object.entries(value).map(([key, item]) => `${key}: ${brief(item, depth + 1)}`).join(', ')} }`;
  return JSON.stringify(value) ?? 'undefined';
}

const codesOf = (game, names) => new Set(names.map(name => Object.hasOwn(game.controls, name) ? game.controls[name][0] : name));

/** What a busy player does at each tick of a run: holds a few controls a while, then others, and taps. */
function busy(game, ticks) {
  const roll = chance(7), names = Object.keys(game.controls), [width, height] = game.size, plan = [];
  let held = [], left = 0, pointer = { x: width / 2, y: height / 2, down: false };
  for (let tick = 0; tick < ticks; tick++) {
    if (left-- <= 0) {
      left = Math.floor(roll(4, 40));
      held = names.filter(name => roll() < (name === 'right' ? 0.5 : name === 'start' ? 0.12 : 0.28));
      if (held.includes('left') && held.includes('right')) held = held.filter(name => name !== 'left');
      pointer = { x: roll(width), y: roll(height), down: roll() < 0.4 };
    }
    plan.push({ held, input: { codes: codesOf(game, held), stick: null, look: { x: Math.round(roll(-9, 9)), y: Math.round(roll(-3, 3)) }, pointer: { ...pointer, down: pointer.down && left > 2 } } });
  }
  return plan;
}

/** Plays forty seconds and reports what is wrong, with a picture of six moments. */
export async function check(dir, file) {
  const game = await load(file), problems = [], notes = [], ticks = 2400;
  const { play, draw, shot, phone, sounds, watch, scene } = opened(game, 1), plan = busy(game, ticks), shots = [], kept = [];
  const plain = () => { const found = unplain(play.state); if (found) refuse(`${found[0]} is ${found[1]} at tick ${play.tick}`, /NaN|Infinity/.test(found[1]) ? 'find the arithmetic that made it' : 'keep s plain: objects, arrays, numbers, strings and booleans, with functions outside it'); };
  plain();
  shots.push(shot('tick 0'));
  if (scene && !shots[0].seen) problems.push(`the first picture shows none of the scene's ${scene.count} objects: point w.camera({ at, look }) at them`);
  if (flat(shots[0].canvas)) problems.push('the first frame is one flat colour: draw() showed nothing');
  const opening = play.save();
  let spent = 0;
  const each = Math.floor(ticks / 5);
  plan.forEach(({ held, input }, i) => {
    if (i % 200 === 100) kept.push([i, play.save()]);
    const from = performance.now(); play.step(input); spent += performance.now() - from;
    if (i % 15 === 0) {
      plain();
      const before = serialize(play.state); draw();
      if (!before.equals(serialize(play.state)) && !problems.some(text => text.startsWith('draw()'))) problems.push(`draw() changes the state (${parting(structuredClone(play.state), structuredClone(play.save().state)) ?? 's'}): change s only in update()`);
    }
    if ((i + 1) % each === 0) shots.push(shot(`tick ${i + 1}  ${held.join('+') || 'nothing held'}`));
  });
  const ended = play.save();

  // The same run again must end the same, from its start and from its middle.
  for (const [from, state] of [[0, opening], kept[Math.floor(kept.length / 2)]]) {
    play.load(state);
    for (const { input } of plan.slice(from)) play.step(input);
    if (!same(play.save().state, ended.state)) { problems.push(`the same play from tick ${from} ended differently (${parting(ended.state, play.save().state)}): something outside s changes. Keep every changing thing in s, and take chance from g.random or Math.random and time from g.time`); break; }
  }

  // Each control the game reads should change something, alone or on the move, somewhere in the run. A direction is judged
  // alone: beside another it only makes the other slower.
  const moves = play.asked.has('g.move') ? ['left', 'right', 'up', 'down'] : [], asked = [...new Set([...play.asked, ...moves])].filter(name => Object.hasOwn(game.controls, name));
  const ways = ['', 'up', 'right'].filter(name => !name || asked.includes(name)), moments = [[0, opening], ...kept], rests = new Map();
  const branch = (state, names) => { play.load(state); const input = { codes: codesOf(game, names.filter(Boolean)), stick: null, pointer: null }; for (let i = 0; i < 24; i++) play.step(input); return play.save().state; };
  const without = (at, way) => { const key = `${at} ${way}`; if (!rests.has(key)) rests.set(key, branch(moments[at][1], [way])); return rests.get(key); };
  const idle = asked.filter(name => !ways.some(way => (!way || !moves.includes(name)) && moments.some(([, state], at) => !same(without(at, way), branch(state, [way, name])))));
  // A game may read one way of a stick, or use a control on a screen this run never showed.
  const still = moves.every(name => idle.includes(name)) ? [] : moves.filter(name => !play.asked.has(name));
  for (const name of idle) if (name !== 'start' && !still.includes(name)) notes.push(`control "${name}" changed nothing, alone or on the move, at ${moments.length} moments of the run; if it needs something first, show that it works with ./game play`);
  for (const name of game.named) if (!asked.includes(name)) notes.push(`controls names "${name}", and nothing asked for it in this run; if a later part of the game reads it, show that it works with ./game play`);
  for (const text of watch.found.values()) problems.push(text);
  const tick = spent / ticks;
  if (tick > 4) problems.push(`a tick takes ${tick.toFixed(1)} ms of its 16.7`);
  if (scene) notes.push(`scene ${scene.count} objects${scene.moving.count > 1500 ? `, ${scene.moving.count} of them sent with every picture: put what stands still in w.fixed('name', version, () => { … })` : ''}`);
  if (!sounds.size) notes.push(`silent: g.sound('jump') and g.music({ … }) are ready to use`);
  mkdirSync(join(dir, 'shots'), { recursive: true });
  writeFileSync(join(dir, 'shots/check.png'), sheet(shots).toBuffer('image/png'));
  play.load(kept[Math.floor(kept.length / 2)][1]);
  writeFileSync(join(dir, 'shots/phone.png'), phone().toBuffer('image/png'));
  return { problems, notes, ticks, tick, controls: asked.filter(name => !idle.includes(name)), pointer: undefined, sounds: Object.fromEntries(sounds), state: brief(ended.state), title: game.title ?? 'Game', scene: !!scene };
}

/** What plays a game in place of a person. A drive's steps and a play file's calls are these. */
class Player {
  constructor(game, seed) { this.game = game; this.shots = []; this.lines = []; this.found = new Map(); this.failed = false; this.again(seed); }

  /** Begins again with another seed, which decides what `g.random` gives, in the `portrait` size if asked. */
  again(seed = 1, { portrait = false } = {}) { Object.assign(this, { run: opened(this.game, seed, this.found, portrait ? this.game.portrait : undefined), pointer: null }); }
  get s() { return this.run.play.state; }
  get g() { return this.run.play.g; }
  get tick() { return this.run.play.tick; }

  /** Holds controls, as 'right+jump', for a number of ticks. `look` turns the view on the first, `move` and `aim` are the sticks, and `pointer` is `{ x, y, down }`. */
  hold(names = '', ticks = 1, { look, move, aim, pointer = this.pointer } = {}) {
    const codes = codesOf(this.game, named(this.game, names));
    this.pointer = pointer;
    for (let i = 0; i < ticks; i++) {
      this.run.play.step({ codes, stick: move, aim, pointer, look: i ? undefined : look });
      if (this.tick % 60) continue;
      // Once a second, what a check looks for: this play may reach what its own never does.
      const wrong = unplain(this.s);
      if (wrong) refuse(`${wrong[0]} is ${wrong[1]} at tick ${this.tick}`, 'keep s plain, with a number in every sum');
      this.run.draw();
    }
  }
  /** Presses controls once, let go first where they were held. */
  press(names) { if ([...codesOf(this.game, named(this.game, names))].some(code => this.run.play.held.has(code))) this.hold(); this.hold(names, 4); this.hold(); }
  point(x, y) { this.hold('', 1, { pointer: { x, y, down: false } }); }
  tap(x, y) { this.hold('', 3, { pointer: { x, y, down: true } }); this.point(x, y); }

  /** Plays until `done(s, g)`, and says whether that came within `most` ticks. `play(s, g)` gives each tick's
   * controls, or `{ hold, move, aim, look, pointer }`; text holds the same ones throughout. */
  until(done, play, most = 3600) {
    const came = this.reach(done, play, most);
    if (!came) this.lines.push(`tick ${this.tick}  until stopped after ${most} ticks, not done`);
    return came;
  }
  /** `until`, with nothing said where it does not come. */
  reach(done, play = '', most = 3600) {
    for (let i = 0; i < most; i++) {
      if (done(this.s, this.g)) return true;
      const said = typeof play === 'function' ? play(this.s, this.g) : play;
      if (said && typeof said === 'object') this.hold(said.hold, 1, said); else this.hold(said || '');
    }
    return !!done(this.s, this.g);
  }

  print(...values) { this.lines.push(`tick ${this.tick}  ${values.map(value => typeof value === 'string' ? value : brief(value)).join(' ')}`); }
  expect(held, text = 'expected') {
    this.lines.push(`${held ? 'ok  ' : 'FAIL'}  tick ${this.tick}  ${text}`);
    if (!held) { this.failed = true; this.shot(`FAILED ${text}`); }
    return !!held;
  }
  shot(label = `tick ${this.tick}`) { this.shots.push(this.run.shot(label)); if (this.shots.length > 24) refuse('a play took more than 24 shots', 'keep the moments worth seeing'); }
}

const POINT = /^(-?[\d.]+),(-?[\d.]+)$/;
const pointOf = (step, tail, fix) => { const [, x, y] = POINT.exec(tail) ?? refuse(`"${step}" names no place`, fix); return { x: +x, y: +y }; };

/** Takes a drive's steps, `right 60; right+a 12; tap 200,90; until s.over; expect s.score > 0; shot`, to its first failure. */
function steps(player, text) {
  const judge = source => { try { return new Function('s', 'g', `return (${source})`)(player.s, player.g); } catch (error) { return refuse(`"${source}" ${error.message}`, 'write JavaScript that reads s, such as s.player.x > 100'); } };
  for (const step of text.split(/[;\n]/).map(step => step.trim()).filter(Boolean)) {
    if (player.failed) return;
    const [word, count] = step.split(/\s+/), tail = step.slice(word.length).trim();
    if (word === 'shot') player.shot(tail || undefined);
    else if (word === 'print') player.print(`${tail || 's'} = ${brief(tail ? judge(tail) : player.s)}`);
    else if (word === 'do') { try { new Function('s', 'g', tail)(player.s, player.g); } catch (error) { refuse(`"${step}" ${error.message}`, 'write JavaScript that changes s, such as do s.level = 3'); } }
    else if (word === 'expect') player.expect(judge(tail), tail);
    else if (word === 'until' || word === 'while') {
      const [, keys = '', source] = /^(?:\[([^\]]*)\]\s*)?(.*)$/.exec(tail), from = player.tick, came = player.reach(() => !!judge(source) === (word === 'until'), keys);
      player.expect(came, `${step}${came ? `, after ${player.tick - from} ticks` : ` had not happened 3,600 ticks after tick ${from}`}`);
    } else if (word === 'look') player.hold('', 1, { look: pointOf(step, tail, 'write look 200,0, in pixels the mouse moves') });
    else if (word === 'point' || word === 'tap') { const { x, y } = pointOf(step, tail, `write ${word} 200,90, in game pixels`); player[word](x, y); }
    else if (count === undefined) player.press(word);
    else player.hold(word, +count || refuse(`"${step}" has no count of ticks`, 'write right 60'));
  }
}

/** Runs a drive, or a play file: `export default player => { … }`. */
export async function drive(dir, file, text, seed = 1) {
  const player = new Player(await load(file), seed), [, name] = /([\w-]+)\.[mc]?[jt]s$/.exec(text) ?? [];
  if (name && !/[;\s]/.test(text)) {
    const play = (await import(resolve(dir, text))).default;
    if (typeof play !== 'function') refuse(`${text} has no default function`, 'write export default player => { player.hold(\'right\', 60); player.shot(); }');
    await play(player);
  } else steps(player, text);
  if (!player.shots.length) player.shot();
  mkdirSync(join(dir, 'shots'), { recursive: true });
  const picture = `shots/${name ?? 'play'}.png`;
  writeFileSync(join(dir, picture), (player.shots.length === 1 ? player.shots[0].canvas : sheet(player.shots)).toBuffer('image/png'));
  return { picture, lines: player.lines, problems: [...player.found.values()], failed: player.failed, tick: player.tick, state: brief(player.s), sounds: Object.fromEntries(player.run.sounds) };
}

function named(game, text) {
  const names = text.split('+').map(name => name.trim()).filter(name => name && name !== 'wait');
  for (const name of names) if (!Object.hasOwn(game.controls, name) && !isCode(name)) refuse(`a drive has no step "${name}"`, `hold a control (${Object.keys(game.controls).join(', ')}) as right 60 or right+a 12, or use wait, point, tap, look, until, expect, print, do or shot`);
  return names;
}
