// Field selection offsets are already in the UTF-16 units the Contract uses.
// Snapshot the browser's fields before an action can edit the control.
export function controlEvents(el,mask,dispatch) {
  if (LINK_ATOMS && (mask&256)) attachAtomPress(el,event=>dispatch(8,event.detail));
  if (INTERSECTIONS && (mask&64))
    observeIntersection(el,e=>dispatch(6,[e.isIntersecting,e.intersectionRatio]));
  let composing=false;
  for (const [kind,name] of ['select','selectionchange'].entries()) {
    if (mask & (1<<kind)) el.addEventListener(name,e=>{
      e.stopPropagation();
      dispatch(kind,[el.value,!!el.checked,el.selectionStart??0,el.selectionEnd??0,
        el.selectionDirection??'none',e.inputType??'',e.data??null,e.cancelable,
        !!(e.isComposing || composing)]);
    });
  }
  if (mask&12) {
    const finish=data=>{
      if (!composing) return;
      composing=false;
      if (mask&8) dispatch(3,[el.value,data]);
    };
    const settle=()=>setTimeout(()=>{
      if (composing && (el.readOnly || el.disabled)) finish('');
    });
    el.addEventListener('compositionstart',e=>{
      composing=true;
      if (mask&4) {
        e.stopPropagation();
        dispatch(2,[el.value,e.data]);
        settle();
      }
    });
    if (mask&4) el.addEventListener('input',settle);
    el.addEventListener('compositionend',e=>{
      if (composing && (mask&8)) e.stopPropagation();
      finish(e.data);
    });
    el.addEventListener('focusout',()=>{
      if (document.hidden) return;
      if (mask&4) finish('');
      else composing=false;
    });
  }
  if ((mask&16) && el.localName==='details') {
    // A controlled disclosure requests a transition. Only the app may
    // commit it. Browsers can also reveal contents via find or a fragment.
    const open=()=>el.dataset.exactOpen==='true';
    const request=()=>dispatch(4,open()?['open','closed']:['closed','open']);
    el.addEventListener('click',e=>{
      if (e.defaultPrevented || e.target.closest('summary,a,button,label,input,select,textarea')!==el.firstElementChild) return;
      e.preventDefault();
      request();
    });
    el.addEventListener('toggle',()=>{
      if (el.open===open()) return;
      request();
      el.open=open();
    });
  } else if (mask&16) el.addEventListener('toggle',e=>{
    e.stopPropagation();
    dispatch(4,[e.oldState,e.newState]);
  });
  if (mask&32) el.addEventListener('scrollend',()=>requestAnimationFrame(()=>dispatch(5,[])));
}
