// The 3D scene: its words, its cameras, and the CPU picture held to what stands in it.
import { expect, test } from 'bun:test';
import { boxesOf } from '../blocks.mjs';
import { layer } from '../canvas.mjs';
import { render, stockOf } from '../raster.mjs';
import { chance } from '../runtime.mjs';
import { PUFF, Scene, shapeBytes, shapesOf, SHAPES, WORDS } from '../scene.mjs';
import { collide } from '../solid.mjs';
import { stockBytes } from './stock.mjs';
import { projected, rayOf, rotate, spun, turned, viewOf } from '../view.mjs';

const pen = layer(1, 1).getContext('2d'), taken = (body, shapes) => new Scene(shapes, pen).take(body);
const floats = (scene, nth, part = scene.moving) => [...part.floats.subarray(nth * WORDS + 3, (nth + 1) * WORDS)].map(n => Math.round(n * 1000) / 1000 + 0);

const stock = stockOf(stockBytes);
const picture = (scene, w = 80, h = 60) => { const { bytes, seen } = render(scene, stock, w, h); return { seen, at: (x, y) => [...bytes.subarray((y * w + x) * 4, (y * w + x) * 4 + 3)] }; };

test('an object is placed by at, turn and size, inside its groups', () => {
  const scene = taken(w => {
    w.box({ at: [1, 2, 3], size: [4, 5, 6] });
    w.group({ at: [10, 0, 0], turn: Math.PI / 2, size: 2 }, () => w.box({ at: [0, 0, 1] }));
    w.cylinder({ from: [0, 0, 0], to: [0, 0, 4], size: 0.5 });
  });
  expect(floats(scene, 0)).toEqual([1, 2, 3, 0, 0, 0, 1, 4, 5, 6]);
  expect(floats(scene, 1)).toEqual([12, 0, 0, 0, 0.707, 0, 0.707, 2, 2, 2]);
  expect(floats(scene, 2)).toEqual([0, 0, 2, 0.707, 0, 0, 0.707, 0.5, 4, 0.5]);
});

test('a fixed part is sent once, again when its version changes, and taken away when it is left out', () => {
  const scene = new Scene([], pen), show = version => scene.take(w => { w.box(); if (version !== null) w.fixed('level', version, () => { w.box(); w.box(); }); }).bytes().length;
  const first = show(1), again = show(1), changed = show(2), left = show(null);
  expect(first - again).toBe((2 + 2 * WORDS) * 4);
  expect(changed).toBe(first);
  expect(left - again).toBe(8);
});

test('equal blocks become one box, and a dug one uncovers its neighbours', () => {
  const count = dug => taken(w => w.blocks('all', 0, { size: [3, 3, 3], block: (x, y, z) => x >= 0 && y >= 0 && z >= 0 && x < 3 && y < 3 && z < 3 && `${x}${y}${z}` !== dug && '#888' })).count;
  expect(count()).toBe(1);
  expect(count('121')).toBe(5);
});

test('the boxes of a grid cover every block that shows once, in its own kind, and no air', () => {
  const next = chance(3), size = [7, 6, 5], kinds = ['stone', 'soil', 'water'].map(name => ({ name })), cells = new Map(), key = (...at) => at.join();
  for (let x = -1; x <= 7; x++) for (let y = -1; y <= 6; y++) for (let z = -1; z <= 5; z++) if (next() < 0.7) cells.set(key(x, y, z), kinds[Math.floor(next(3))]);
  const at = (...place) => cells.get(key(...place)), clear = cell => cell.name === 'water', seen = new Map();
  boxesOf(size, at, clear, (cell, from, big) => {
    for (let x = 0; x < big[0]; x++) for (let y = 0; y < big[1]; y++) for (let z = 0; z < big[2]; z++) {
      const place = key(from[0] + x, from[1] + y, from[2] + z);
      expect(cells.has(place)).toBe(true);
      seen.set(place, [...seen.get(place) ?? [], cell.name]);
    }
  });
  const beside = (x, y, z) => [[1, 0, 0], [-1, 0, 0], [0, 1, 0], [0, -1, 0], [0, 0, 1], [0, 0, -1]].map(([i, j, k]) => at(x + i, y + j, z + k));
  for (let x = 0; x < 7; x++) for (let y = 0; y < 6; y++) for (let z = 0; z < 5; z++) {
    const cell = at(x, y, z);
    if (cell && beside(x, y, z).some(other => !other || (clear(other) && other !== cell))) expect(seen.get(key(x, y, z))).toEqual([cell.name]);
  }
});

test('a block with a top of its own colour wears it only where it is open', () => {
  const scene = taken(w => w.blocks('all', 0, { size: [1, 2, 1], block: (x, y, z) => !x && !z && (y === 0 || y === 1) && { color: '#840', top: '#4a2' } }));
  expect([0, 1, 2].map(n => floats(scene, n, scene.parts()[1]).slice(0, 3))).toEqual([[0.5, 0.5, 0.5], [0.5, 1.4, 0.5], [0.5, 1.9, 0.5]]);
});

test('a torus is as thick as its size says, and faces the way it is thin', () => {
  const shape = options => { const part = taken(w => w.torus(options)).parts()[0]; return part.words[0] & 255; };
  expect(shape({ size: [8, 2.4, 8] })).toBe(SHAPES.indexOf('torus'));
  expect(shape({ size: [8, 0.8, 8] })).toBe(SHAPES.indexOf('ring'));
  expect(new Set([0.3, 0.2, 0.1, 0.06, 0.035, 0.02].map(thick => shape({ size: [1, thick, 1] }))).size).toBe(6);
  expect(floats(taken(w => w.ring({ size: [8, 6, 0.5] })), 0).slice(3)).toEqual([0.707, 0, 0, 0.707, 8, 0.5, 6]);
  expect(floats(taken(w => w.ring({ size: 2 })), 0).slice(7)).toEqual([2, 0.2, 2]);
});

test.each([
  ['an unknown option', w => w.box({ colour: 'red' }), /w\.box has no option "colour"; fix: use at/],
  ['an unknown look', w => w.box({ look: 'gras' }), /no look "gras"; fix: use "grass"/],
  ['a place that is not three numbers', w => w.box({ at: [1, NaN, 2] }), /box at is \[1,null,2\]/],
  ['a colour CSS does not know', w => w.box({ color: 'blurple' }), /color is "blurple"/],
  ['a glow that is no number', w => w.box({ glow: NaN }), /w\.box glow is NaN; fix: give one number/],
  ['a group whose size is no number', w => w.group({ size: Infinity }, () => {}), /w\.group size is Infinity/],
  ['a lamp that reaches everywhere', w => w.lamp({ at: [0, 1, 0], reach: Infinity }), /w\.lamp reach is Infinity/],
  ['fog without an end', w => w.light('day', { fog: Infinity }), /fog is Infinity; fix: .* leave it out for none/],
  ['a sun from nowhere', w => w.light('day', { from: [0, 0, 0] }), /from is \[0,0,0\]; fix: give the way to the sun/],
])('a scene refuses %s', (_, body, said) => {
  expect(() => taken(body)).toThrow(said);
});

test('what shrinks past nothing is nothing, which the renderer takes', () => {
  const scene = taken(w => { w.puff({ size: -0.1, glow: -1 }); w.box({ glow: -2 }); w.group({ size: -1 }, () => w.puff({ size: 3 })); w.lamp({ at: [0, 1, 0], power: -1, reach: -1 }); });
  expect([0, 1, 2].map(n => [scene.moving.floats[n * WORDS + 2], floats(scene, n).at(-1)])).toEqual([[0, 0], [0, 1], [0, 0]]);
  expect(scene.lamps[0]).toMatchObject({ power: 0, reach: 0 });
});

test('a box that moves for g.collide can be drawn as it is', () => {
  const lift = { at: [1, 2, 3], size: [2, 1, 2], v: [0.02, 0, 0] };
  expect(floats(taken(w => w.box(lift)), 0).slice(0, 3)).toEqual(lift.at);
});

test('an unlit look is as bright as its glow, and dark with none', () => {
  const lit = glow => picture(taken(w => { w.camera({ at: [0, 0, 3], look: [0, 0, 0] }); w.sphere({ look: 'light', color: '#f00', glow }); })).at(40, 30)[0];
  expect(lit(undefined)).toBe(lit(1));
  expect(lit(0)).toBeLessThan(lit(1) / 4);
});

test('a place and the ray through it agree', () => {
  const view = viewOf({ at: [3, 4, 9], look: [1, 0, -2], fov: 50 }), place = [2, 1, 0], on = projected(view, place, 640, 360), ray = rayOf(view, on, 640, 360);
  const far = Math.hypot(...place.map((n, i) => n - view.at[i]));
  ray.forEach((n, i) => expect(view.at[i] + n * far).toBeCloseTo(place[i], 6));
  expect(on.shown).toBe(true);
  expect(projected(view, [3, 4, 20], 640, 360).shown).toBe(false);
});

test('a picture shows the nearer of two, in its own colour, and shadow under it', () => {
  const camera = { at: [0, 6, 0.01], look: [0, 0, 0], fov: 60 }, floor = w => w.box({ at: [0, -0.5, 0], size: [20, 1, 20], color: '#fff' });
  const near = picture(taken(w => { w.camera(camera); floor(w); w.box({ at: [0, 1, 0], color: '#f00' }); w.box({ at: [0, 3, 0], color: '#0f0', size: 0.5 }); }));
  const [r, g] = near.at(40, 30);
  expect(g).toBeGreaterThan(r * 2);
  expect(near.seen).toBe(3);
  const aside = { at: [0, 6, 6], look: [0, 0, 0], fov: 60 }, spot = projected(viewOf(aside), [0, 0, 0], 80, 60), shade = body => picture(taken(w => { w.camera(aside); floor(w); body(w); })).at(Math.round(spot.x), Math.round(spot.y))[0];
  expect(shade(w => w.box({ at: [0, 4.4, 0], size: 1.5 }))).toBeLessThan(shade(() => {}) * 0.7);
});

test('a puff is soft at its edge, glows by adding, and hides behind what is nearer', () => {
  const camera = { at: [0, 0, 5], look: [0, 0, 0], fov: 60 }, back = w => w.box({ at: [0, 0, -5], size: [40, 40, 1], color: '#f00' });
  const shown = body => picture(taken(w => { w.camera(camera); back(w); body(w); })), bare = shown(() => {}).at(40, 30);
  const smoke = shown(w => w.puff({ size: 2, color: '#0f0' })), fire = shown(w => w.puff({ size: 2, color: '#0f0', glow: 3 }));
  expect(smoke.at(40, 30)[1]).toBeGreaterThan(smoke.at(47, 30)[1]);
  expect(smoke.at(40, 30)[0]).toBeLessThan(bare[0]);
  expect(fire.at(40, 30)[0]).toBeGreaterThanOrEqual(bare[0]);
  expect(shown(w => { w.puff({ size: 2, color: '#0f0' }); w.box({ at: [0, 0, 2], color: '#f00' }); }).at(40, 30)[1]).toBeLessThan(smoke.at(40, 30)[1]);
});

test('fog leaves what is near as it was and hides what is past it', () => {
  const at = (z, fog) => picture(taken(w => { w.light('day', { horizon: '#00f', fog }); w.camera({ at: [0, 0, 0], look: [0, 0, -1] }); w.box({ at: [0, 0, z], size: [90, 90, 1], color: '#f00' }); })).at(40, 30);
  expect(at(-20, 100)).toEqual(at(-20, 1e6));
  expect(at(-101, 100)[0]).toBeLessThan(at(-50, 100)[0]);
  expect(at(-101, 100)).toEqual(at(-150, 100));
});

test('a see-through colour shows what is behind it, whatever the look', () => {
  const seen = options => picture(taken(w => { w.camera({ at: [0, 0, 5], look: [0, 0, 0] }); w.box({ at: [0, 0, -2], size: 9, color: '#f00' }); w.box({ at: [0, 0, 3], ...options }); })).at(40, 30);
  for (const look of ['matte', 'water', 'light']) expect(seen({ look, color: '#00ff0040' })[0]).toBeGreaterThan(seen({ look, color: '#0f0' })[0] + 40);
});

test('a triangle that passes behind the camera is cut, not lost', () => {
  const road = picture(taken(w => { w.camera({ at: [0, 1, 0], look: [0, 0.6, -5] }); w.box({ at: [0, -0.5, 0], size: [40, 1, 40], color: '#f00' }); }));
  const [r, g] = road.at(40, 58);
  expect(r).toBeGreaterThan(g * 2);
});

test('a game\'s own shapes are checked and packed with their colours', () => {
  const kite = { points: [[0, 0, 0], [1, 0, 0], [1, 1, 0], [0, 1, 0]], faces: [[0, 1, 2, 3]], colors: ['#ff0000'] }, [made] = shapesOf({ kite }, pen);
  expect(made.indices).toEqual([0, 1, 2, 0, 2, 3]);
  expect(made.corners[0]).toEqual({ at: [0, 0, 0], normal: [0, 0, 1], colour: 0xff0000ff });
  expect(new Uint32Array(shapeBytes([made]).buffer).slice(0, 3)).toEqual(Uint32Array.of(1, 4, 6));
  expect(() => shapesOf({ kite: { ...kite, faces: [[0, 1, 9]] } }, pen)).toThrow(/shapes\.kite faces\[0\] is \[0,1,9\]/);
  for (const name of ['box', 'puff']) expect(() => shapesOf({ [name]: kite }, pen)).toThrow(/every scene has/);
  const many = count => shapesOf(Object.fromEntries(Array.from({ length: count }, (_, i) => [`tile${i}`, kite])), pen);
  expect(taken(w => w.tile235(), many(236)).moving.words[0]).toBe(PUFF - 1);
  expect(() => many(237)).toThrow(/has 237 shapes; fix: keep to 236/);
});

test('a ball comes to rest on boxes, stops at walls, and slides along a turned one', () => {
  const floor = { at: [0, -0.5, 0], size: [20, 1, 20] }, wall = { at: [3, 1, 0], size: [1, 4, 20] }, ball = { at: [0, 2, 0], v: [0.05, 0, 0.02], radius: 0.5 };
  let touched;
  for (let i = 0; i < 200; i++) { ball.v[1] -= 0.01; ball.v[0] = 0.05; ball.at = ball.at.map((n, k) => n + ball.v[k]); touched = collide(ball, [floor, wall]); }
  expect(ball.at.map(n => Math.round(n * 1000) / 1000)).toEqual([2, 0.5, 4]);
  expect(new Set(touched.map(({ box }) => box))).toEqual(new Set([floor, wall]));
  const ramp = { at: [0, 0, 0], size: [10, 1, 10], turn: [0, 0, 0.5] }, sliding = { at: [0, 1.1, 0], v: [0, -0.2, 0], radius: 0.5 }, [{ out, speed }] = collide(sliding, [ramp]);
  expect(out.map(n => Math.round(n * 1000) / 1000 + 0)).toEqual([-0.479, 0.878, 0]);
  expect(speed).toBeCloseTo(0.2 * Math.cos(0.5));
  expect(sliding.v[0]).toBeLessThan(0);
});

test('a ball is pushed from inside a box by its nearest face, bounces, and is met by a moving box', () => {
  const inside = { at: [0, 0.4, 0], v: [0, 0, 0], radius: 0.25 };
  collide(inside, [{ at: [0, 0, 0], size: [4, 1, 4] }]);
  expect(inside.at[1]).toBeCloseTo(0.75);
  const falling = { at: [0, 0.6, 0], v: [0, -1, 0], radius: 0.25 };
  collide(falling, [{ at: [0, 0, 0], size: [4, 1, 4] }], { bounce: 0.5 });
  expect(falling.v[1]).toBeCloseTo(0.5);
  const still = { at: [0, 0.6, 0], v: [0, 0, 0], radius: 0.25 };
  collide(still, [{ at: [0, 0, 0], size: [4, 1, 4], v: [0, 0.3, 0] }]);
  expect(still.v[1]).toBeCloseTo(0.3);
});

test('a turn goes on about a way in the world, whatever it was', () => {
  const quarter = spun(spun(0, [0, 1, 0], Math.PI / 2), [1, 0, 0], Math.PI / 2), faces = rotate(quarter, [0, 0, 1]).map(n => Math.round(n) + 0);
  expect(faces).toEqual([1, 0, 0]);
  expect(rotate(turned([Math.PI / 2, Math.PI / 2, 0]), [0, 0, 1]).map(n => Math.round(n) + 0)).toEqual([1, 0, 0]);
  expect(floats(taken(w => w.box({ turn: quarter })), 0).slice(3, 7)).toEqual([0.5, 0.5, 0.5, 0.5]);
});

test('a shape may have faces with no area: they are left out, and one whose first points meet keeps its normal', () => {
  const points = [[0, 1, 0], [0, 1, 0], [1, 0, 0], [0, 0, 1], [2, 2, 2]], [made] = shapesOf({ tip: { points, faces: [[0, 1, 3, 2], [4, 4, 4], [0, 1, 2]] } }, pen);
  expect(made.corners).toHaveLength(4);
  expect(made.indices).toEqual([0, 2, 3]);
  for (const { normal } of made.corners) expect(normal.map(n => Math.round(n * 1000) / 1000)).toEqual([0.577, 0.577, 0.577]);
  expect(() => shapesOf({ flat: { points, faces: [[0, 1, 2]] } }, pen)).toThrow(/"flat" has no face with an area/);
});
