function langOf(id,key,page){
  refreshFocusRecords(focusObserver.takeRecords());
  const group=focusTargets.get(id),nodes=group&&(/*lang.targets*/);
  if(nodes?.size===1)for(let node=nodes.values().next().value;node&&node!==r;node=node.parentElement){
    const lang=node.getAttribute('lang');
    if(lang!=null)return lang;
  }
  return page;
}
