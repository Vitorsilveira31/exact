const layoutPans = new WeakMap();
/*switch{*/// Whether `pan=(off ? none : action)` has its action now.
const pans = node => node.dataset.exactPan !== 'none';/*}else{*//*}switch*/

function attachLayoutPan(node, type, run) {
  const installed = layoutPans.get(node);
  if (installed) {
    installed[type] = run;
    return;
  }
  const handlers = {[type]: run};
  layoutPans.set(node, handlers);
  let contact, suppressClick;
  node.addEventListener('click', event => {
    if (event.isTrusted && event.detail && event.pointerId === suppressClick) {
      suppressClick = undefined;
      event.preventDefault();
      event.stopImmediatePropagation();
    }
  }, true);
  node.addEventListener('pointerdown', start => {
    if (!start.isTrusted || !start.isPrimary) return;
    // A mouse keeps its pointer ID, so a contact that this pan ignores also ends the wait for a click.
    suppressClick = undefined;
    if (start.button !== 0 || contact ||
        start.composedPath().find(el => layoutPans.has(el)/*switch{*/ && pans(el)/*}else{*//*}switch*//*start{*/ && startsPan(el, start)/*}else{*//*}start*/) !== node) return;
    const key = node.dataset.k;
    const eligible = () => r.isConnected && r.contains(node) && node.dataset.k === key &&
      !node._retired && !node.closest(':is([disabled],:disabled):not(fieldset),[inert],[hidden]') && !node.matches(':disabled');
    if (!eligible()) return;
    const pointer = start.pointerId;
    const listeners = new AbortController();
    const options = {capture:true, signal:listeners.signal};
    const xs = [], ys = [];
    let x = start.clientX, y = start.clientY, began = false;
    contact = listeners;
    dragSample(xs, start.timeStamp, x);
    dragSample(ys, start.timeStamp, y);

    function close() {
      if (contact !== listeners) return false;
      listeners.abort();
      contact = undefined;
      if (began) suppressClick = pointer;
      if (node.hasPointerCapture(pointer)) node.releasePointerCapture(pointer);
      return true;
    }
    function release(vx, vy) {
      if (began && eligible()) handlers.panrelease?.({detail:[vx, vy], stopPropagation() {}});
    }
    function cancel() {
      if (!close() || !began || !eligible()) return;
      if (handlers.pancancel) handlers.pancancel({stopPropagation() {}});
      else release(0, 0);
    }
    function sample(event) {
      if (event.pointerId !== pointer || !event.isTrusted) return;
      if (event.type === 'lostpointercapture' && event.target !== node && node.hasPointerCapture(pointer)) return;
      if (!eligible() || event.type === 'pointercancel' || event.type === 'lostpointercapture' ||
          (event.type === 'pointermove' && event.buttons === 0)) return cancel();
      const ending = event.type === 'pointerup';
      const dx = event.clientX - x, dy = event.clientY - y;
      dragSample(xs, event.timeStamp, event.clientX);
      dragSample(ys, event.timeStamp, event.clientY);
      if (!began && Math.hypot(dx, dy) > 4) {
        began = true;
        if (!ending) node.setPointerCapture(pointer);
      }
      if (began && (dx || dy)) {
        x = event.clientX;
        y = event.clientY;
        handlers.pan?.({detail:[dx, dy], stopPropagation() {}});
      }
      /*switch{*/if (ending && !pans(node)) return cancel();/*}else{*//*}switch*/
      if (ending && close()) {
        release(dragVelocity(xs, event.timeStamp), dragVelocity(ys, event.timeStamp));
      }
    }
    for (const type of ['pointermove', 'pointerup', 'pointercancel', 'lostpointercapture']) {
      window.addEventListener(type, sample, options);
    }
    // The browser's own drag, of selected text or a link, would cancel the pointer.
    window.addEventListener('dragstart', event => event.preventDefault(), options);
    window.addEventListener('blur', cancel, {signal:listeners.signal});
    window.addEventListener('pagehide', cancel, {signal:listeners.signal});
    r.addEventListener('exact-retire', close, {signal:listeners.signal});
    /*switch{*/const observer = new MutationObserver(() => pans(node) || cancel());
    observer.observe(node, {attributes:true, attributeFilter:['data-exact-pan']});
    listeners.signal.addEventListener('abort', () => observer.disconnect());/*}else{*//*}switch*/
  });
}
