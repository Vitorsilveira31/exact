function scrollMetrics(id,key){
  return focusById(id,key,node=>{
    const style=getComputedStyle(node);
    if(!node.getClientRects().length||style.visibility!=='visible')return;
    /*windows{*/const list=windowLists.get(node);
    if(list)/*page{*/{if(list.port!==node)node=document.scrollingElement;}/*}else{*/node=list.port;/*}page*/else/*}else{*//*}windows*//*page{*/ if(node.matches('$page'))node=document.scrollingElement;else/*}else{*//*}page*/ if(!/auto|scroll|hidden/.test(style.overflow))return;
    // A browser rounds the sizes and not the offset, which can stop just before or after the end.
    // https://drafts.csswg.org/cssom-view/#dom-element-scrolltop
    const at=(offset,end)=>offset&&Math.abs(offset)>end-1?Math.sign(offset)*end:offset;
    const {scrollWidth,scrollHeight,clientWidth,clientHeight}=node;
    return [at(node.scrollLeft,scrollWidth-clientWidth),at(node.scrollTop,scrollHeight-clientHeight),scrollWidth,scrollHeight,clientWidth,clientHeight];
  },true,true)??null;
}
