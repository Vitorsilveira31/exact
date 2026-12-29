// What the CPU picture reads of a built stage, in small, so its tests build none.
import { LOOKS, STOCK } from '../scene.mjs';

/** A stage's own numbers in small: one flat light, plain finishes, and a cube for every shape. */
export const stockBytes = (() => {
  const light = { sun: [0, -1, 0], sunColour: [1, 1, 1], sunLux: 3, fill: [0, 0, -1], fillColour: [1, 1, 1], fillLux: 0, zenith: [0.1, 0.1, 0.1], horizon: [0.1, 0.1, 0.1], ground: [0.1, 0.1, 0.1], disc: 0, ambient: 1, fog: [0, 0, 0], rim: [0, 0, 0], rimStrength: 0, dusk: [0, 0, 0], duskStrength: 0, haze: [1, 1, 1], exposure: 0, contrast: 1, saturation: 1, lift: 0, gain: 1 };
  const words = [], real = new Float32Array(1), bits = new Uint32Array(real.buffer), f32 = n => { real[0] = n; words.push(bits[0]); };
  for (let shape = 0; shape < STOCK; shape++) {
    words.push(24, 36);
    for (const axis of [0, 1, 2]) for (const side of [-1, 1]) for (const [a, b] of [[-1, -1], [1, -1], [1, 1], [-1, 1]]) {
      const point = [0, 0, 0];
      point[axis] = side / 2; point[(axis + 1) % 3] = a / 2; point[(axis + 2) % 3] = b / 2;
      point.forEach(f32); [0, 1, 2].forEach(k => f32(k === axis ? side : 0));
    }
    for (let face = 0; face < 6; face++) words.push(...[0, 1, 2, 0, 2, 3].map(n => face * 4 + n));
  }
  const table = JSON.stringify({ lights: Array(5).fill(light), finishes: Array(LOOKS.length * 2).fill({ base: [0.5, 0.5, 0.5], metallic: 0, roughness: 1 }), shapes: Array(STOCK).fill('cube') });
  return new Uint8Array([...new TextEncoder().encode(`${table}\n`), ...new Uint8Array(Uint32Array.from(words).buffer)]);
})();
