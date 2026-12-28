// Whether a contact lands where `-exact-pan-start` lets the pan of `el` start.
function startsPan(el, {clientX, clientY}) {
  let [side, length] = (el.dataset.exactPanStart ?? 'auto').split(' ');
  if (!length) return true;
  if (side.startsWith('inline-')) {
    side = (side === 'inline-start') === (getComputedStyle(el).direction === 'rtl') ? 'right' : 'left';
  }
  const box = el.getBoundingClientRect();
  const insets = {left:clientX - box.left, right:box.right - clientX, top:clientY - box.top, bottom:box.bottom - clientY};
  // Hit testing rounds a box to whole pixels, so its first pixel can start just outside.
  return Math.min(...Object.values(insets)) > -1 && insets[side] <= parseFloat(length);
}
