// Elements with the same scroller and margin share an observer.
const intersectObservers=new WeakMap(),intersectTargets=new WeakMap();
function intersectReport(entries,observer){
  for(const {target:node,isIntersecting,intersectionRatio} of entries){
    const target=intersectTargets.get(node);
    if(target?.observer===observer)target.run({isIntersecting,intersectionRatio,stopPropagation(){},preventDefault(){}});
  }
}
function observeIntersection(node,run){
  // The scroller is known once the turn has put the element into the document.
  queueMicrotask(()=>{
    if(!r.contains(node))return;
    let root=node.parentElement;
    for(;root&&root!==r;root=root.parentElement){
      const state=/*windows{*/windowLists.get(root)/*}else{*/null/*}windows*/;
      if(state&&state.port!==root)continue;
      const {overflowX,overflowY}=getComputedStyle(root);
      if(/auto|scroll|hidden/.test(overflowX)||/auto|scroll|hidden/.test(overflowY))break;
    }
    if(root===r||root===document.scrollingElement)root=null;
    const rootMargin=node.dataset.exactIntersectMargin||"0px",owner=root??r;
    let shared=intersectObservers.get(owner);
    if(!shared)intersectObservers.set(owner,shared=new Map());
    let observer=shared.get(rootMargin);
    if(!observer)shared.set(rootMargin,observer=new IntersectionObserver(intersectReport,{root,rootMargin}));
    retireIntersection(node);
    intersectTargets.set(node,{observer,run});
    observer.observe(node);
  });
}
function retireIntersection(node){
  intersectTargets.get(node)?.observer.unobserve(node);
  intersectTargets.delete(node);
}
