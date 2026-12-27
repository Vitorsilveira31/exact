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
  let start = 0, last = 0;
  function span() {
    if (points.size !== 2) return 0;
    const [a,b] = points.values();
    return Math.hypot(b.x - a.x, b.y - a.y);
  }
  function zoom(scale) {
    if (ex.ex_meter_pinch(i,scale)) refresh();
  }
  el.addEventListener('pointerdown', e => {
    if (last || points.has(e.pointerId)) return;
    points.set(e.pointerId, e);
    if (el.hasPointerCapture(e.pointerId) || e.isTrusted) el.setPointerCapture(e.pointerId);
    start = [...points.values()].every(point=>point.pointerType==='touch') ? span() : 0;
    if (ex.ex_message(i, write('tap'))) refresh();
  });
  el.addEventListener('pointermove', e => {
    if (!points.has(e.pointerId)) return;
    points.set(e.pointerId, e);
    const distance = span();
    if (!start || !distance) return;
    // The first eight points distinguish a tap from a pinch. Start
    // measuring the scale on the first move outside that threshold.
    if (!last && Math.abs(distance-start) <= 8) return;
    if (last && last !== distance) zoom(distance/last);
    last = distance;
  });
  for (const event of ['pointerup','pointercancel','lostpointercapture'])
    el.addEventListener(event, e => {
      if (!points.delete(e.pointerId)) return;
      start = 0;
      if (!points.size) last = 0;
    });
  el.addEventListener('wheel', e => {
    if (!e.ctrlKey) return;
    e.preventDefault();
    const mode = e.deltaMode;
    const unit = mode === WheelEvent.DOM_DELTA_LINE ? 16 :
      mode === WheelEvent.DOM_DELTA_PAGE ? el.clientHeight : 1;
    zoom(Math.exp(-e.deltaY*unit/100));
  }, {passive:false});
  function draw() {
    const width = Math.round(el.clientWidth * devicePixelRatio);
    const height = Math.round(el.clientHeight * devicePixelRatio);
    if (!width || !height) return;
    if (el.width !== width) el.width = width;
    if (el.height !== height) el.height = height;
    context.fillStyle = '#ccc';
    context.fillRect(0, 0, width, height);
    context.fillStyle = '#28b45a';
    // WebGPU samples pixel centers. A center on the right edge of a
    // triangle strip belongs to the background.
    const edge = width * ex.ex_meter_fraction(i);
    context.fillRect(0, 0, Math.ceil(edge - 0.5), height);
  }
  new ResizeObserver(draw).observe(el);
  return draw;
}
