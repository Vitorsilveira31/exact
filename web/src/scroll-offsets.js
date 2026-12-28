function scrollOffsets(node,attrs/*page{*/,adopting=node.isConnected&&!node._offsets/*}else{*//*}page*/){
  const behavior=node._offsets?'auto':'instant',axes=['scrollLeft','scrollTop'].filter(axis=>attrs[axis]!==undefined&&node._offsets?.[axis]!==attrs[axis]);
  if(!axes.length)return;
  const offsets=node._offsets??={};
  for(const axis of axes)offsets[axis]=attrs[axis];
  const place=()=>{
    if(!node.isConnected)return;
    const /*page{*/page=node.hasAttribute('data-exact-scroll-document')&&!node.closest('[data-route-modal]'),port=page?document.scrollingElement:node,/*}else{*//*}page*/to={behavior};/*page{*/
    if(page&&(adopting&&(location.hash||performance.getEntriesByType('navigation')[0]?.type!=='navigate')||node.closest('[inert]')||!node.getClientRects().length))return;/*}else{*//*}page*/
    for(const axis of axes)if(/*page{*/port/*}else{*/node/*}page*/[axis]!==offsets[axis])to[axis.slice(6).toLowerCase()]=offsets[axis];
    if('left' in to||'top' in to)/*page{*/port/*}else{*/node/*}page*/.scrollTo(to);
  };
  if(node.isConnected){
    place();
    if(typeof gliding!=='undefined'&&gliding.size)requestAnimationFrame(place);
  }else queueMicrotask(place);
}
