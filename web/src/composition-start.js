if(row.event[0]==='compositionstart'){
  n._starts=true;
  // A browser can end the composition of a field that an action locks without an event.
  const settle=()=>setTimeout(()=>{if(n._composition&&(n.readOnly||n.disabled))n.dispatchEvent(new CompositionEvent('compositionend',{data:''}));});
  n.addEventListener('input',settle);
  // A write to the field would end the composition, so one that the action makes waits for the end.
  const begin=e=>{
    const composing=n.composing;
    n.composing=true;
    try{run({target:{value:e.value},data:e.data,stopPropagation:()=>e.stopPropagation?.()});}
    finally{n.composing=composing;}
    settle();
  };
  n.addEventListener('compositionstart',e=>begin({value:n.value,data:e.data,stopPropagation:()=>e.stopPropagation()}));
  // One that is open when the page gets ready comes before the edits kept from that time.
  const began=n._began;
  if(began){
    n._begin=()=>{n._begin=n._began=null;if(n._control)n.composing=true;begin(began);};
    queueMicrotask(()=>n._begin?.());
  }
  return;
}
