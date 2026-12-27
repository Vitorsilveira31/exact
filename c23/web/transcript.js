// Wrapped text has no fixed row height. Use the C estimates only until a
// key has been measured in this viewport, retaining the visible key and its
// offset when an overlapping page arrives or a row above it changes height.
export function measure(ex, read, write, refresh) {
  return (item, i, project) => {
    const { el } = item;
    const windowed = el.dataset.virtualized === 'true';
    const mounted = new Map();
    const heights = new Map();
    const mask = ex.ex_event_mask(i);
    let version, written, width, keys = [], offsets = [0], first = 0, last = 0;
    let edge = 0, active = true;

    function clear() {
      for (const { branch } of mounted.values()) branch.remove();
      mounted.clear();
      first = last = 0;
    }

    function fill(start, end) {
      if (start === first && end === last) return;
      for (const [index, row] of mounted) {
        if (index < start || index >= end) {
          row.branch.remove();
          mounted.delete(index);
        }
      }
      let next = windowed ? after : null;
      for (let n = end - 1; n >= start; --n) {
        let row = mounted.get(n);
        if (!row) {
          row = project(n, next);
          mounted.set(n, row);
          if (windowed) {
            row.branch.dataset.listitemkey = keys[n];
            row.branch.style.display = 'block';
          }
        }
        next = row.branch;
      }
      first = start;
      last = end;
      ex.ex_list_bind(i, -1);
    }

    // A regular column in a scroll view is the explicit eager/manual mode.
    if (!windowed) {
      return {
        update() {
          const current = ex.ex_list_version(i);
          if (current !== version) {
            version = current;
            clear();
            fill(0, ex.ex_list_count(i));
          }
        },
        dispose: clear,
      };
    }

    function spacer() {
      const div = document.createElement('div');
      div.style.flex = 'none';
      div.setAttribute('aria-hidden', 'true');
      el.append(div);
      return div;
    }
    const before = spacer(), after = spacer();
    el.style.overflowAnchor = 'none';
    function positions() {
      const estimate = ex.ex_list_offset(i, 1);
      offsets = [0];
      for (let n = 0; n < keys.length; ++n)
        offsets.push(offsets[n] + (heights.get(keys[n]) || estimate));
    }
    function locate(pixel) {
      let low = 0, high = keys.length;
      while (low < high) {
        const mid = (low + high) >>> 1;
        if (offsets[mid + 1] <= pixel) low = mid + 1;
        else high = mid;
      }
      return low;
    }
    function sync(target, block) {
      if (!active) return;
      const current = ex.ex_list_version(i);
      const changed = version !== current;
      const resize = width !== el.clientWidth;
      const size = el.clientHeight, scroll = el.scrollTop;
      const old = locate(scroll);
      const offset = scroll - offsets[old];
      const key = keys[old];
      const bottom = scroll + size >= offsets.at(-1) - 1;
      const requested = written !== item.scroll ? item.scroll : undefined;
      written = item.scroll;
      const tail = target == null && (requested > 0 ||
        (version == null ? item.atEnd : bottom && (!changed || item.follow)));
      const index = version == null || requested != null ? 0 : old;
      if (changed) {
        keys = Array.from({ length: ex.ex_list_count(i) }, (_, row) => read(ex.ex_list_key(i, row)));
        clear();
        version = current;
      }
      if (resize) {
        width = el.clientWidth;
        heights.clear();
      }
      if (changed || resize) positions();
      const anchor = target != null ? keys.indexOf(target)
        : changed && requested == null ? keys.indexOf(key) : index;

      function desired() {
        const max = Math.max(0, offsets.at(-1) - size);
        const at = tail ? max : target != null && anchor >= 0
          ? block === 'end' ? offsets[anchor + 1] - size : offsets[anchor]
          : requested ?? (anchor >= 0 ? offsets[anchor] + offset : scroll);
        return Math.max(0, Math.min(at, max));
      }
      // Measure only the visible range and one extra viewport on either side.
      for (let pass = 0; pass < 4; ++pass) {
        const at = desired();
        fill(locate(Math.max(0, at - size)), Math.min(keys.length, locate(at + 2 * size) + 1));
        let dirty = false;
        for (const [n, row] of mounted) {
          const height = row.branch.getBoundingClientRect().height;
          if (height > 0 && heights.get(keys[n]) !== height) {
            heights.set(keys[n], height);
            dirty = true;
          }
        }
        if (!dirty) break;
        positions();
      }
      before.style.height = offsets[first] + 'px';
      after.style.height = offsets.at(-1) - offsets[last] + 'px';
      if (Math.abs(el.scrollTop - desired()) > 0.5) el.scrollTop = desired();
    }
    function scrolled() {
      sync();
      const side = el.scrollTop <= 1 ? 512 : el.scrollHeight - el.scrollTop <= el.clientHeight + 1 ? 1024 : 0;
      let changed = ex.ex_scroll(i, el.scrollLeft, el.scrollTop);
      if (side !== edge && (mask & side)) changed |= ex.ex_event(i, side, write(''));
      edge = side;
      if (changed) refresh();
    }
    const observer = new ResizeObserver(() => sync());
    observer.observe(el);
    el.addEventListener('scroll', scrolled, { passive: true });
    return {
      update: () => sync(),
      reveal: (key, block) => sync(key, block),
      dispose() {
        active = false;
        observer.disconnect();
        el.removeEventListener('scroll', scrolled);
        el.replaceChildren();
      },
    };
  };
}

// The original swipe thresholds in motion/src/gesture.rs. Vertical movement
// belongs to the browser; capture only after a rightward gesture is clear.
export function swipe(el, commit) {
  let drag;
  el.dataset.exactOn = 'swiperight';
  el.style.userSelect = 'none';
  el.addEventListener('pointerdown', e => {
    if (!e.isPrimary || e.button !== 0 || e.clientX < 20) return;
    drag = { id: e.pointerId, x: e.clientX, y: e.clientY };
  });
  el.addEventListener('pointermove', e => {
    if (drag?.id !== e.pointerId) return;
    if (drag.origin == null) {
      const dx = e.clientX - drag.x, dy = Math.abs(e.clientY - drag.y);
      if (dx < -4 || (dy > 4 && dy >= dx)) { drag = null; return; }
      if (dx <= 4 || dx <= dy) return;
      el.setPointerCapture(e.pointerId);
      drag.origin = e.clientX;
    }
    const x = Math.max(0, e.clientX - drag.origin);
    el.style.translate = (x < 64 ? x : 64 + (x - 64) * 0.2) + 'px';
    e.preventDefault();
  });
  const end = e => {
    if (drag?.id !== e.pointerId) return;
    const { origin } = drag;
    drag = null;
    if (origin == null) return;
    const from = el.style.translate;
    el.style.translate = '';
    if (!matchMedia('(prefers-reduced-motion: reduce)').matches) {
      // Unit mass, stiffness 300 and damping 30 in the original Contract.
      const frames = Array.from({ length: 31 }, (_, n) => {
        const t = n / 60, w = Math.sqrt(75);
        const x = parseFloat(from) * Math.exp(-15 * t) * (Math.cos(w * t) + 15 / w * Math.sin(w * t));
        return { translate: x + 'px' };
      });
      el.animate(frames, 500);
    }
    if (e.type === 'pointerup' && e.clientX - origin >= 64) commit();
  };
  for (const event of ['pointerup', 'pointercancel', 'lostpointercapture']) el.addEventListener(event, end);
}
