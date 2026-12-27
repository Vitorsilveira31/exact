// The Surface Meter shader emits one solid rectangle over a uniform ground.
// C owns the level and zoom and publishes a new fraction after each pinch.
export function attachMeter(ex, i, el, write, refresh) {
  const points = new Map();
  const context = el.getContext('2d');
  if (!context) {
    queueMicrotask(() => {
      if (ex.ex_event(i, 32768, write('Canvas unavailable'))) refresh();
    });
    return;
  }
  el.style.touchAction = 'none';
  function span() {
    if (points.size !== 2) return 0;
    const [a,b] = points.values();
    return Math.hypot(b.x - a.x, b.y - a.y);
  }
  el.addEventListener('pointerdown', e => {
    points.set(e.pointerId, e);
    if (el.hasPointerCapture(e.pointerId) || e.isTrusted) el.setPointerCapture(e.pointerId);
    if (ex.ex_message(i, write('tap'))) refresh();
  });
  el.addEventListener('pointermove', e => {
    if (!points.has(e.pointerId)) return;
    const before = span();
    points.set(e.pointerId, e);
    const after = span();
    if (before && after && before !== after && ex.ex_meter_pinch(i, after/before)) refresh();
  });
  for (const event of ['pointerup','pointercancel','lostpointercapture'])
    el.addEventListener(event, e => points.delete(e.pointerId));
  function draw() {
    const width = Math.round(el.clientWidth * devicePixelRatio);
    const height = Math.round(el.clientHeight * devicePixelRatio);
    if (!width || !height) return;
    if (el.width !== width) el.width = width;
    if (el.height !== height) el.height = height;
    context.fillStyle = '#ccc';
    context.fillRect(0, 0, width, height);
    context.fillStyle = '#28b45a';
    context.fillRect(0, 0, Math.round(width * ex.ex_meter_fraction(i)), height);
  }
  new ResizeObserver(draw).observe(el);
  return draw;
}
