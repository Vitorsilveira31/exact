// Draws a scene on the CPU with the stage's own lights, finishes and shapes, so a 3D game is
// seen where there is no GPU. It leaves out what only polish needs: occlusion, bloom and clouds.
import { PUFF, SEEN_THROUGH, WORDS } from './scene.mjs';

const SHADOW = 1024, REACH = 34, NEAR = 0.05, CLEAR = 0.3, LIGHT = 13;

/** The lights, finishes and shapes a stage wrote, with a game's own shapes after them. */
export function stockOf(bytes, own = []) {
  const line = bytes.indexOf(10), table = JSON.parse(new TextDecoder().decode(bytes.subarray(0, line))), view = new DataView(bytes.buffer, bytes.byteOffset + line + 1);
  let at = 0;
  const u32 = () => { at += 4; return view.getUint32(at - 4, true); }, f32 = () => { at += 4; return view.getFloat32(at - 4, true); };
  const meshes = table.shapes.map(() => {
    const corners = u32(), count = u32(), points = new Float32Array(corners * 3), normals = new Float32Array(corners * 3);
    for (let i = 0; i < corners; i++) { for (let k = 0; k < 3; k++) points[i * 3 + k] = f32(); for (let k = 0; k < 3; k++) normals[i * 3 + k] = f32(); }
    return meshOf(points, normals, Uint32Array.from({ length: count }, u32));
  });
  for (const { corners, indices } of own) meshes.push(meshOf(Float32Array.from(corners.flatMap(c => c.at)), Float32Array.from(corners.flatMap(c => c.normal)), Uint32Array.from(indices), Uint32Array.from(corners, c => c.colour)));
  return { ...table, meshes };
}
const meshOf = (points, normals, indices, colours) => {
  let far = 0;
  for (let i = 0; i < points.length; i += 3) far = Math.max(far, Math.hypot(points[i], points[i + 1], points[i + 2]));
  return { points, normals, indices, colours, far, closed: closed(points, indices) };
};
/** Whether a mesh is a skin with no hole, its triangles counterclockwise from outside, so no face that points away shows. */
function closed(points, indices) {
  const edges = new Map(), named = new Map(), name = at => { const key = [0, 1, 2].map(k => Math.round(points[at * 3 + k] * 1e5)).join(); if (!named.has(key)) named.set(key, named.size); return named.get(key); };
  let volume = 0;
  for (let i = 0; i < indices.length; i += 3) {
    const [a, b, c] = [0, 1, 2].map(k => indices[i + k]), [p, q, r] = [a, b, c].map(at => points.subarray(at * 3, at * 3 + 3));
    volume += p[0] * (q[1] * r[2] - q[2] * r[1]) + p[1] * (q[2] * r[0] - q[0] * r[2]) + p[2] * (q[0] * r[1] - q[1] * r[0]);
    for (const [from, to] of [[a, b], [b, c], [c, a]].map(edge => edge.map(name))) if (from !== to) {
      const back = `${to} ${from}`, left = edges.get(back);
      if (left === 1) edges.delete(back); else if (left) edges.set(back, left - 1); else { const key = `${from} ${to}`; edges.set(key, (edges.get(key) ?? 0) + 1); }
    }
  }
  return !edges.size && volume > 0;
}

const hash = (x, y) => { const n = Math.sin(x * 127.1 + y * 311.7) * 43758.5453; return n - Math.floor(n); };
const noise = (x, y) => {
  const i = Math.floor(x), j = Math.floor(y), u = x - i, v = y - j, a = u * u * (3 - 2 * u), b = v * v * (3 - 2 * v);
  return (hash(i, j) * (1 - a) + hash(i + 1, j) * a) * (1 - b) + (hash(i, j + 1) * (1 - a) + hash(i + 1, j + 1) * a) * b;
};
const cells = (u, v, wide, high, stagger, edge) => {
  const y = v * high, row = Math.floor(y), x = u * wide + (row & 1 ? stagger : 0), column = Math.floor(x), fx = x - column, fy = y - row;
  return { tint: 0.84 + 0.26 * hash(column, row), seam: Math.min(Math.min(fx, 1 - fx) * high / wide, Math.min(fy, 1 - fy)) < edge, fy };
};
/** How much of a finish's colour a place on it shows, by the finish's number. */
/** Square texels, as the stage's pixels pattern makes them, faded where one is smaller than a pixel. */
const texels = (x, y, apart) => {
  const i = Math.floor(x * 16) & 255, j = Math.floor(y * 16) & 255, small = Math.min(1, Math.max(0, (apart * 16 - 0.7) / 1.8));
  const shade = 0.78 + 0.28 * Math.floor(hash(i, j) * 4) / 3 + 0.08 * Math.floor(hash((i >> 2) + 31, (j >> 2) + 17) * 3);
  return 1 + (shade - 1) * (1 - small * small * (3 - 2 * small));
};
const PATTERNS = {
  4: (u, v) => { const c = cells(u, v, 0.95, 1.9, 0.5, 0.05); return c.seam ? 0.72 : c.tint + 0.08 * noise(u * 7.5, v * 7.5); },
  5: (u, v) => { const c = cells(u, v, 1.45, 3.8, 0.5, 0.08); return c.seam ? 1.25 : c.tint; },
  6: (u, v) => { const c = cells(u, v, 0.65, 3.4, 0.4, 0.05); return c.seam ? 0.45 : c.tint * (0.88 + 0.24 * noise(u * 1.8, v * 22)); },
  7: (u, v) => { const c = cells(u, v, 2.2, 2.8, 0.5, 0.03); return c.tint * (c.seam ? 0.66 : c.fy < 0.18 ? 0.75 : 1); },
  8: (u, v) => 0.92 + 0.14 * noise(u * 1.6, v * 1.6),
  9: (u, v) => {
    const x = u * 2.4, y = v * 2.4, i = Math.floor(x), j = Math.floor(y);
    let near = 9, next = 9, tint = 1;
    for (let b = -1; b < 2; b++) for (let a = -1; a < 2; a++) {
      const far = Math.hypot(i + a + 0.14 + 0.72 * hash(i + a, j + b) - x, j + b + 0.14 + 0.72 * hash(i + a + 41.3, j + b + 289.1) - y);
      if (far < near) { next = near; near = far; tint = 0.84 + 0.28 * hash(i + a, j + b); } else if (far < next) next = far;
    }
    return next - near < 0.1 ? 0.55 : tint;
  },
  10: (u, v) => (0.88 + 0.2 * noise(u * 0.14, v * 0.14)) * (0.86 + 0.26 * noise(u * 3.75, v * 8)),
  11: (u, v) => 0.8 + 0.5 * noise(u * 1.85, v * 1.85) ** 2,
  15: texels,
  16: (x, y, apart) => { const small = Math.min(1, Math.max(0, (apart - 0.7) / 1.8)); return 1 + ((Math.floor(x) + Math.floor(y)) & 1 ? 0.12 : -0.28) * (1 - small * small * (3 - 2 * small)); },
};

const poly = new Float64Array(5 * 5), flat = new Float64Array(5 * 5);

/** Fills a mesh's triangles into a depth buffer, whose depth is 1 / distance, or falls evenly with distance where
 * `focal` is 0. `outer` leaves out what faces away: 1 where the axes are a camera's, -1 where they are the sun's, whose
 * third runs the other way. `keep` takes each pixel that wins, its triangle, and the weights of its first two corners. */
function fill(clip, indices, width, height, depth, focal, texel, outer, keep) {
  for (let i = 0; i < indices.length; i += 3) {
    let count = 0;
    // Clip against the near plane. A corner is its x, y, z before the camera and those two weights.
    for (let k = 0; k < 3; k++) {
      const next = k === 2 ? 0 : k + 1, a = indices[i + k] * 3, b = indices[i + next] * 3, za = clip[a + 2], zb = clip[b + 2], from = za > NEAR, into = zb > NEAR;
      for (let step = 0; step < 2; step++) {
        if (step ? from === into : !from) continue;
        const t = step ? (NEAR - za) / (zb - za) : 0, o = count++ * 5;
        poly[o] = clip[a] + (clip[b] - clip[a]) * t; poly[o + 1] = clip[a + 1] + (clip[b + 1] - clip[a + 1]) * t; poly[o + 2] = za + (zb - za) * t;
        poly[o + 3] = (k === 0 ? 1 - t : 0) + (next === 0 ? t : 0); poly[o + 4] = (k === 1 ? 1 - t : 0) + (next === 1 ? t : 0);
      }
    }
    if (count < 3) continue;
    for (let o = 0; o < count * 5; o += 5) {
      const z = poly[o + 2], scale = focal ? focal / z : texel;
      flat[o] = width / 2 + poly[o] * scale; flat[o + 1] = height / 2 - poly[o + 1] * scale; flat[o + 2] = focal ? 1 / z : 1 - z / 1000;
    }
    for (let q = 5; q + 5 < count * 5; q += 5) {
      const r = q + 5, px = flat[0], py = flat[1], qx = flat[q], qy = flat[q + 1], rx = flat[r], ry = flat[r + 1], area = (qx - px) * (ry - py) - (rx - px) * (qy - py);
      if (outer ? area * outer > -1e-9 : area > -1e-9 && area < 1e-9) continue;
      const pw = flat[2], qw = flat[q + 2], rw = flat[r + 2], over = 1 / area;
      const left = Math.max(0, Math.ceil(Math.min(px, qx, rx) - 0.5)), right = Math.min(width - 1, Math.floor(Math.max(px, qx, rx) - 0.5)), top = Math.max(0, Math.ceil(Math.min(py, qy, ry) - 0.5)), bottom = Math.min(height - 1, Math.floor(Math.max(py, qy, ry) - 0.5));
      const du = (qy - ry) * over, dv = (ry - py) * over;
      for (let y = top; y <= bottom; y++) {
        const cy = y + 0.5, cx = left + 0.5;
        let u = ((qx - cx) * (ry - cy) - (rx - cx) * (qy - cy)) * over, v = ((rx - cx) * (py - cy) - (px - cx) * (ry - cy)) * over, spot = y * width + left;
        // Only the part of the row where all three weights can be positive, and a pixel more for rounding.
        const t0 = 1 - u - v, dt = -du - dv;
        let first = 0, last = right - left;
        for (let side = 0; side < 3; side++) {
          const at = side === 0 ? u : side === 1 ? v : t0, step = side === 0 ? du : side === 1 ? dv : dt;
          if (step > 0) first = Math.max(first, Math.ceil(-at / step) - 1); else if (step < 0) last = Math.min(last, Math.floor(-at / step) + 1); else if (at < 0) last = -1;
        }
        u += du * first; v += dv * first; spot += first;
        for (let x = first; x <= last; x++, u += du, v += dv, spot++) {
          const t = 1 - u - v;
          if (u < 0 || v < 0 || t < 0) continue;
          const w = u * pw + v * qw + t * rw;
          if (w <= depth[spot]) continue;
          depth[spot] = w;
          if (keep) keep(spot, i, (u * pw * poly[3] + v * qw * poly[q + 3] + t * rw * poly[r + 3]) / w, (u * pw * poly[4] + v * qw * poly[q + 4] + t * rw * poly[r + 4]) / w);
        }
      }
    }
  }
}

/** A light with what the game set of its air. */
const airy = (light, { sky, horizon, ground, sun, from, fog }) => {
  const bright = way => way.map(n => n / 2 ** light.exposure);
  return { ...light, ...(sky && { zenith: bright(sky) }), ...(horizon && { horizon: bright(horizon), duskStrength: 0 }), ...(ground && { ground: bright(ground) }), ...(sun && { sunColour: sun }), ...(from && { sun: from.map(n => -n) }), ...(fog && { fog: [0, 0, 0], lost: fog }) };
};

const unitOf = ([x, y, z]) => { const far = Math.hypot(x, y, z) || 1; return [x / far, y / far, z / far]; };

/** The picture of a scene, as bytes of red, green, blue and alpha, and how many of its objects show in it. */
export function render(scene, stock, width, height, tall = 1) {
  const { view, lamps } = scene, light = airy(stock.lights[scene.light], scene.air), unit = 2 ** light.exposure, focal = view.reach * height / 2 / tall;
  const { right, up, back, at: eye } = view, sun = unitOf(light.sun), fillWay = unitOf(light.fill), { zenith, horizon, ground } = light;
  const things = [], puffs = [];
  for (const { count, words, floats } of scene.parts()) for (let n = 0; n < count; n++) {
    const i = n * WORDS;
    if ((words[i] & 255) === PUFF) { puffs.push({ at: floats.subarray(i + 3, i + 6), size: floats[i + 10], word: words[i + 1], glow: floats[i + 2] }); continue; }
    const mesh = stock.meshes[words[i] & 255], [x, y, z, w, sx, sy, sz] = floats.subarray(i + 6, i + 13);
    const spin = [1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w), 2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w), 2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)];
    const number = words[i] >>> 8 & 255, clear = number >= SEEN_THROUGH, look = number % SEEN_THROUGH, finish = stock.finishes[look], word = words[i + 1], own = word >>> 24;
    const base = [0, 8, 16].map((by, k) => own ? ((word >>> by & 255) / 255) ** 2.2 : finish.base[k]);
    things.push({ mesh, outer: mesh.closed && sx * sy * sz > 0, look, finish, base, clear, alpha: own / 255, glow: floats[i + 2] / unit, at: floats.subarray(i + 3, i + 6), spin, size: [sx, sy, sz], far: mesh.far * Math.max(Math.abs(sx), Math.abs(sy), Math.abs(sz)) });
  }
  /** A thing's corners from an origin along three axes. */
  const through = ({ mesh: { points }, spin, size, at }, origin, [ax, ay, az]) => {
    const out = new Float32Array(points.length), m = new Float64Array(12);
    [ax, ay, az].forEach((axis, row) => {
      for (let k = 0; k < 3; k++) m[row * 4 + k] = (axis[0] * spin[k] + axis[1] * spin[3 + k] + axis[2] * spin[6 + k]) * size[k];
      m[row * 4 + 3] = axis[0] * (at[0] - origin[0]) + axis[1] * (at[1] - origin[1]) + axis[2] * (at[2] - origin[2]);
    });
    for (let i = 0; i < points.length; i += 3) {
      const a = points[i], b = points[i + 1], c = points[i + 2];
      out[i] = m[0] * a + m[1] * b + m[2] * c + m[3]; out[i + 1] = m[4] * a + m[5] * b + m[6] * c + m[7]; out[i + 2] = m[8] * a + m[9] * b + m[10] * c + m[11];
    }
    return out;
  };
  const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];

  // The sun's map covers what lies ahead of the camera.
  const side = Math.abs(sun[1]) > 0.99 ? [1, 0, 0] : unitOf([sun[2], 0, -sun[0]]), rise = [sun[1] * side[2] - sun[2] * side[1], sun[2] * side[0] - sun[0] * side[2], sun[0] * side[1] - sun[1] * side[0]];
  const ahead = Math.min(REACH * 0.7, Math.hypot(...view.look.map((n, i) => n - eye[i]))), source = eye.map((n, i) => n - back[i] * ahead - sun[i] * 200), texel = SHADOW / (2 * REACH), map = new Float32Array(SHADOW * SHADOW);
  for (const thing of things) if (!thing.clear && thing.look !== LIGHT) {
    const to = [0, 1, 2].map(k => thing.at[k] - source[k]);
    if (Math.abs(dot(to, side)) < REACH + thing.far && Math.abs(dot(to, rise)) < REACH + thing.far) fill(through(thing, source, [side, rise, sun]), thing.mesh.indices, SHADOW, SHADOW, map, 0, texel, thing.outer ? -1 : 0);
  }
  const sunlit = (x, y, z) => {
    const a = x - source[0], b = y - source[1], c = z - source[2], u = SHADOW / 2 - 0.5 + (a * side[0] + b * side[1] + c * side[2]) * texel, v = SHADOW / 2 - 0.5 - (a * rise[0] + b * rise[1] + c * rise[2]) * texel, own = 1 - (a * sun[0] + b * sun[1] + c * sun[2] - 0.05) / 1000;
    const i = Math.floor(u), j = Math.floor(v), s = u - i, t = v - j, spot = j * SHADOW + i;
    if (i < 0 || j < 0 || i >= SHADOW - 1 || j >= SHADOW - 1) return 1;
    return ((map[spot] <= own ? 1 - s : 0) + (map[spot + 1] <= own ? s : 0)) * (1 - t) + ((map[spot + SHADOW] <= own ? 1 - s : 0) + (map[spot + SHADOW + 1] <= own ? s : 0)) * t;
  };

  // One pixel's work, in scratch numbers: the place, the way it faces, the way to the eye, its colour, and the light it sends.
  let px = 0, py = 0, pz = 0, nx = 0, ny = 0, nz = 0, vx = 0, vy = 0, vz = 0, facing = 0, rough = 0, metallic = 0, apart = 0;
  const base = [0, 0, 0], out = [0, 0, 0], picture = new Float32Array(width * height * 3);
  const beam = (lx, ly, lz, colour, lux) => {
    const nl = nx * lx + ny * ly + nz * lz;
    if (nl <= 0 || lux <= 0) return;
    const hx = lx + vx, hy = ly + vy, hz = lz + vz, size = Math.sqrt(hx * hx + hy * hy + hz * hz) || 1, nh = Math.max(0, (nx * hx + ny * hy + nz * hz) / size), k = 1 - Math.max(0, (vx * hx + vy * hy + vz * hz) / size);
    const a2 = rough * rough, d = nh * nh * (a2 - 1) + 1, gloss = a2 / (Math.PI * d * d) * 0.5 / (nl * Math.sqrt(facing * facing * (1 - a2) + a2) + facing * Math.sqrt(nl * nl * (1 - a2) + a2)), edge = k * k * k * k * k;
    for (let c = 0; c < 3; c++) { const f0 = 0.04 + (base[c] - 0.04) * metallic; out[c] += ((1 - metallic) * 0.94 * base[c] / Math.PI + gloss * (f0 + (1 - f0) * edge)) * colour[c] * lux * nl; }
  };
  const shade = (thing, tint) => {
    const { finish, look } = thing;
    for (let c = 0; c < 3; c++) { base[c] = thing.base[c] * (tint >>> c * 8 & 255) / 255; out[c] = 0; }
    if (look === LIGHT) { for (let c = 0; c < 3; c++) out[c] = base[c] * thing.glow; return; }
    const pattern = PATTERNS[look], ax = Math.abs(nx), ay = Math.abs(ny), az = Math.abs(nz);
    if (pattern) { const shown = ay > ax && ay > az ? pattern(px, pz, apart) : ax > az ? pattern(pz, py, apart) : pattern(px, py, apart); for (let c = 0; c < 3; c++) base[c] *= shown; }
    metallic = finish.metallic; rough = Math.max(0.045, finish.roughness) ** 2; facing = Math.max(1e-4, nx * vx + ny * vy + nz * vz);
    if (nx * sun[0] + ny * sun[1] + nz * sun[2] < 0) beam(-sun[0], -sun[1], -sun[2], light.sunColour, light.sunLux * sunlit(px + nx * 0.05, py + ny * 0.05, pz + nz * 0.05));
    beam(-fillWay[0], -fillWay[1], -fillWay[2], light.fillColour, light.fillLux);
    for (const lamp of lamps) {
      const x = lamp.at[0] - px, y = lamp.at[1] - py, z = lamp.at[2] - pz, far = Math.sqrt(x * x + y * y + z * z);
      if (far < lamp.reach) beam(x / far, y / far, z / far, lamp.colour, lamp.power / unit * (1 - (far / lamp.reach) ** 4) ** 2 / Math.max(far * far, 0.01));
    }
    const over = 0.5 + 0.5 * ny, bounce = Math.max(-1, Math.min(1, 2 * facing * ny - vy)), high = Math.sqrt(Math.abs(bounce)), far = bounce >= 0 ? zenith : ground, k = 1 - facing, edge = k * k * k * k * k * (1 - finish.roughness), rim = light.rimStrength * k * k * k * over;
    for (let c = 0; c < 3; c++) {
      const around = ground[c] + ((zenith[c] + horizon[c]) / 2 - ground[c]) * over, mirror = horizon[c] + (far[c] - horizon[c]) * high, f0 = 0.04 + (base[c] - 0.04) * metallic;
      out[c] += ((1 - metallic) * 0.95 * base[c] * around + (mirror + (around - mirror) * finish.roughness) * (f0 + (1 - f0) * edge)) * light.ambient + light.rim[c] * rim + base[c] * thing.glow;
    }
  };

  const layer = chosen => {
    const depth = new Float32Array(width * height), who = new Int32Array(width * height), normals = new Float32Array(width * height * 3), tints = new Uint32Array(width * height), forward = back.map(n => -n), wide = Math.hypot(width / 2 / focal, 1);
    things.forEach((thing, id) => {
      if (thing.clear !== chosen) return;
      const to = [0, 1, 2].map(k => thing.at[k] - eye[k]), deep = dot(to, forward);
      if (deep < -thing.far || Math.abs(dot(to, right)) - deep * width / 2 / focal > thing.far * wide) return;
      const { mesh: { indices, normals: from, colours }, spin, size } = thing, tx = size[1] * size[2], ty = size[0] * size[2], tz = size[0] * size[1];
      fill(through(thing, eye, [right, up, forward]), indices, width, height, depth, focal, 0, thing.outer && deep > thing.far + NEAR ? 1 : 0, (spot, i, u, v) => {
        const a = indices[i] * 3, b = indices[i + 1] * 3, c = indices[i + 2] * 3, t = 1 - u - v;
        const x = (from[a] * u + from[b] * v + from[c] * t) * tx, y = (from[a + 1] * u + from[b + 1] * v + from[c + 1] * t) * ty, z = (from[a + 2] * u + from[b + 2] * v + from[c + 2] * t) * tz;
        who[spot] = id; tints[spot] = colours ? colours[indices[i]] : 0xffffffff;
        normals[spot * 3] = spin[0] * x + spin[1] * y + spin[2] * z; normals[spot * 3 + 1] = spin[3] * x + spin[4] * y + spin[5] * z; normals[spot * 3 + 2] = spin[6] * x + spin[7] * y + spin[8] * z;
      });
    });
    return { depth, who, normals, tints };
  };
  const solid = layer(false), glass = things.some(thing => thing.clear) && layer(true), [density, falloff, floor] = light.fog, lost = light.lost ?? Infinity;
  for (let y = 0, spot = 0; y < height; y++) for (let x = 0; x < width; x++, spot++) {
    const across = (x + 0.5 - width / 2) / focal, down = (y + 0.5 - height / 2) / focal, wx = right[0] * across - up[0] * down - back[0], wy = right[1] * across - up[1] * down - back[1], wz = right[2] * across - up[2] * down - back[2], long = Math.sqrt(wx * wx + wy * wy + wz * wz);
    vx = -wx / long; vy = -wy / long; vz = -wz / long;
    for (const from of [solid, glass]) {
      if (!from || (from === glass && glass.depth[spot] <= solid.depth[spot])) continue;
      if (from.depth[spot]) {
        const thing = things[from.who[spot]], far = 1 / from.depth[spot], n = spot * 3;
        px = eye[0] + wx * far; py = eye[1] + wy * far; pz = eye[2] + wz * far; nx = from.normals[n]; ny = from.normals[n + 1]; nz = from.normals[n + 2];
        const size = (nx * vx + ny * vy + nz * vz < 0 ? -1 : 1) / (Math.sqrt(nx * nx + ny * ny + nz * nz) || 1);
        nx *= size; ny *= size; nz *= size;
        apart = far * long / focal;
        shade(thing, from.tints[spot]);
        const k = Math.max(-80, falloff * (py - eye[1])), fog = 1 - Math.exp(-density * Math.exp(-falloff * (eye[1] - floor)) * far * long * (Math.abs(k) > 1e-4 ? (1 - Math.exp(-k)) / k : 1)), alpha = from === glass ? thing.alpha : 1;
        const hidden = Math.max(fog, Math.min(1, Math.max(0, (far * long / lost - CLEAR) / (1 - CLEAR))));
        for (let c = 0; c < 3; c++) { const said = out[c] + (horizon[c] - out[c]) * hidden; picture[n + c] += (said - picture[n + c]) * alpha; }
      } else {
        const high = Math.sqrt(Math.abs(vy)), to = vy <= 0 ? zenith : ground, dusk = light.duskStrength * Math.exp(-Math.abs(vy) * 6), disc = vx * sun[0] + vy * sun[1] + vz * sun[2] > Math.cos(light.disc * 2.5);
        for (let c = 0; c < 3; c++) picture[spot * 3 + c] = disc ? light.sunColour[c] * 60000 : horizon[c] + (to[c] - horizon[c]) * high + light.dusk[c] * dusk;
      }
    }
  }

  // Soft round puffs, the farthest first, each lit as smoke is or adding its glow.
  const deep = ({ at }) => -dot([0, 1, 2].map(k => at[k] - eye[k]), back);
  for (const puff of puffs.filter(puff => deep(puff) > NEAR).sort((a, b) => deep(b) - deep(a))) {
    const { at, size, word, glow } = puff, far = deep(puff), to = [0, 1, 2].map(k => at[k] - eye[k]), x = width / 2 + dot(to, right) / far * focal, y = height / 2 - dot(to, up) / far * focal, wide = size / 2 / far * focal;
    const alpha = (word >>> 24) / 255, colour = [0, 8, 16].map((by, c) => ((word >>> by & 255) / 255) ** 2.2 * (glow ? glow / unit : light.haze[c]));
    for (let row = Math.max(0, Math.floor(y - wide)); row < Math.min(height, y + wide); row++) for (let across = Math.max(0, Math.floor(x - wide)); across < Math.min(width, x + wide); across++) {
      const r2 = ((across + 0.5 - x) ** 2 + (row + 0.5 - y) ** 2) / (wide * wide), spot = row * width + across;
      if (r2 >= 1 || solid.depth[spot] * far > 1) continue;
      const edge = Math.min(1, (1 - r2) / 0.85), shown = alpha * Math.exp(-r2 * 3.4) * edge * edge * (3 - 2 * edge);
      for (let c = 0; c < 3; c++) picture[spot * 3 + c] += (colour[c] - (glow ? 0 : picture[spot * 3 + c])) * shown;
    }
  }

  const bytes = new Uint8ClampedArray(width * height * 4), { contrast, saturation, lift, gain } = light;
  for (let i = 0; i < width * height; i++) {
    const r = (picture[i * 3] * unit - 0.5) * contrast + 0.5, g = (picture[i * 3 + 1] * unit - 0.5) * contrast + 0.5, b = (picture[i * 3 + 2] * unit - 0.5) * contrast + 0.5, grey = 0.2126 * r + 0.7152 * g + 0.0722 * b;
    for (let c = 0; c < 3; c++) {
      const n = Math.max(0, (grey + ((c ? c === 1 ? g : b : r) - grey) * saturation + lift) * gain), toned = Math.min(1, n * (2.51 * n + 0.03) / (n * (2.43 * n + 0.59) + 0.14));
      bytes[i * 4 + c] = 255 * (toned <= 0.0031308 ? toned * 12.92 : 1.055 * toned ** (1 / 2.4) - 0.055);
    }
    bytes[i * 4 + 3] = 255;
  }
  return { bytes, seen: new Set(solid.who.filter((_, spot) => solid.depth[spot])).size + (glass ? 1 : 0) + puffs.length };
}
