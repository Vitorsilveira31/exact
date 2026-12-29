// A grid of one-metre blocks as few boxes: equal neighbours become one, and what nothing can see is left out.

/** How deep a block's own `top` colour is, in metres. */
const TOP = 0.2;

/** Calls `box(cell, at, size, top)` for each box of a grid, places counted from its corner. `block(x, y, z)` gives a
 * cell or nothing, and is asked about the cells one step outside too; `clear(cell)` says which are see-through. */
export function boxesOf([width, height, depth], block, clear, box) {
  const wide = width + 2, tall = height + 2, all = wide * tall * (depth + 2), up = wide, over = wide * tall, kinds = [null], known = new Map(), cells = new Uint16Array(all);
  const outside = (n, size) => n < 0 || n >= size;
  for (let z = -1; z <= depth; z++) for (let y = -1; y <= height; y++) for (let x = -1; x <= width; x++) {
    if (outside(x, width) + outside(y, height) + outside(z, depth) > 1) continue; // An edge's neighbour hides nothing.
    const said = block(x, y, z);
    if (!said) continue;
    const cell = typeof said === 'object' ? said : { color: said }, key = JSON.stringify(cell);
    if (!known.has(key)) { known.set(key, kinds.length); kinds.push({ cell, clear: clear(cell) }); }
    cells[x + 1 + wide * (y + 1) + over * (z + 1)] = known.get(key);
  }
  // Each seen cell's face: its kind twice, and one more where its own top shows. Hidden cells have none.
  const faces = new Uint32Array(all), open = (at, from) => !cells[at] || (kinds[cells[at]].clear && cells[at] !== from), place = (x, y, z) => x + 1 + wide * (y + 1) + over * (z + 1);
  const each = body => { for (let y = 0; y < height; y++) for (let z = 0; z < depth; z++) for (let x = 0; x < width; x++) body(x, y, z, place(x, y, z)); };
  each((x, y, z, at) => {
    const kind = cells[at];
    if (kind && [1, -1, up, -up, over, -over].some(step => open(at + step, kind))) faces[at] = kind * 2 + (kinds[kind].cell.top && open(at + up, kind) ? 1 : 0);
  });
  const done = new Uint8Array(all);
  each((x, y, z, at) => {
    const face = faces[at];
    if (!face || done[at]) return;
    const kind = kinds[face >> 1], topped = face & 1, joins = to => (faces[to] === face && !done[to]) || (!kind.clear && cells[to] && !faces[to] && !kinds[cells[to]].clear);
    const row = (from, count, step) => { for (let i = 0; i < count; i++) if (!joins(from + i * step)) return false; return true; };
    let w = 1, d = 1, h = 1;
    while (x + w < width && joins(at + w)) w++;
    while (z + d < depth && row(at + d * over, w, 1)) d++;
    const layer = from => { for (let k = 0; k < d; k++) if (!row(from + k * over, w, 1)) return false; return true; };
    if (!topped) while (y + h < height && layer(at + h * up)) h++;
    for (let k = 0; k < d; k++) for (let j = 0; j < h; j++) for (let i = 0; i < w; i++) done[at + i + j * up + k * over] = 1;
    box(kind.cell, [x, y, z], [w, topped ? 1 - TOP : h, d], false);
    if (topped) box(kind.cell, [x, y + 1 - TOP, z], [w, TOP, d], true);
  });
}
