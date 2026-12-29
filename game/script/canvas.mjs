// A canvas on the CPU, so a game is seen where there is no browser, window or GPU.
const { createCanvas, DOMMatrix, Image, ImageData, Path2D } = await import('@napi-rs/canvas').catch(() => { throw Error(`the canvas that draws the pictures is not here for ${process.platform} on ${process.arch}; fix: run bun install${import.meta.dir.endsWith('.engine') ? ' --cwd .engine, once, in the game\'s folder' : ' in the engine'}`); });

/** What a drawing may name besides its context. A page has these already. */
export function lend(refuse) {
  globalThis.Path2D ??= Path2D;
  globalThis.DOMMatrix ??= DOMMatrix;
  globalThis.Image ??= Image;
  globalThis.OffscreenCanvas ??= class { constructor(w, h) { return createCanvas(w, h); } };
  const element = tag => tag === 'canvas' ? createCanvas(300, 150) : refuse(`the game makes a <${tag}>`, 'draw it with ctx; a game has no page');
  globalThis.document ??= new Proxy({ createElement: element }, { get: (made, name) => name in made ? made[name] : refuse(`the game reads document.${String(name)}`, 'draw with ctx, read g.down and g.pointer, and keep records in g.saved; a game has no page') });
}

export const layer = (w, h) => createCanvas(w, h);
/** A canvas holding a picture's bytes. */
export const painted = (bytes, w, h) => { const made = createCanvas(w, h); made.getContext('2d').putImageData(new ImageData(bytes, w, h), 0, 0); return made; };

/** Watches the text a frame draws: what an edge cuts off, and what one line covers of another. */
export function watched(ctx, width, height, found = new Map(), when = () => '') {
  let texts = [], path = null;
  const note = (key, text) => { if (!found.has(key)) found.set(key, `${text}${when()}`); };
  const box = (x, y, w, h) => {
    const m = ctx.getTransform(), at = [[x, y], [x + w, y], [x, y + h], [x + w, y + h]].map(([px, py]) => [m.a * px + m.c * py + m.e, m.b * px + m.d * py + m.f]);
    const xs = at.map(p => p[0]), ys = at.map(p => p[1]);
    return { left: Math.min(...xs), right: Math.max(...xs), top: Math.min(...ys), bottom: Math.max(...ys) };
  };
  const area = b => Math.max(0, b.right - b.left) * Math.max(0, b.bottom - b.top);
  const cross = (a, b) => ({ left: Math.max(a.left, b.left), right: Math.min(a.right, b.right), top: Math.max(a.top, b.top), bottom: Math.min(a.bottom, b.bottom) });
  // A solid shape hides the lines under it.
  const cover = shape => { if (ctx.globalAlpha > 0.5) texts = texts.filter(text => area(cross(text.box, shape)) < area(text.box) * 0.7); };
  const { fillText, strokeText, fillRect, fill, beginPath, rect, roundRect, clearRect } = ctx;
  ctx.beginPath = (...a) => { path = null; return beginPath.apply(ctx, a); };
  ctx.rect = (x, y, w, h) => { path = box(x, y, w, h); return rect.call(ctx, x, y, w, h); };
  ctx.roundRect = (x, y, w, h, r) => { path = box(x, y, w, h); return roundRect.call(ctx, x, y, w, h, r); };
  ctx.fill = (...a) => { if (path) cover(path); return fill.apply(ctx, a); };
  ctx.fillRect = (x, y, w, h) => { cover(box(x, y, w, h)); return fillRect.call(ctx, x, y, w, h); };
  ctx.clearRect = (x, y, w, h) => { cover(box(x, y, w, h)); return clearRect.call(ctx, x, y, w, h); };
  const say = (text, x, y) => {
    text = String(text);
    if (!text.trim() || ctx.globalAlpha < 0.3) return;
    const size = ctx.measureText(text), up = size.actualBoundingBoxAscent, left = size.actualBoundingBoxLeft;
    const at = box(x - left, y - up, left + size.actualBoundingBoxRight, up + size.actualBoundingBoxDescent), name = JSON.stringify(text.slice(0, 40)), kind = text.replace(/\d+/g, '0');
    const inside = area(cross(at, { left: 0, top: 0, right: width, bottom: height })) / (area(at) || 1);
    const place = `at ${Math.round(x)},${Math.round(y)}`;
    if (inside > 0.02 && inside < 0.97) note(`cut ${kind}`, `text ${name} ${place} is cut off at the ${at.right > width + 1 ? 'right' : at.left < -1 ? 'left' : at.top < 0 ? 'top' : 'bottom'} edge`);
    for (const other of texts) if (other.kind !== kind && area(cross(at, other.box)) > 0.25 * Math.min(area(at), area(other.box))) note(`over ${[kind, other.kind].sort()}`, `text ${name} ${place} is drawn over ${other.name}`);
    texts.push({ box: at, name, kind });
  };
  ctx.fillText = (text, x, y, ...rest) => { say(text, x, y); return fillText.call(ctx, text, x, y, ...rest); };
  ctx.strokeText = (text, x, y, ...rest) => strokeText.call(ctx, text, x, y, ...rest);
  return { found, frame: () => { texts = []; path = null; } };
}

/** Whether a picture is one flat colour. */
export function flat(canvas) {
  const { data } = canvas.getContext('2d').getImageData(0, 0, canvas.width, canvas.height);
  for (let i = 4; i < data.length; i += 4) if (Math.abs(data[i] - data[0]) + Math.abs(data[i + 1] - data[1]) + Math.abs(data[i + 2] - data[2]) > 6) return false;
  return true;
}

/** A game's picture in windows side by side, each with its sticks and buttons over it. */
export function phones(windows, background = '#000') {
  const gap = 12, made = createCanvas(windows.reduce((sum, { wide }) => sum + wide + gap, -gap), Math.max(...windows.map(({ high }) => high))), ctx = made.getContext('2d');
  ctx.fillStyle = '#1b1b22'; ctx.fillRect(0, 0, made.width, made.height);
  let left = 0;
  for (const { wide, high, box, room, behind, faces } of windows) {
    ctx.save(); ctx.translate(left, 0); ctx.fillStyle = background; ctx.fillRect(0, 0, wide, high);
    if (behind) ctx.drawImage(behind, 0, 0);
    ctx.drawImage(box, (wide - box.width * room) / 2, (high - box.height * room) / 2, box.width * room, box.height * room);
    ctx.textAlign = 'center'; ctx.textBaseline = 'middle'; ctx.font = '600 15px system-ui'; ctx.lineWidth = 2; ctx.strokeStyle = '#fff9';
    for (const { label, x, y, size } of faces) {
      ctx.beginPath(); ctx.arc(x, y, size / 2 - 1, 0, 7); ctx.fillStyle = '#0006'; ctx.fill(); ctx.stroke();
      ctx.fillStyle = label ? '#fff' : '#fff8';
      if (label) ctx.fillText(label, x, y); else { ctx.beginPath(); ctx.arc(x, y, 26, 0, 7); ctx.fill(); }
    }
    ctx.restore(); left += wide + gap;
  }
  return made;
}

/** Several moments in one picture, each under its label. */
export function sheet(shots) {
  const across = shots.length < 3 ? shots.length : shots.length === 4 ? 2 : 3, [{ canvas: first }] = shots, w = Math.min(640, Math.max(400, first.width)), h = Math.round(w * first.height / first.width), bar = 22;
  const made = createCanvas(across * (w + 8) - 8, Math.ceil(shots.length / across) * (h + bar + 8) - 8), ctx = made.getContext('2d');
  ctx.fillStyle = '#1b1b22'; ctx.fillRect(0, 0, made.width, made.height);
  shots.forEach(({ canvas, label }, i) => {
    const x = (i % across) * (w + 8), y = Math.floor(i / across) * (h + bar + 8);
    ctx.imageSmoothingEnabled = canvas.width > w;
    ctx.drawImage(canvas, x, y + bar, w, h);
    ctx.fillStyle = '#fff'; ctx.font = '13px ui-monospace, monospace'; ctx.fillText(label.slice(0, Math.floor(w / 8)), x + 4, y + 15);
  });
  return made;
}
