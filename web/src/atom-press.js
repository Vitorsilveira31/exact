function attachAtomPress(n,run){
  // The label takes the press before the text and the row around it, as a button inside it would.
  function press(e){
    const label=e.target.closest('[data-exact-atom-press]');
    if(!label)return;
/*field{*/    if(n._styled){
      if(n.disabled)return;
      // The focus, the selection and a composition stay where they are.
      if(e.type==='mousedown')return e.preventDefault();
      // The source is not settled while the field composes.
      if(n._styled.composing)return e.stopPropagation();
    }
/*}else{*//*}field*/    if(e.type==='keydown'){
      if(e.repeat||e.key!=='Enter'&&(e.key!==' '||label.getAttribute('role')!=='button'))return;
      e.preventDefault();
    }
    e.stopPropagation();
    run({target:n,stopPropagation(){},
      detail:[...JSON.parse(label.dataset.exactAtomPress),e.shiftKey,e.ctrlKey,e.altKey,e.metaKey]});
  }
  n.addEventListener('click',press,true);
  // A pill in a field takes no focus.
  n.addEventListener(/*field{*/n._styled?'mousedown':/*}else{*//*}field*/'keydown',press,true);
}
