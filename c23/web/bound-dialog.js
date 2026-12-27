// The browser owns modality and sends close events asynchronously.
// Leave the bound value intact until the matching event is delivered.
export function bindDialog(el,ex,index,read,refresh) {
  el.dataset.exactBound=index;
  let shown=null,exit;
  // Mirror the confirmation shape used by the Contract lowerer. A chooser
  // can be dismissed by tapping outside. An alert needs an explicit cancel.
  let texts=0,buttons=0,cancels=0,repeated=false;
  for (let j=index+1;j<ex.ex_count();j++) if (ex.ex_parent(j)===index) {
    const kind=ex.ex_kind(j);
    if (kind===3) {
      buttons++;
      if (!ex.ex_pressable(j)) cancels++;
      if (read(ex.ex_row_key(j))) repeated=true;
    } else if (kind===2 || kind===4 || kind===5) texts++;
  }
  const policy=!repeated && texts && cancels===1 && buttons<=3 ? 'closerequest':'any';
  exactBoundClose(el,()=>{
    if (shown===null) return;
    shown=null;
    ex.ex_dialog_event(index,0);
    refresh();
  });
  el.addEventListener('cancel',event=>{
    if (event.target!==el) return;
    if (ex.ex_dialog_event(index,1)!==1) event.preventDefault();
    refresh();
  });
  function close() {
    if (EXIT_ROWS && !el.dispatchEvent(new Event('exact-close',{cancelable:true}))) return;
    el.close();
  }
  return {
    press(i,request) {
      const key=shown;
      if (!el.open || el.hasAttribute('data-exact-closing') || !ex.ex_press(i)) return;
      refresh();
      if (shown!==key || !el.open) return;
      if (request) el.requestClose();
      else close();
    },
    update() {
      const ptr=ex.ex_dialog_key(index);
      const key=ptr ? read(ptr) : null;
      if (el.getAttribute('role')==='alertdialog' && !el.hasAttribute('closedby'))
        el.setAttribute('closedby',policy);
      if (EXIT_ROWS && exit!==el.dataset.exactExit) {
        // Keep inline styles off the dialog so alert.css still applies.
        exit=el.dataset.exactExit;
        document.documentElement.style.setProperty('--exact-dialog-exit-'+index,exit??'');
      }
      if (key===shown) return;
      shown=key;
      if (key===null) {
        if (el.open) close();
        return;
      }
      if (el.open) el.close();
      if (EXIT_ROWS) el.dispatchEvent(new Event('exact-open'));
      el.showModal();
    },
  };
}
