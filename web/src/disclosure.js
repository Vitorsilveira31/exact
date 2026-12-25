(root, signal) => {
  const held = 'summary[data-exact-open]';
  const on = (type, run) => root.addEventListener(type, run, {capture: true, signal});
  on('click', event => {
    const control = event.target.closest('summary,a,button,label,input,select,textarea');
    // State opens and closes the disclosure, so the browser must not.
    if (control?.matches(held)) event.preventDefault();
    // As in HTML, a press on a control in the summary is not a press on the summary.
    else if (control?.closest(held)) control.addEventListener('click', e => e.stopPropagation(), {once: true});
  });
  // A search in the page or a link to a fragment opens it without a click. The action decides.
  on('toggle', ({target}) => {
    const summary = target.firstElementChild;
    const open = () => summary.dataset.exactOpen === 'true';
    if (!summary?.matches(held) || open() === target.open) return;
    summary.click();
    target.open = open();
  });
}
