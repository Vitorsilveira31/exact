import { draw, surfaces } from '../../apps/canvas-gallery/app.ts';
import { TILE } from '../../apps/canvas-gallery/fixtures.ts';

// Mirror the context used by the application's direct.html reference. The
// device scale stays outside the authored matrix even when the latter is
// replaced. Canvas shadows use physical pixels and ignore both matrices.
function context(canvas, tile, scale) {
  const ctx = canvas.getContext('2d');
  const base = new DOMMatrix().scale(scale);
  ctx.setTransform(base);
  const scaled = new Set(['shadowBlur', 'shadowOffsetX', 'shadowOffsetY']);
  const methods = {
    drawImage: (source, ...args) => ctx.drawImage(source === TILE ? tile : source, ...args),
    createPattern: (source, repeat) => ctx.createPattern(source === TILE ? tile : source, repeat),
    resetTransform: () => ctx.setTransform(base),
    reset() { ctx.reset(); ctx.setTransform(base); },
    getTransform: () => base.inverse().multiply(ctx.getTransform()),
    setTransform(...args) {
      const matrix = args.length === 1 ? DOMMatrix.fromMatrix(args[0]) : new DOMMatrix(args.length ? args : undefined);
      ctx.setTransform(base.multiply(matrix));
    },
  };
  return new Proxy(ctx, {
    get(target, key) {
      if (Object.hasOwn(methods, key)) return methods[key];
      const value = target[key];
      if (typeof value === 'function') return value.bind(target);
      return scaled.has(key) ? value / scale : value;
    },
    set(target, key, value) {
      target[key] = scaled.has(key) ? Number(value) * scale : value;
      return true;
    },
  });
}

export async function canvases(ex, memory, read) {
  const tile = new Image();
  const first = Array.from({ length: ex.ex_count() }, (_, i) => i)
    .find(i => ex.ex_visible(i) && read(ex.ex_tag(i)) === 'canvas');
  const ptr = ex.ex_asset_data(first);
  const bytes = memory.subarray(ptr, ptr + ex.ex_asset_size(first));
  tile.src = URL.createObjectURL(new Blob([bytes], { type: 'image/png' }));
  try {
    await Promise.all([tile.decode(), ...Array.from(document.fonts, face => face.load())]);
  } finally {
    URL.revokeObjectURL(tile.src);
  }
  // Reuse the bitmap and context state until the surface changes size
  // or is unmounted. A backdrop change alone must never redraw the art.
  function paint(item) {
    const { el, surface, step } = item;
    if (!Object.hasOwn(surfaces, surface)) throw Error('Unknown canvas surface');
    const bitmap = !!item['bitmap-width'];
    const scale = bitmap ? 1 : devicePixelRatio;
    const width = bitmap ? Number(item['bitmap-width']) : el.clientWidth;
    const height = bitmap ? Number(item['bitmap-height']) : el.clientHeight;
    const pixelWidth = Math.round(width * scale), pixelHeight = Math.round(height * scale);
    const size = pixelWidth !== el.width || pixelHeight !== el.height || item.scale !== scale;
    if (!size && item.ctx && item.drawn === step) return;
    const cause = !item.ctx ? 'mount' : size ? 'size' : 'args';
    if (size || !item.ctx) {
      el.width = pixelWidth;
      el.height = pixelHeight;
      item.ctx = context(el, tile, scale);
      item.scale = scale;
    }
    const frame = { width, height, pixelWidth, pixelHeight, cause, causes: [cause], scale, time: 0, mounted: 0 };
    item.drawn = step;
    try {
      draw(surface, surfaces[surface] ? [Number(step)] : [], item.ctx, frame);
    } catch (error) {
      // A negative arc radius deliberately tests whether earlier strokes
      // survive an exception on the sequences page.
      if (error.name !== 'IndexSizeError' || surface !== 'throws') throw error;
    }
  }
  const files = new Map();
  function preview(el, path) {
    const data = files.get(path);
    if (data && data !== el.src) el.src = data;
  }
  function render(items) {
    items.forEach((item, i) => {
      if (!item.surface) return;
      if (ex.ex_visible(i)) paint(item);
      else item.ctx = null;
    });
    const token = ex.ex_capture_token();
    if (!token) return false;
    const path = read(ex.ex_capture_path());
    const target = items[ex.ex_capture_node()];
    if (target?.ctx && path.startsWith('app:/tmp/')) {
      const type = path.endsWith('.jpg') ? 'image/jpeg' : 'image/png';
      const data = target.el.toDataURL(type);
      if (data.startsWith('data:' + type + ';base64,')) {
        files.set(path, data);
        return ex.ex_capture_done(token, target.el.width, target.el.height, target.scale);
      }
    }
    return ex.ex_capture_done(token, 0, 0, 0);
  }
  return { preview, render };
}
