# This game

`game.js` is the whole game, 2D or 3D. The engine does the rest: the 60 Hz clock, scaling to any window, keys, mouse, touch, controllers, sound, saves, 3D rendering and the page, where P or Escape pauses and M mutes unless the game reads that key.

```sh
./game check                     # plays it for 40 seconds, reports what is wrong, writes shots/check.png, shots/phone.png and dist/index.html
./game play "right 60; right+a 12; wait 30; expect s.score > 0; shot"   # plays it your way, writes shots/play.png
```

Both take a few seconds and need no browser, server or install. **Look at the picture each writes**; a 3D game's is drawn with the same light, materials and shapes the player sees. `dist/index.html` is the finished game in one file: open it, or send it to someone. Everything you need is on this page; `.engine` is packed code with nothing to read in it. On another kind of computer, run `bun install --cwd .engine` once.

## Write it

```js
export default {
  title: 'Name', size: [640, 360],            // game pixels; every window shows them all
  controls: { jump: ['Space', 'ArrowUp'] },   // more names for keys (KeyboardEvent.code)
  start(g) { return { …the first state } },
  update(s, g) { …change s },                 // 60 times a second
  scene(w, s, g) { …say what stands where },  // 3D only; see below
  draw(ctx, s, g) { …draw s },                // a real CanvasRenderingContext2D, already cleared; over the scene in 3D
};
```

- **State** is `s`: plain objects, arrays, numbers and strings. Keep nothing that changes outside it. Functions, classes and constants go outside the exported object; import other files if you like.
- **Speeds are per tick** at 60 ticks a second, or multiply by `g.dt`.
- `pixelated: true` keeps pixel art sharp at a small `size` such as `[320, 180]`. `background: '#123'` is the colour under each 2D frame and around it. `cursor: 'none'` (any CSS cursor) hides the pointer when you draw your own.
- `portrait: [360, 640]` is the size on a window taller than it is wide, such as a phone's; place things by `g.width` and `g.height`.

| In `update`, `scene` and `draw` | |
|---|---|
| `g.width` `g.height` `g.tick` `g.time` `g.dt` | the size, ticks since the start, seconds since the start, 1/60 |
| `g.down('jump')` `g.pressed('jump')` `g.released('jump')` | held now, went down this tick, came up this tick |
| `g.move` | `{ x, y }` from −1 to 1, from arrows, WASD, a stick or a thumb; up is −1 |
| `g.pointer` | `{ x, y, down, pressed, released }`, mouse or finger, in game pixels |
| `g.aim(from)` | `{ x, y, on }`: the way to aim from a place on the picture, one long, by mouse, right stick or a second thumb; `on` while the button or stick is held, to fire |
| `g.look` | with `mouse: 'look'` in the game: `{ x, y }` pixels turned this tick, from a mouse the page locks on the first click, a dragged finger or the right stick. 0.0025 radians a pixel feels right |
| `g.random()` `g.random(n)` `g.random(low, high)` | chance; `Math.random()` works too |
| `g.sound('coin')` `g.sound('hit', { pitch: 1.2, volume: 0.5 })` | `jump land step coin shoot hit hurt explode dash power blip select win lose`, or your own: `{ wave: 'square', from: 220, to: 560, time: 0.2, noise: 0.3 }` |
| `g.hum('engine', { wave: 'sawtooth', from: 80 + speed, volume: 0.3, noise: 0 })` | a sound that lasts while you call it each tick, and follows what you give it: engines, rolling, wind (`noise: 1`) |
| `g.music({ tempo: 120, lead: 'C5 . E5 -', bass: 'C3 . . .', drums: 'x.h.o.h.' })` | a loop in sixteenths: `.` rests, `-` holds, `x` kick, `o` snare, `h` hat. Call it every tick if you like; `g.music(null)` stops it |
| `g.saved` | an object kept between visits, up to a few megabytes: `g.saved.best = …`. In `start`, read it to go on with an old game |
| `g.restart()` | begins again from `start` |
| `g.layer('hills', w, h, (ctx, w, h) => { … })` | a canvas painted once, for `ctx.drawImage` |

Every game has `left right up down a b start`: arrows or WASD, Space or Z, X or Shift, Enter. A control may also be `'mouse:0'` (left), `'mouse:2'` (right), `'wheel:up'` or `'wheel:down'`. Fingers get a stick, a second one if the game calls `g.aim`, and a button for each control it reads. `touch: { jump: 'Jump', dash: '»' }` chooses the buttons and what they say; `shots/phone.png` shows them. So write no touch or pause code. `g.using` is `'keys'`, `'touch'` or `'pad'`: what to name in a hint.

## 3D

Metres, y up, right-handed. `scene` says the whole picture each time, from `s`; the engine finds what changed.

```js
scene(w, s, g) {
  w.light('golden');                                       // day golden overcast twilight night
  w.camera({ at: [s.x, 5, s.z + 9], look: [s.x, 1, s.z], fov: 60 });
  w.fixed('level', s.level, () => {                        // made once, and again when the second value changes
    w.box({ at: [0, -0.5, 0], size: [60, 1, 60], look: 'grass' });
    for (const [x, z] of TREES) { w.cylinder({ at: [x, 1, z], size: [0.4, 2, 0.4], look: 'planks' }); w.cone({ at: [x, 3, z], size: [2.4, 3, 2.4], color: '#3a7d34', look: 'leaves' }); }
  });
  w.group({ at: [s.x, s.y, s.z], turn: s.turn }, () => {   // a model of parts that move together
    w.capsule({ at: [0, 0.8, 0], size: [0.7, 1.4, 0.7], color: '#48f' });
    w.sphere({ at: [0, 1.6, 0], size: 0.6, color: '#fc9' });
  });
  for (const c of s.coins) w.torus({ at: c, size: [0.6, 0.15, 0.6], turn: [Math.PI / 2, g.time * 3, 0], color: 'gold', look: 'metal' });
},
```

- **Shapes** fill the box `size` about their middle `at`: `box block sphere cylinder cone capsule torus ring plane wedge roof arch pyramid gem tuft`. `block` has bevelled edges that grow with it (use `box` for slabs that meet), a `wedge` is high at −z, a `torus` and the thinner `ring` lie flat, or stand where their thin side is x or z (a hoop to fly through along z is `w.ring({ at, size: [8, 8, 0.6] })`, 8 m across with a tube 0.6 m thick), a `plane` faces up, a `tuft` is grass.
- **Options**: `at: [x, y, z]`, `size` (one number or `[x, y, z]`), `turn` (radians: one number about y, or `[x, y, z]`, about the world's z first, then y, then x; or what `g.spin` gives), `color` (any CSS colour; `rgba(…)` or `#rrggbbaa` is see-through, with any look), `look`, `glow` (light it gives off: 0.2 keeps its shading, 1 to 5 shines and blooms). `from: [x, y, z], to: [x, y, z]` in place of `at` stretches a shape between two points, for limbs, beams and ropes.
- **Looks**: `matte satin glossy metal stone brick planks shingles stucco cobble grass water leaves light glass pixels tiles`. Those with a pattern draw it at world scale and have their own colour if you give none; `leaves` sway; `light` is unlit; `pixels` is square texels, 16 a metre; `tiles` is light and dark squares a metre wide, which show speed and distance on a floor.
- **Puffs**: `w.puff({ at, size, color: '#8888', glow: 0 })` is a soft round dot that faces the camera. Many of them, each growing and fading in `s`, are smoke, dust, spray, clouds and magic; with `glow: 2` they add light, for fire, sparks and engine flames.
- **A turn of `t` faces `[Math.sin(t), 0, Math.cos(t)]`**; a turn of 0 faces +z, toward a camera at +z.
- **Light**: `w.light('night', { sky: '#000008', horizon: '#241040', ground: '#080410', sun: '#fff4e0', from: [1, 1, 0.4], fog: 60 })` changes any part of one; `from` is where the sun is. `fog` is how many metres away things are lost in the horizon's colour; the nearest third of that stays clear, so set it near the edge of your world. `w.lamp({ at, color, power: 1, reach: 8 })` lights what is near it. The sun casts shadows within 60 m.
- **Your own shapes**, for a road, land or a car's body: `shapes: { hill: () => ({ points: [[x, y, z], …], faces: [[0, 1, 2], [0, 2, 3, 4], …], colors: ['#5a4', …], smooth: true }) }` in the game, then `w.hill({ at })`. A face lists its points counterclockwise as seen from outside. `colors` has one for each face or each point. They are made once and cannot bend.
- **Blocks**: `w.blocks('chunk 0,0', edits, { size: [16, 32, 16], at: [0, 0, 0], block: (x, y, z) => SOIL })`, with `const SOIL = { color: '#86572f', top: '#5fa03a' }`, makes a grid of 1 m cubes, hidden ones left out and equal neighbours merged. `block` gets the cell and returns nothing for air. Their look is `pixels` unless you give another, which is right for soil, stone, wood, leaves and sand alike; `top` is grass or snow over the sides. Use few kinds, each one colour: the texels vary it, and equal cells merge. Make each chunk its own, and count its edits in its version, so a change remakes one.
- **Solid things**: `const touched = g.collide(s.ball, SOLIDS, { bounce: 0.2 })` moves a ball `{ at, v, radius }` out of boxes, each `{ at, size, turn }`, and takes what went into them from `ball.v`. Move the ball yourself first, by less than its radius a tick. It returns `[{ box, out, speed }]`: `out` is the way the surface faces, so `touched.some(t => t.out[1] > 0.6)` is standing on something, and `speed` how hard it hit. `box` is your own object, with whatever else you keep in it. A platform that moves has a `v` too, in metres a tick like the ball's, so it pushes; to carry what stands on it, add its `v` to the ball's `at` each tick, not to its `v`. A walking character is a ball with a model over it. Draw the same boxes with `for (const b of SOLIDS) w.box(b)`; where you keep more in one, leave that out: `const { kind, ...box } = b`.
- **Rolling**: `s.turn = g.spin(s.turn, [v[2], 0, -v[0]], speed / radius)` turns a thing further about a way in the world; begin from 0.
- **`draw`** puts the score and text over the scene. `g.project([x, y, z])` gives `{ x, y, scale, shown }`: where a place is on the picture, and pixels a metre there. In `update`, `g.ground(camera, y)` is the place on the level `y` under the pointer, `g.ray(camera)` the direction from the camera through it, and `g.project([x, y, z], camera)` as above; pass them what you pass `w.camera`.
- **First person**: `mouse: 'look'`, then `s.yaw -= g.look.x * 0.0025; s.pitch = Math.max(-1.5, Math.min(1.5, s.pitch - g.look.y * 0.0025))`. The way ahead is `[-Math.sin(s.yaw) * Math.cos(s.pitch), Math.sin(s.pitch), -Math.cos(s.yaw) * Math.cos(s.pitch)]`; add it to the eye for `w.camera`'s `look`, and step along it to find the block or thing aimed at.
- Thousands of objects are fine. Put what stands still in `w.fixed`, so only what moves is sent.

## Check it

`./game check` presses everything for 40 seconds. `./game play` reports the same mistakes as it goes. A line that starts `FIX` names a bug: an error with its line, `NaN` in the state, text cut off or drawn over other text, a run that cannot be repeated.

`./game play` takes steps with `;` between them. Hold controls for a number of ticks: `right 60`, `right+jump 12`. A control alone is a tap: `jump`. A key's own name works too: `KeyR`. Also `wait 30`, `tap 200,90`, `point 200,90`, `look 200,0`, `until s.over`, `until [right] s.player.x > 900` (holding right), `expect s.lives === 3`, `print s.enemies[0]`, `do s.level = 3` (sets up a moment) and `shot name`. Several shots make one picture.

For a bot, or a drive with quotes in it, write a file and run `./game play bot.js`, which leaves its shots in `shots/bot.png`. **The random player seldom gets past the opening, so write a bot for any game with levels, waves or an end**: it shows whether each can be won, and finds the mistakes there:

```js
export default player => {
  for (const seed of [1, 2, 3]) {
    player.again(seed);                                                   // a new run with other chance
    player.until(s => s.over || s.won, s => s.x < s.goal ? 'right+jump' : 'right', 3600);   // controls for each tick, from the state
    player.print('seed', seed, 'won', player.s.won, 'score', player.s.score);
  }
  player.again(); player.s.level = 3; player.hold('right', 60, { look: { x: 40, y: 0 } }); player.shot('level 3');
  player.expect(player.s.lives === 3, 'lost no life');
};
```

The player has `s`, `g`, `tick`, `again(seed, { portrait: true })`, `hold(controls, ticks, { move, aim, look, pointer })`, `press(controls)`, `tap(x, y)`, `point(x, y)`, `until(done, play, most)`, which says whether it was done, `print`, `expect(held, text)` and `shot(label)`. For each tick `play` returns controls, or `{ hold, move: { x, y }, aim: { x, y }, look, pointer: { x, y, down } }`, where `move` and `aim` are sticks. A control held in two calls in a row stays down; `press` lets go first.
