// The nearest element at or around this one that has an id from the app.
function pointOwner(node){
  if(r.contains(node))for(;node!==r;node=node.parentElement){
    const id=focusEntries.get(node)?.id;
    if(id&&!id.startsWith('_exact_'))return {node,id};
  }
}
function pointHits(x,y){
  refreshFocusRecords(focusObserver.takeRecords());
  // The browser throws for a coordinate that is not finite.
  return Number.isFinite(x)&&Number.isFinite(y)?r.getRootNode().elementsFromPoint?.(x,y)??[]:[];
}
/*one{*/function elementFromPoint(x,y){
  return pointOwner(pointHits(x,y)[0]??null)?.id??null;
}
/*}else{*//*}one*//*all{*/function elementsFromPoint(x,y){
  const hits=new Set(pointHits(x,y)),owners=new Map();
  for(const hit of hits){
    const owner=pointOwner(hit);
    // An owner that the point also hits has its own place in the order.
    if(owner&&(owner.node===hit||!hits.has(owner.node)))owners.set(owner.node,owner.id);
  }
  return [...owners.values()];
}
/*}else{*//*}all*/