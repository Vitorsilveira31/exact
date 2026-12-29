// A script game's rules: plain state, fixed ticks, seeded chance. It touches no page and no
// file, so the page and the headless player run the same code.

import { collide } from './solid.mjs';
import { GameError, projected, rayOf, spun, viewOf } from './view.mjs';

export { GameError };

export const RATE = 60;
/** What a game answers to when it names no `controls`. A name it declares is added, or replaces one here. */
export const CONTROLS = {
  left: ['ArrowLeft', 'KeyA', 'pad:left'],
  right: ['ArrowRight', 'KeyD', 'pad:right'],
  up: ['ArrowUp', 'KeyW', 'pad:up'],
  down: ['ArrowDown', 'KeyS', 'pad:down'],
  a: ['Space', 'KeyZ', 'pad:0'],
  b: ['KeyX', 'ShiftLeft', 'pad:1'],
  start: ['Enter', 'pad:9'],
};
const CODE = /^(Key[A-Z]|Digit\d|Arrow(Left|Right|Up|Down)|Space|Enter|Escape|Tab|Backspace|(Shift|Control|Alt)(Left|Right)|Minus|Equal|Comma|Period|Slash|Backquote|Bracket(Left|Right)|pad:\w+|mouse:[012]|wheel:(up|down))$/;
const KNOWN = ['title', 'size', 'pixelated', 'background', 'controls', 'start', 'update', 'draw', 'scene', 'shapes', 'mouse', 'cursor', 'touch', 'portrait'];

/** Whether a name is a key's own, as `KeyP`. */
export const isCode = name => CODE.test(name);
const refuse = (what, fix) => { throw new GameError(`${what}; fix: ${fix}`); };

/** Numbers in [0, 1) from a seed, or in [low, high) given one or two bounds. */
export function chance(seed) {
  let state = seed >>> 0;
  const next = () => {
    state = (state + 0x6d2b79f5) >>> 0;
    let bits = Math.imul(state ^ (state >>> 15), state | 1);
    bits ^= bits + Math.imul(bits ^ (bits >>> 7), bits | 61);
    return ((bits ^ (bits >>> 14)) >>> 0) / 4294967296;
  };
  const random = (low, high) => low === undefined ? next() : high === undefined ? next() * low : low + next() * (high - low);
  return Object.defineProperty(random, 'state', { get: () => state, set: value => { state = value; } });
}

/** The game a module exports, checked: a misspelled or missing part is refused by name. */
export function gameOf(module) {
  const game = module?.default;
  if (!game || typeof game !== 'object') refuse('game.js has no default export', 'export default { start(g) {…}, update(s, g) {…}, draw(ctx, s, g) {…} }');
  for (const name of Object.keys(game)) if (!KNOWN.includes(name)) refuse(`a game has no part named "${name}"`, `use ${KNOWN.join(', ')}; keep helpers outside the exported object`);
  for (const name of ['start', 'update']) if (typeof game[name] !== 'function') refuse(`the game has no ${name}()`, `add ${name}${name === 'start' ? '(g) { return { …the first state } }' : '(s, g) { … }'}`);
  if (typeof game.draw !== 'function' && typeof game.scene !== 'function') refuse('the game draws nothing', 'add draw(ctx, s, g) { … }, or scene(w, s, g) { … } for 3D');
  if (![undefined, 'look'].includes(game.mouse)) refuse(`mouse is ${JSON.stringify(game.mouse)}`, "write mouse: 'look' to turn a view with g.look, or leave it out");
  const size = game.size ?? [640, 360];
  for (const [name, box] of [['size', size], ['portrait', game.portrait ?? size]]) if (!Array.isArray(box) || box.length !== 2 || !box.every(n => Number.isInteger(n) && n >= 16 && n <= 4096)) refuse(`${name} is ${JSON.stringify(box)}`, `give whole numbers of game pixels, such as ${name}: ${name === 'size' ? '[640, 360]' : '[360, 640]'}`);
  const controls = { ...CONTROLS, ...game.controls };
  for (const [name, codes] of Object.entries(controls)) for (const code of [codes].flat()) if (!CODE.test(code)) refuse(`control "${name}" has the key "${code}"`, "name keys by KeyboardEvent.code, such as 'KeyX', 'Space' or 'ArrowUp'");
  for (const [name, label] of Object.entries(game.touch ?? {})) if (!Object.hasOwn(controls, name) || typeof label !== 'string') refuse(`touch has the button ${name}: ${JSON.stringify(label)}`, `name a control and what its button says, as touch: { a: 'Jump' }; the controls are ${Object.keys(controls).join(', ')}`);
  return { ...game, size, controls: Object.fromEntries(Object.entries(controls).map(([name, codes]) => [name, [codes].flat()])), named: Object.keys(game.controls ?? {}) };
}

/** Where a value is not plain data, as `[path, what]`; undefined where all of it is. */
export function unplain(value, path = 's', seen = new Set()) {
  if (typeof value === 'number') return Number.isFinite(value) ? undefined : [path, String(value)];
  if (typeof value === 'function') return [path, 'a function'];
  if (typeof value === 'symbol') return [path, 'a symbol'];
  if (value === null || typeof value !== 'object' || seen.has(value)) return undefined;
  seen.add(value);
  if (ArrayBuffer.isView(value)) return undefined;
  if (value instanceof Map || value instanceof Set) {
    for (const [key, item] of value.entries()) { const found = unplain(item, `${path}.get(${JSON.stringify(key)})`, seen); if (found) return found; }
    return undefined;
  }
  const made = Object.getPrototypeOf(value);
  if (!Array.isArray(value) && made !== null && Object.getPrototypeOf(made) !== null) return [path, `a ${value.constructor?.name || 'class'} instance`];
  for (const key of Object.keys(value)) {
    const found = unplain(value[key], Array.isArray(value) ? `${path}[${key}]` : `${path}.${key}`, seen);
    if (found) return found;
  }
  return undefined;
}

const NONE = Object.freeze({ codes: new Set(), stick: null, pointer: null });
const shorter = ({ x, y }, most = Math.max(1, Math.hypot(x, y))) => ({ x: x / most, y: y / most });
const STILL = Object.freeze({ x: 0, y: 0 });

/** One running game. `step` takes what is held now; everything a tick reads comes from it, the state and the seed. */
export class Play {
  constructor(game, { seed = 1, saved = {}, size = game.size, layer, sound = () => {}, hum = () => {}, music = () => {} } = {}) {
    this.game = game;
    this.size = size;
    this.seed = seed;
    this.saved = saved;
    this.sound = sound;
    this.hum = hum;
    this.music = music;
    this.asked = new Set(); // Controls by name, and `g.move`, `g.aim` and `g.look`.
    this.held = new Set();
    this.using = 'keys';
    this.before = new Set();
    this.pointer = { x: 0, y: 0, down: false, pressed: false, released: false };
    this.move = { x: 0, y: 0 };
    this.look = STILL;
    this.aim = { way: null, on: false };
    this.view = viewOf();
    this.random = chance(seed);
    this.g = this.#given(layer);
    this.restart();
  }

  #given(layer) {
    const play = this, layers = new Map();
    const has = (set, name) => {
      if (name === 'start') play.started = play.tick;
      if (Object.hasOwn(play.game.controls, name)) { play.asked.add(name); return play.game.controls[name].some(code => set.has(code)); }
      if (!CODE.test(name)) refuse(`the game asks for the control "${name}", which it does not declare`, `add it, as controls: { ${/^\w+$/.test(name) ? name : 'jump'}: ['Space'] }; it has ${Object.keys(play.game.controls).join(', ')}`);
      play.asked.add(name);
      return set.has(name);
    };
    return {
      dt: 1 / RATE,
      get width() { return play.size[0]; },
      get height() { return play.size[1]; },
      get using() { return play.using; },
      get tick() { return play.tick; },
      get time() { return play.tick / RATE; },
      get pointer() { return play.pointer; },
      get move() { play.asked.add('g.move'); return play.move; },
      get look() { play.asked.add('g.look'); return play.look; },
      aim: (from = { x: play.size[0] / 2, y: play.size[1] / 2 }) => {
        play.asked.add('g.aim');
        const { way, on } = play.aim, x = play.pointer.x - from.x, y = play.pointer.y - from.y, far = Math.hypot(x, y);
        return way ? { ...way, on } : { x: far ? x / far : 1, y: far ? y / far : 0, on: play.pointer.down };
      },
      get saved() { return play.saved; },
      project: (place, camera) => {
        if (!camera && play.deciding) refuse('update() asks g.project for a place on the last picture, and a run played again draws none', 'pass the camera too, as g.project([x, y, z], { at, look, fov }) with what scene() gives w.camera');
        return projected(camera ? viewOf(camera) : play.view, place, ...play.size);
      },
      ray: (camera, at = play.pointer) => rayOf(viewOf(camera), at, ...play.size),
      ground: (camera, high = 0, at = play.pointer) => {
        const view = viewOf(camera), way = rayOf(view, at, ...play.size), far = (high - view.at[1]) / way[1];
        return far > 0 && Number.isFinite(far) ? view.at.map((n, i) => n + way[i] * far) : null;
      },
      down: name => has(play.held, name),
      pressed: name => has(play.held, name) && !has(play.before, name),
      released: name => !has(play.held, name) && has(play.before, name),
      random: (low, high) => play.random(low, high),
      sound: (name, options) => play.sound(name, options),
      hum: (name, sound) => play.hum(name, sound),
      music: tune => play.music(tune),
      collide, spin: spun,
      restart: () => { play.restarting = true; },
      layer: (key, w, h, paint) => {
        const name = `${key}:${w}x${h}`;
        if (!layers.has(name)) { const canvas = layer(Math.ceil(w), Math.ceil(h)); paint(canvas.getContext('2d'), w, h); layers.set(name, canvas); }
        return layers.get(name);
      },
    };
  }

  /** Runs one of the game's functions with its own stream behind `Math.random` too. */
  #run(random, body) {
    const own = Math.random;
    Math.random = () => random();
    try { return body(); } finally { Math.random = own; }
  }

  /** Runs what decides the state, which may read only what a run repeats. */
  #decide(body) {
    this.deciding = true;
    try { return this.#run(this.random, body); } finally { this.deciding = false; }
  }

  restart() {
    this.restarting = false;
    this.tick = 0;
    this.started = -Infinity;
    this.state = this.#decide(() => this.game.start(this.g));
    if (this.state === null || typeof this.state !== 'object') refuse('start() returned no state', 'return an object, such as { player: { x: 0, y: 0 }, score: 0 }');
  }

  /** Takes what is held: key codes, `stick` and `aim` from −1 to 1 or nothing, `look` in pixels turned, the pointer, and what the player is `using`: 'keys', 'touch' or 'pad'. */
  step({ codes, stick, aim, pointer, look, using = 'keys' } = NONE) {
    this.using = using;
    this.before = this.held;
    this.held = codes;
    const on = name => Number(this.game.controls[name].some(code => codes.has(code)));
    this.move = shorter({ x: stick?.x || on('right') - on('left'), y: stick?.y || on('down') - on('up') });
    this.look = look ?? STILL;
    const was = this.pointer.down, now = pointer ?? { ...this.pointer, down: false };
    // The last thing that aimed goes on aiming: a stick's way stays when it is let go, until the pointer moves.
    const moved = now.down || now.x !== this.pointer.x || now.y !== this.pointer.y, far = aim && Math.hypot(aim.x, aim.y);
    this.aim = far ? { way: { x: aim.x / far, y: aim.y / far }, on: true } : { way: moved ? null : this.aim.way, on: false };
    this.pointer = { x: now.x, y: now.y, down: now.down, pressed: now.down && !was, released: !now.down && was };
    this.#decide(() => this.game.update(this.state, this.g));
    this.tick += 1;
    if (this.restarting) this.restart();
  }

  /** The controls fingers need now. A title asks for `start`; the game after it may not. */
  get fingers() { return new Set([...this.asked].filter(name => name !== 'start' || this.tick - this.started <= 30)); }

  /** Draws the state. Chance here has its own stream, so drawing never changes a run. */
  draw(ctx) {
    ctx.save();
    if (!this.game.scene) {
      ctx.fillStyle = this.game.background ?? '#000';
      ctx.fillRect(0, 0, this.g.width, this.g.height);
    }
    ctx.fillStyle = '#000';
    try { this.#show(() => this.game.draw?.(ctx, this.state, this.g)); } finally { ctx.restore(); }
  }

  /** Collects the game's 3D picture. Its camera is the one `g.project` then uses in `draw`. */
  pose(scene) {
    this.#show(() => scene.take(w => this.game.scene(w, this.state, this.g)));
    this.view = scene.view;
    return scene;
  }

  #show(body) { this.#run(chance(this.seed ^ Math.imul(this.tick + 1, 0x9e3779b1)), body); }

  save() { return structuredClone({ state: this.state, tick: this.tick, chance: this.random.state, saved: this.saved, held: this.held, pointer: this.pointer, aim: this.aim, started: this.started, using: this.using }); }

  load(kept) {
    const { state, tick, chance: at, ...rest } = structuredClone(kept);
    Object.assign(this, { state, tick, ...rest });
    this.random.state = at;
  }
}
