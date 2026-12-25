{
  const root = /*root*/null, row = '[data-exact-anchor-row]', restore = new WeakMap();
  const native = CSS.supports('anchor-name: --field') && CSS.supports('position-area: bottom');
  root.addEventListener('beforetoggle', event => {
    const node = event.target, name = node.dataset?.exactPosition;
    if (!name || event.newState !== 'open') return;
    restore.get(node)?.();
    const anchors = [...root.querySelectorAll('[data-exact-anchor]')].filter(a => a.dataset.exactAnchor === name);
    const own = node.closest(row);
    let scope = own, anchor;
    while (true) {
      anchor = anchors.findLast(a => a.closest(row) === scope);
      if (anchor || !scope) break;
      scope = scope.parentElement?.closest(row) ?? null;
    }
    const box = anchor?.getBoundingClientRect();
    if (!box || box.right <= 0 || box.left >= innerWidth || box.bottom <= 0 || box.top >= innerHeight ||
        !anchor.getClientRects().length || getComputedStyle(anchor).visibility !== 'visible') {
      /*dev{*/console.warn('Missing visible anchor', name, 'using the popover button');/*}else{*//*}dev*/
      anchor = event.source ?? [...root.querySelectorAll('[popovertarget]')].find(button => button.popoverTargetElement === node);
      node.style.setProperty('position-anchor', 'auto');
    } else node.style.removeProperty('position-anchor');
    if (!anchor || (native && scope === own && (!own || CSS.supports('anchor-scope: all')))) return;
    // Measure after the opening default action. Keep this position through a closing animation.
    requestAnimationFrame(() => {
      if (!node.matches(':popover-open')) return;
      const rect = anchor.getBoundingClientRect(), css = getComputedStyle(node);
      const rtl = getComputedStyle(document.documentElement).direction === 'rtl';
      const [side, cross = ''] = css.getPropertyValue('--exact-area').trim()
        .replace('block-start', 'top').replace('block-end', 'bottom')
        .replace('inline-start', rtl ? 'right' : 'left').replace('inline-end', rtl ? 'left' : 'right').split(' ');
      if (!side || side === 'none') return;
      const saved = ['position', 'position-area', 'top', 'right', 'bottom', 'left'].map(key => [key, node.style.getPropertyValue(key)]);
      restore.set(node, () => {
        for (const [key, value] of saved) node.style.setProperty(key, value);
        restore.delete(node);
      });
      Object.assign(node.style, {position:'fixed', positionArea:'none', inset:'auto'});
      // CSS places the margin box. Automatic margins measure zero here.
      const outer = (size, ...sides) => sides.reduce((sum, side) => sum + parseFloat(css.getPropertyValue('margin-' + side)), size);
      const axis = (start, end, size, before, after) => {
        if (side === before || cross === before) return start - size;
        if (side === after || cross === after) return end;
        if (cross === 'span-' + before) return end - size;
        if (cross === 'span-' + after) return start;
        return (start + end - size) / 2;
      };
      node.style.left = axis(rect.left, rect.right, outer(node.offsetWidth, 'left', 'right'), 'left', 'right') + 'px';
      node.style.top = axis(rect.top, rect.bottom, outer(node.offsetHeight, 'top', 'bottom'), 'top', 'bottom') + 'px';
    });
  }, true);
}
