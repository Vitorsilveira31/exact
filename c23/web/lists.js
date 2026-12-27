// The C runtime projects a record into a shared slice of the node table.
// Copy its current values to the DOM while the record is bound. Rebind
// ancestors before a nested list scrolls, since a sibling may have run last.
export function recordList(ex, create, update, item, i, measured, bindParent, saved = new Map()) {
  const { el } = item;
  const horizontal = item.display === 'flex';
  const axis = horizontal ? 'width' : 'height';
  const scroll = horizontal ? 'scrollLeft' : 'scrollTop';
  const windowed = el.dataset.virtualized === 'true';
  const count = ex.ex_list_count(i);
  const end = ex.ex_list_end(i);
  const rows = new Map();
  let active = true, written, start = 0, stop = 0;

  function project(index, before) {
    const bind = () => {
      bindParent?.();
      if (!ex.ex_list_bind(i, index)) throw Error('Cannot bind list row ' + index);
    };
    bind();
    const subtree = [];
    subtree[i] = item;
    const children = [];
    for (let j = i + 1; j < end; ++j) {
      const nested = ex.ex_list_end(j);
      if (ex.ex_visible(j)) {
        const parent = subtree[ex.ex_parent(j)];
        const node = subtree[j] = create(j, parent, j === i + 1 ? before : null, bind);
        update(node, j, parent);
        if (nested) children.push(recordList(ex, create, update, node, j, measured, bind, saved));
      }
      if (nested) j = nested - 1;
    }
    const { branch } = subtree[i + 1];
    if (!measured || windowed) {
      branch.setAttribute('aria-posinset', index + 1);
      branch.setAttribute('aria-setsize', measured ? ex.ex_list_count(i) : count);
    }
    for (const child of children) child.update();
    return { branch, children };
  }

  if (measured) return measured(item, i, project);

  function forget(index) {
    const { branch, children } = rows.get(index);
    for (const child of children) child.dispose();
    branch.remove();
    rows.delete(index);
  }

  // Native flow and exact leading/trailing spacers keep the same scroll
  // range as the eager list, including unequal card widths and row heights.
  const offset = row => ex.ex_list_offset(i, row);
  function locate(pixel) {
    let low = 0, high = count;
    while (low < high) {
      const mid = (low + high) >>> 1;
      if (offset(mid + 1) <= pixel) low = mid + 1;
      else high = mid;
    }
    return low;
  }
  function spacer() {
    const node = document.createElement('div');
    node.setAttribute('aria-hidden', 'true');
    node.style.flex = 'none';
    el.append(node);
    return node;
  }
  const before = windowed && spacer();
  const after = windowed && spacer();
  const total = offset(count);
  function sync() {
    if (!active) return;
    const requested = written !== item.scroll ? item.scroll : undefined;
    written = item.scroll;
    const restore = !rows.size && saved.get(el.dataset.testid);
    const position = requested ?? (restore || 0);
    let first = 0, last = count;
    if (windowed) {
      bindParent?.();
      const size = horizontal ? el.clientWidth : el.clientHeight;
      const at = requested != null || restore ? Math.max(0, Math.min(position, total - size)) : el[scroll];
      // One extra viewport on either side absorbs fast pointer scrolling.
      first = locate(Math.max(0, at - size));
      last = Math.min(count, locate(at + 2 * size) + 1);
    }
    if (start !== first || stop !== last) {
      for (const index of rows.keys()) if (index < first || index >= last) forget(index);
      if (windowed) {
        before.style[axis] = offset(first) + 'px';
        after.style[axis] = (total - offset(last)) + 'px';
      }
      for (let index = first; index < last; ++index) {
        if (rows.has(index)) continue;
        const next = windowed ? (index < start && rows.get(start)?.branch) || after : null;
        rows.set(index, project(index, next));
      }
      start = first;
      stop = last;
      ex.ex_list_bind(i, -1);
    }
    if (requested != null || restore) el[scroll] = position;
  }
  const observer = windowed && new ResizeObserver(sync);
  if (windowed) {
    el.style.overflowAnchor = 'none';
    el.addEventListener('scroll', sync, { passive: true });
    observer.observe(el);
  }
  return {
    update: sync,
    reveal(n, block) {
      const size = horizontal ? el.clientWidth : el.clientHeight;
      if (offset(n) < el[scroll] || block === 'start') el[scroll] = offset(n);
      else if (offset(n + 1) > el[scroll] + size || block === 'end') el[scroll] = offset(n + 1) - size;
      sync();
    },
    dispose() {
      active = false;
      if (windowed) {
        observer.disconnect();
        el.removeEventListener('scroll', sync);
        if (bindParent && el[scroll]) saved.set(el.dataset.testid, el[scroll]);
      }
      for (const index of rows.keys()) forget(index);
      el.replaceChildren();
    },
  };
}
