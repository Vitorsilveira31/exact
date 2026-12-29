{
  // A token identifies the press without retaining a detached button.
  let h;
  // Disabling a button cancels its press even if it is enabled again before release.
  /*disable{*/const watch=new MutationObserver(()=>h=true);/*}else{*//*}disable*/
  for(const t of ['pointerdown','mousedown','click'])r.addEventListener(t,e=>{
    if(!e.isTrusted||e.button)return;
    const n=e.target.closest?.('button');
    if(t==='pointerdown'){
      if(!e.isPrimary)return;
      h=n&&(n._h={});
      /*disable{*/watch.disconnect();
      if(n)watch.observe(n,{attributeFilter:['disabled']});/*}else{*//*}disable*/
    }else if(e.detail&&h&&n&&h!==n._h){
      // A touch can send both events to another button. Only mousedown moves focus.
      e.preventDefault();
      e.stopImmediatePropagation();
    }
  },/*capture*/);
}
