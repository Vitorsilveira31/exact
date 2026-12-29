// The 3D picture of a script game: what scene(w, s, g) says, as numbers the stage draws.
// Metres, y up, right-handed; angles in radians, except a camera's fov, in degrees.
import { boxesOf } from './blocks.mjs';
import { along, cross, GameError, minus, multiply, rotate, turned, unit, viewOf } from './view.mjs';

export const LIGHTS = ['day', 'golden', 'overcast', 'twilight', 'night'];
export const LOOKS = ['matte', 'satin', 'glossy', 'metal', 'stone', 'brick', 'planks', 'shingles', 'stucco', 'cobble', 'grass', 'water', 'leaves', 'light', 'glass', 'pixels', 'tiles'];
export const SHAPES = ['box', 'block', 'sphere', 'cylinder', 'cone', 'capsule', 'torus', 'ring', 'plane', 'wedge', 'roof', 'arch', 'pyramid', 'gem', 'tuft'];
/** The shapes of a torus by how thick its tube is, a part of its width; those past the named shapes stand before a game's own. */
const HOOPS = [[0.3, SHAPES.indexOf('torus')], [0.2, SHAPES.length], [0.1, SHAPES.indexOf('ring')], [0.06, SHAPES.length + 1], [0.035, SHAPES.length + 2], [0.02, SHAPES.length + 3]];
export const STOCK = SHAPES.length + 4;
/** The shape number of a soft round puff, and what a look's number gains when its colour is see-through. */
export const PUFF = 255, SEEN_THROUGH = LOOKS.length;
const GLASS = LOOKS.indexOf('glass'), LIGHT = LOOKS.indexOf('light');
/** Words of one object: shape and look, colour, glow, place, turn, size. */
export const WORDS = 13;
/** What a game may set of a light's air, in the order its bytes hold. */
const AIR = ['sky', 'horizon', 'ground', 'sun', 'from'];
const OPTIONS = ['at', 'size', 'turn', 'color', 'look', 'glow', 'from', 'to'];
/** The words of a scene that are no shape. */
const VERBS = ['light', 'puff', 'camera', 'lamp', 'group', 'fixed', 'blocks'];

const refuse = (what, fix) => { throw new GameError(`${what}; fix: ${fix}`); };
const near = (name, names) => names.find(known => known.startsWith(name.slice(0, 3))) ?? names.find(known => known.includes(name));
const pick = (kind, name, names) => {
  const at = names.indexOf(name);
  return at >= 0 ? at : refuse(`there is no ${kind} "${name}"`, `${near(String(name), names) ? `use "${near(String(name), names)}", or one` : 'use one'} of ${names.join(', ')}`);
};

const seenThrough = colour => colour >>> 24 > 0 && colour >>> 24 < 255;
const three = (value, name) => {
  if (!Array.isArray(value) || value.length !== 3 || !value.every(Number.isFinite)) refuse(`${name} is ${JSON.stringify(value)}`, `give three numbers, as ${name.split(' ').pop()}: [0, 1, 0]`);
  return value;
};
/** A number that may run below 0, as one that shrinks does, and then counts as 0. */
const least = (value, name) => typeof value === 'number' && Number.isFinite(value) ? Math.max(0, value) : refuse(`${name} is ${typeof value === 'number' ? value : JSON.stringify(value)}`, 'give one number from 0 up');
const sized = (value, name) => typeof value === 'number' && Number.isFinite(value) ? [value, value, value] : three(value, name);

/** The shape nearest a torus's own thickness, lying flat, and the turn that brings its thin side back to where its size has it. */
function hoopOf(name, { size = 1, from }) {
  const [x, y, z] = typeof size === 'number' ? [size, size * (name === 'ring' ? 0.1 : 0.3), size] : three(size, `${name} size`);
  const thin = from || (y <= x && y <= z) ? 1 : z <= x ? 2 : 0, flat = [[y, x, z], [x, y, z], [x, z, y]][thin], ratio = Math.log(Math.max(1e-6, flat[1] * 2 / (flat[0] + flat[2])));
  const [, shape] = HOOPS.reduce((best, hoop) => Math.abs(Math.log(hoop[0]) - ratio) < Math.abs(Math.log(best[0]) - ratio) ? hoop : best);
  return { shape, size: flat, turn: [turned([0, 0, Math.PI / 2]), undefined, turned([Math.PI / 2, 0, 0])][thin] };
}

/** The objects of one part of a scene, as words. */
class Part {
  constructor() { this.count = 0; this.words = new Uint32Array(WORDS * 64); this.floats = new Float32Array(this.words.buffer); }
  add(shape, look, colour, glow, at, turn, size) {
    let i = this.count++ * WORDS;
    if (i + WORDS > this.words.length) { const words = new Uint32Array(this.words.length * 2); words.set(this.words); this.words = words; this.floats = new Float32Array(words.buffer); }
    this.words[i++] = shape | look << 8; this.words[i++] = colour; this.floats[i++] = glow;
    for (const n of at) this.floats[i++] = n;
    for (const n of turn) this.floats[i++] = n;
    for (const n of size) this.floats[i++] = n;
  }
}

/** Collects one scene after another, with the shapes `shapesOf` made. `pen` is any 2D context, which reads colours. */
export class Scene {
  constructor(shapes = [], pen) {
    this.shapes = [...SHAPES, ...shapes.map(shape => shape.name)];
    this.tinted = new Set(shapes.filter(shape => shape.tinted).map(shape => shape.name));
    this.pen = pen;
    this.colours = new Map();
    this.fixed = new Map();
    this.numbered = 0;
    this.w = this.#words();
  }

  #colour(value) {
    if (value === undefined) return 0;
    const known = this.colours.get(value);
    if (known !== undefined) return known;
    const text = typeof value === 'number' ? `#${value.toString(16).padStart(6, '0')}` : value, pen = this.pen, read = sentinel => { pen.fillStyle = sentinel; pen.fillStyle = text; return pen.fillStyle; };
    const said = read('#010203');
    if (typeof text !== 'string' || said !== read('#030201')) refuse(`color is ${JSON.stringify(value)}`, "give a CSS colour, such as '#f80', 'tomato' or 'hsl(30 90% 60%)'");
    const [r, g, b, a = 1] = said[0] === '#' ? [1, 3, 5].map(at => parseInt(said.slice(at, at + 2), 16)) : said.match(/[\d.]+/g).map(Number);
    const word = (r | g << 8 | b << 16 | Math.max(1, Math.round(a * 255)) << 24) >>> 0;
    if (this.colours.size > 4096) this.colours.clear();
    this.colours.set(value, word);
    return word;
  }

  /** A CSS colour in linear light. */
  linear(value) { const word = this.#colour(value); return [0, 8, 16].map(by => ((word >>> by & 255) / 255) ** 2.2); }

  #place(name, { at = [0, 0, 0], turn, size = 1, from, to }) {
    let quat, big = sized(size, `${name} size`), place;
    if (from || to) {
      three(from, `${name} from`); three(to, `${name} to`);
      const way = minus(to, from);
      place = from.map((n, i) => (n + to[i]) / 2); quat = along(way);
      if (typeof turn === 'number') quat = multiply(quat, turned(turn));
      big = [big[0], Math.hypot(...way), big[2]];
    } else {
      place = three(at, `${name} at`);
      if (turn !== undefined && !Number.isFinite(turn) && !(turn.length === 4 && turn.every(Number.isFinite))) three(turn, `${name} turn`);
      quat = turned(turn);
    }
    const { at: base, turn: spin, size: grow } = this.frame;
    return [rotate(spin, place).map((n, i) => n * grow + base[i]), multiply(spin, quat), big.map(n => n * grow)];
  }

  #words() {
    const scene = this, w = {};
    const add = (name, shape) => (options = {}) => {
      // `v` is how fast a box for g.collide moves, so the same box can be drawn.
      for (const key in options) if (!OPTIONS.includes(key) && key !== 'v') refuse(`w.${name} has no option "${key}"`, `use ${OPTIONS.join(', ')}`);
      const look = options.look === undefined ? 0 : pick('look', options.look, LOOKS), hoop = ['torus', 'ring'].includes(name) && hoopOf(name, options);
      const [at, spin, size] = scene.#place(name, hoop ? { ...options, size: hoop.size } : options), turn = hoop?.turn ? multiply(spin, hoop.turn) : spin;
      let colour = scene.#colour(options.color ?? (look === GLASS ? '#b4dcf5' : look === LIGHT ? '#fff4dc' : scene.tinted.has(name) ? '#fff' : undefined));
      if (look === GLASS && colour >>> 24 === 255) colour = (colour & 0xffffff | 90 << 24) >>> 0;
      scene.part.add(hoop ? hoop.shape : shape < SHAPES.length ? shape : shape - SHAPES.length + STOCK, look + (seenThrough(colour) ? SEEN_THROUGH : 0), colour, least(options.glow ?? (look === LIGHT ? 1 : 0), `w.${name} glow`), at, turn, size);
    };
    scene.shapes.forEach((name, shape) => { w[name] = add(name, shape); });
    return Object.assign(w, {
      light: (name, options = {}) => {
        scene.light = pick('light', name, LIGHTS); scene.air = {};
        for (const [key, value] of Object.entries(options)) {
          if (['sky', 'horizon', 'ground', 'sun'].includes(key)) scene.air[key] = scene.linear(value);
          else if (key === 'from') scene.air.from = Math.hypot(...three(value, 'w.light from')) > 0 ? unit(value) : refuse('w.light from is [0,0,0]', 'give the way to the sun, such as from: [1, 1, 0.4]');
          else if (key === 'fog') scene.air.fog = value > 0 && Number.isFinite(value) ? value : refuse(`w.light fog is ${value}`, 'give the metres at which things are lost in it, such as fog: 80, or leave it out for none');
          else refuse(`w.light has no option "${key}"`, 'use sky, horizon, ground, sun, from and fog');
        }
      },
      puff: (options = {}) => {
        for (const key in options) if (!['at', 'size', 'color', 'glow'].includes(key)) refuse(`w.puff has no option "${key}"`, 'use at, size, color and glow');
        const { color = '#ffffff80', glow = 0, size = 1 } = options;
        scene.part.add(PUFF, 0, scene.#colour(color), least(glow, 'w.puff glow'), ...scene.#place('puff', { ...options, size: least(size, 'w.puff size') }));
      },
      camera: options => {
        for (const key in options) if (!['at', 'look', 'up', 'fov'].includes(key)) refuse(`w.camera has no option "${key}"`, 'use at, look, up and fov');
        for (const key of ['at', 'look', 'up']) if (options[key]) three(options[key], `w.camera ${key}`);
        if (options.fov !== undefined && !(options.fov > 1 && options.fov < 170)) refuse(`w.camera fov is ${options.fov}`, 'give degrees, such as fov: 60');
        scene.view = viewOf(options);
      },
      lamp: ({ at, color = '#ffd9a0', power = 1, reach = 8 }) => {
        const [place] = scene.#place('lamp', { at });
        scene.lamps.push({ at: place, colour: scene.linear(color), power: least(power, 'w.lamp power'), reach: least(reach, 'w.lamp reach') });
      },
      group: ({ at = [0, 0, 0], turn, size = 1 }, body) => {
        const before = scene.frame, grow = least(size, 'w.group size');
        const [place, spin] = scene.#place('group', { at, turn });
        scene.frame = { at: place, turn: spin, size: before.size * grow };
        try { body(); } finally { scene.frame = before; }
      },
      fixed: (name, version, body) => {
        if (typeof version === 'function') [body, version] = [version, 0];
        if (scene.part !== scene.moving) refuse(`w.fixed("${name}") is inside another fixed part`, 'write one after the other');
        const had = scene.fixed.get(name);
        if (had?.version === version) { had.seen = true; return; }
        const kept = had ?? { id: ++scene.numbered };
        Object.assign(kept, { version, seen: true, part: new Part(), changed: true });
        scene.fixed.set(name, kept); scene.part = kept.part;
        try { body(); } finally { scene.part = scene.moving; }
      },
      blocks: (name, version, { size, at = [0, 0, 0], block }) => w.fixed(name, version, () => {
        boxesOf(size, block, ({ look, color }) => look === 'glass' || seenThrough(scene.#colour(color)), ({ top, ...cell }, from, big, capped) => {
          w.box({ look: 'pixels', ...cell, ...(capped && { color: top }), at: from.map((n, i) => at[i] + n + big[i] / 2), size: big });
        });
      }),
    });
  }

  /** Runs the game's scene() and keeps what it said. */
  take(body) {
    this.light = 0; this.air = {}; this.lamps = []; this.view = viewOf(); this.frame = { at: [0, 0, 0], turn: [0, 0, 0, 1], size: 1 };
    this.moving = this.part = new Part();
    for (const kept of this.fixed.values()) kept.seen = false;
    body(this.w);
    return this;
  }

  /** The bytes that bring a stage from the last scene sent to this one. */
  bytes(tall = 1) {
    const parts = [[0, this.moving]], gone = [];
    for (const [name, kept] of this.fixed) {
      if (!kept.seen) { gone.push(kept.id); this.fixed.delete(name); } else if (kept.changed) { parts.push([kept.id, kept.part]); kept.changed = false; }
    }
    const { view, lamps, air } = this, words = new Uint32Array(12 + AIR.length * 3 + 2 + lamps.length * 8 + gone.length * 2 + parts.reduce((sum, [, part]) => sum + 2 + part.count * WORDS, 0)), floats = new Float32Array(words.buffer);
    let at = 0;
    const put = numbers => { for (const n of numbers) floats[at++] = n; };
    words[at++] = this.light; put(view.at); put(view.look); put(view.up); put([2 * Math.atan(tall / view.reach)]);
    words[at++] = AIR.reduce((bits, key, i) => bits | (air[key] ? 1 << i : 0), 0) | (air.fog ? 1 << AIR.length : 0);
    for (const key of AIR) put(air[key] ?? [0, 0, 0]);
    put([air.fog ?? 0]);
    words[at++] = lamps.length;
    for (const lamp of lamps) { put(lamp.at); put(lamp.colour); put([lamp.power, lamp.reach]); }
    for (const id of gone) { words[at++] = id; words[at++] = 0xffffffff; }
    for (const [id, part] of parts) { words[at++] = id; words[at++] = part.count; words.set(part.words.subarray(0, part.count * WORDS), at); at += part.count * WORDS; }
    return new Uint8Array(words.buffer);
  }

  get count() { return this.parts().reduce((sum, part) => sum + part.count, 0); }

  /** Every part the scene now holds. */
  parts() { return [this.moving, ...[...this.fixed.values()].filter(kept => kept.seen).map(kept => kept.part)]; }
}

/** A game's own shapes, checked: `{ points: [[x, y, z], …], faces: [[a, b, c, …], …], colors, smooth }`, with a colour for each face or each point. */
export function shapesOf(said = {}, pen) {
  const reader = new Scene([], pen), names = Object.keys(said);
  if (names.length > PUFF - STOCK) refuse(`the game has ${names.length} shapes`, `keep to ${PUFF - STOCK}, and place one many times`);
  return names.map(name => {
    if (SHAPES.includes(name) || VERBS.includes(name)) refuse(`shapes names "${name}", which every scene has`, 'choose another name');
    const { points, faces, colors, smooth = false } = typeof said[name] === 'function' ? said[name]() : said[name];
    if (!points?.length || !faces?.length) refuse(`the shape "${name}" has no points or no faces`, 'write { points: [[x, y, z], …], faces: [[0, 1, 2], …] }, each face counterclockwise from outside');
    points.forEach((point, i) => three(point, `shapes.${name} points[${i}]`));
    const corners = [], indices = [], normals = points.map(() => [0, 0, 0]), flats = faces.map((face, i) => {
      if (face.length < 3 || !face.every(at => points[at])) refuse(`shapes.${name} faces[${i}] is ${JSON.stringify(face)}`, `name three or more of its ${points.length} points by number`);
      // Twice the face's area along its normal, whichever of its points meet.
      const way = face.reduce((sum, at, k) => cross(points[at], points[face[(k + 1) % face.length]]).map((n, axis) => sum[axis] + n), [0, 0, 0]);
      for (const at of face) normals[at] = normals[at].map((n, axis) => n + way[axis]);
      return Math.hypot(...way) > 1e-9 && unit(way);
    });
    if (!flats.some(Boolean)) refuse(`the shape "${name}" has no face with an area`, 'spread its points apart');
    const byPoint = colors?.length === points.length && colors.length !== faces.length;
    const colour = i => colors ? reader.linear(colors[i % colors.length]).reduce((word, n, k) => word | Math.round(n * 255) << k * 8, 0xff000000) >>> 0 : 0xffffffff;
    // A face or a triangle with no area shows nothing, and the renderer takes none.
    const area = (a, b, c) => Math.hypot(...cross(minus(points[b], points[a]), minus(points[c], points[a])));
    faces.forEach((face, i) => {
      if (!flats[i]) return;
      const first = corners.length;
      for (const at of face) corners.push({ at: points[at], normal: smooth && Math.hypot(...normals[at]) > 1e-9 ? unit(normals[at]) : flats[i], colour: colour(byPoint ? at : i) });
      for (let corner = 2; corner < face.length; corner++) if (area(face[0], face[corner - 1], face[corner]) > 1e-9) indices.push(first, first + corner - 1, first + corner);
    });
    return { name, corners, indices, tinted: !!colors };
  });
}

/** The stage's bytes for a game's own shapes. */
export function shapeBytes(shapes) {
  const words = new Uint32Array(1 + shapes.reduce((sum, { corners, indices }) => sum + 2 + corners.length * 7 + indices.length, 0)), floats = new Float32Array(words.buffer);
  let at = 0;
  words[at++] = shapes.length;
  for (const { corners, indices } of shapes) {
    words[at++] = corners.length; words[at++] = indices.length;
    for (const corner of corners) { for (const n of [...corner.at, ...corner.normal]) floats[at++] = n; words[at++] = corner.colour; }
    words.set(indices, at); at += indices.length;
  }
  return new Uint8Array(words.buffer);
}
