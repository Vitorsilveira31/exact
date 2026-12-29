// Turns, directions and cameras, as plain arrays of numbers.

export class GameError extends Error { name = 'GameError'; }

export const multiply = ([ax, ay, az, aw], [bx, by, bz, bw]) => [aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx, aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz];
export const rotate = ([x, y, z, w], [a, b, c]) => {
  const tx = 2 * (y * c - z * b), ty = 2 * (z * a - x * c), tz = 2 * (x * b - y * a);
  return [a + w * tx + y * tz - z * ty, b + w * ty + z * tx - x * tz, c + w * tz + x * ty - y * tx];
};
/** A turn as a quaternion: a number is about y; three are about x, then y, then z of the turned object; four are one already. */
export const turned = turn => {
  if (!turn) return [0, 0, 0, 1];
  if (turn.length === 4) return turn;
  if (typeof turn === 'number') return [0, Math.sin(turn / 2), 0, Math.cos(turn / 2)];
  const [x, y, z] = turn.map(angle => angle / 2), about = (at, angle) => [0, 1, 2].map(i => i === at ? Math.sin(angle) : 0).concat(Math.cos(angle));
  return multiply(multiply(about(0, x), about(1, y)), about(2, z));
};
export const minus = (a, b) => [a[0] - b[0], a[1] - b[1], a[2] - b[2]];
export const cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
export const unit = a => { const far = Math.hypot(...a) || 1; return a.map(n => n / far); };
/** The turn that takes y to a direction. */
export const along = way => {
  const [x, y, z] = unit(way);
  if (y < -0.999999) return [1, 0, 0, 0];
  const far = Math.hypot(z, x, 1 + y);
  return [z / far, 0, -x / far, (1 + y) / far];
};

/** A turn, and then a further one by an angle about a way in the world, as four numbers. */
export const spun = (turn, way, angle) => {
  const half = angle / 2, made = multiply([...unit(way).map(n => n * Math.sin(half)), Math.cos(half)], turned(turn)), size = Math.hypot(...made);
  return made.map(n => n / size);
};

/** A camera as its three axes and how much of the height a metre fills one metre away. */
export function viewOf({ at = [0, 4, 10], look = [0, 0, 0], up = [0, 1, 0], fov = 60 } = {}) {
  const back = unit(minus(at, look)), right = unit(cross(Math.abs(dot(unit(up), back)) > 0.9999 ? [0, 0, -1] : up, back));
  return { at, look, fov, right, up: cross(back, right), back, reach: 1 / Math.tan(fov * Math.PI / 360) };
}
/** Where a place falls on a picture, how many pixels a metre is there, and whether the camera faces it. */
export function projected(view, place, width, height) {
  const to = minus(place, view.at), depth = -dot(to, view.back), scale = view.reach * height / 2 / Math.max(depth, 1e-3);
  const x = width / 2 + dot(to, view.right) * scale, y = height / 2 - dot(to, view.up) * scale;
  return { x, y, scale, shown: depth > 0.05 && x >= 0 && x <= width && y >= 0 && y <= height };
}
/** The way from a camera through a place on its picture. */
export function rayOf(view, { x, y }, width, height) {
  const across = (x - width / 2) / (view.reach * height / 2), down = (y - height / 2) / (view.reach * height / 2);
  return unit([0, 1, 2].map(i => view.right[i] * across - view.up[i] * down - view.back[i]));
}
