// The C side intersects exclusion shapes with a line box. Measure words
// in the browser's actual font and lay out the returned intervals in order.
const epsilon = 0.005; // textflow/src/walker.rs
const floorEm = 4; // textflow/src/lib.rs, MIN_FRAGMENT_EM

function tokenize(context, text) {
  const widths = new Map();
  function width(word) {
    if (!widths.has(word)) widths.set(word, context.measureText(word).width);
    return widths.get(word);
  }
  return (text.match(/[^\s]+[^\S\n]*|\n/g) || []).map(raw => ({
    raw, hard: raw === '\n', width: width(raw.trimEnd()), advance: width(raw),
  }));
}

function fragment(el, index, text, x, y) {
  let span = el.children[index];
  if (!span) {
    span = document.createElement('span');
    span.style.cssText = 'position:absolute;white-space:pre;line-height:inherit;';
    el.append(span);
  }
  if (span.textContent !== text) span.textContent = text;
  span.style.left = x + 'px';
  span.style.top = y + 'px';
}

function paragraph(ex, context, item) {
  const { el, flow } = item;
  const { i, text } = flow;
  const parent = el.parentElement.getBoundingClientRect();
  const rect = el.getBoundingClientRect();
  if (!rect.width) return;
  const x = rect.x - parent.x;
  const y = rect.y - parent.y;
  const style = getComputedStyle(el);
  const font = [style.fontStyle, style.fontWeight, style.fontSize, style.fontFamily].join(' ');
  const line = parseFloat(style.lineHeight);
  const min = Math.min(rect.width, parseFloat(style.fontSize) * floorEm);
  if (flow.source !== text || flow.font !== font) {
    context.font = font;
    flow.source = text;
    flow.font = font;
    flow.words = tokenize(context, text);
  }
  const words = flow.words;
  const limit = flow.auto ? Math.max(1024, words.length * 8) : Math.floor((rect.height + epsilon) / line);
  let cursor = 0, band = 0, count = 0;
  for (; band < limit && cursor < words.length; ++band) {
    const top = band * line;
    const slots = ex.ex_flow_line(i, x, y + top, rect.width, line);
    for (let j = 0; j < (slots < 0 ? 1 : slots) && cursor < words.length; ++j) {
      const left = slots < 0 ? 0 : ex.ex_flow_left(j);
      const width = slots < 0 ? rect.width : ex.ex_flow_right(j) - left;
      if (width + epsilon < min) continue;
      let run = '', advance = 0, hard = false;
      while (cursor < words.length) {
        const word = words[cursor];
        if (word.hard) {
          run += word.raw;
          ++cursor;
          hard = true;
          break;
        }
        // Only an unobstructed full line can overflow an unbreakable word.
        if (advance + word.width > width + epsilon && (run || width + epsilon < rect.width)) break;
        run += word.raw;
        advance += word.advance;
        ++cursor;
      }
      if (run) fragment(el, count++, run, left, top);
      if (hard) break;
    }
  }
  while (el.children.length > count) el.lastElementChild.remove();
  if (flow.auto) el.style.height = band * line + 'px';
}

export function textflow(ex, read, items) {
  const context = document.createElement('canvas').getContext('2d');
  const groups = new Map();
  const has = (i, key) => {
    for (let j = 0; j < ex.ex_style_count(i); ++j) if (read(ex.ex_style_key(i, j)) === key) return true;
    return false;
  };
  items.forEach((item, i) => {
    if (!has(i, 'wrap-flow')) return;
    const key = ex.ex_parent(i);
    if (!groups.has(key)) groups.set(key, { shapes: [], content: [] });
    groups.get(key).shapes.push(item.el);
  });
  items.forEach((item, i) => {
    const group = groups.get(ex.ex_parent(i));
    if (!group || !item.el.hasAttribute('data-exact-text')) return;
    if (!item.el.style.position) item.el.style.position = 'relative';
    item.flow = { i, auto: !ex.ex_height(i) && !has(i, 'height') };
    group.content.push(item);
  });
  return () => {
    for (const [i, group] of groups) {
      if (!ex.ex_visible(i)) { group.state = null; continue; }
      // Article paragraphs take their heights in source order. After one
      // changes, the next sees its new top relative to the same shapes.
      const state = [items[i].el.style.cssText, ...group.shapes.map(el => el.style.cssText),
        ...group.content.flatMap(item => [item.el.style.cssText, item.flow.text])].join('\0');
      if (state === group.state) continue;
      group.state = state;
      for (const item of group.content) if (ex.ex_visible(item.flow.i)) paragraph(ex, context, item);
    }
  };
}

// Match the web pan threshold and coalesce adjacent samples per frame.
// Capture keeps the drag active outside the initial hit bounds.
export function pan(el, move) {
  let contact, frame;
  function flush() {
    frame = 0;
    if (!contact?.dragging) return;
    const { x, y, lastX, lastY } = contact;
    contact.lastX = x;
    contact.lastY = y;
    if (x !== lastX || y !== lastY) move(x - lastX, y - lastY);
  }
  el.addEventListener('pointerdown', e => {
    if (!e.isPrimary || e.button !== 0 || contact) return;
    el.setPointerCapture(e.pointerId);
    contact = { id: e.pointerId, lastX: e.clientX, lastY: e.clientY };
  });
  el.addEventListener('pointermove', e => {
    if (e.pointerId !== contact?.id) return;
    contact.x = e.clientX;
    contact.y = e.clientY;
    if (Math.hypot(contact.x - contact.lastX, contact.y - contact.lastY) >= 4) contact.dragging = true;
    if (contact.dragging && !frame) frame = requestAnimationFrame(flush);
  });
  for (const name of ['pointerup', 'pointercancel', 'lostpointercapture']) el.addEventListener(name, e => {
    if (e.pointerId !== contact?.id) return;
    cancelAnimationFrame(frame);
    if (name === 'pointerup') flush();
    frame = 0;
    contact = null;
  });
}
