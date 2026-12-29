// A ball against boxes: what most 3D games need of physics.
import { rotate, turned } from './view.mjs';

/** Where a ball is in a box, as the way out of it and how deep it is; undefined where they are apart. */
function meets({ at, radius }, { at: middle, size, turn }) {
  const half = typeof size === 'number' ? [size / 2, size / 2, size / 2] : size.map(n => n / 2), away = at.map((n, i) => n - middle[i]);
  if (Math.hypot(...away) >= Math.hypot(...half) + radius) return undefined;
  const spin = turn && turned(turn), own = spin ? rotate([-spin[0], -spin[1], -spin[2], spin[3]], away) : away;
  const gap = own.map((n, i) => n - Math.max(-half[i], Math.min(half[i], n))), far = Math.hypot(...gap);
  if (far >= radius) return undefined;
  let out, deep = radius - far;
  if (far > 1e-9) out = gap.map(n => n / far);
  else {
    // The middle is inside: the nearest face is the way out.
    const left = own.map((n, i) => half[i] - Math.abs(n)), axis = left.indexOf(Math.min(...left));
    out = [0, 1, 2].map(i => i === axis ? Math.sign(own[i]) || 1 : 0); deep = radius + left[axis];
  }
  return { out: spin ? rotate(spin, out) : out, deep };
}

/** Moves `ball`, `{ at, v, radius }`, out of `boxes`, each `{ at, size, turn, v }`, and takes from `ball.v` what went into
 * them, or turns `bounce` of it back. Returns what it touched, as `{ box, out, speed }`: the way out, and how hard it hit. */
export function collide(ball, boxes, { bounce = 0 } = {}) {
  const touched = new Map();
  // The deepest first, a few times over, so a corner's two walls both hold.
  for (let pass = 0; pass < 6; pass++) {
    let worst;
    for (const box of boxes) { const met = meets(ball, box); if (met && met.deep > (worst?.deep ?? 1e-7)) worst = { ...met, box }; }
    if (!worst) break;
    const { box, out, deep } = worst, into = ball.v.reduce((sum, n, i) => sum + (n - (box.v?.[i] ?? 0)) * out[i], 0);
    for (let i = 0; i < 3; i++) {
      ball.at[i] += out[i] * deep;
      if (into < 0) ball.v[i] -= out[i] * into * (1 + bounce);
    }
    if (!touched.has(box)) touched.set(box, { box, out, speed: Math.max(0, -into) });
  }
  return [...touched.values()];
}
