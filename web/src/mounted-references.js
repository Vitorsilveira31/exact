const refNames=['aria-actions','aria-details','aria-controls','aria-describedby','aria-labelledby','aria-activedescendant','popovertarget','commandfor','data-transformdragfor'/*interest{*/,'data-exact-interestfor'/*}else{*//*}interest*/];
const refAttrs=refNames.map(name=>'data-exact-ref-'+name);
const refSelector=refAttrs.map(name=>'['+name+']').join(',');

function mountedTarget(id,key,command/*copies{*/,copy/*}else{*//*}copies*/){
  const group=focusTargets.get(id);
  if(!group||!r.isConnected)return;
  /*copies{*/let/*}else{*/const/*}copies*/ targets=/*covered{*/command?commandTargets(group,key):/*}else{*//*}covered*/focusRowTargets(group.rows,key)??/*covered{*/liveTargets(group.nodes)/*}else{*/group.nodes/*}covered*/;
  /*copies{*/// Each copy of a component names its own dialog. The number is the dialog's place in the app.
  if(copy!=null)targets=new Set([...targets].filter(node=>/^n\d+/.exec(node.dataset.k)?.[0]==='n'+copy));
  /*}else{*//*}copies*/if(targets.size!==1)return;
  const node=targets.values().next().value;
  /*covered{*/if(command&&inCoveredPage(node))return;
  /*}else{*//*}covered*/if(r.getRootNode().getElementById(node.id)===node)return node;
}
function mountedDialog([command,id/*copies{*/,copy/*}else{*//*}copies*/],key){
  refreshFocusRecords(focusObserver.takeRecords());
  const node=mountedTarget(id,key,true/*copies{*/,copy/*}else{*//*}copies*/);
  if(!(node instanceof HTMLDialogElement)||node.matches(':popover-open'))return;
  /*exits{*//*bound-dialog{*/if(command==='showModal')endBoundExit(node);
  /*}else{*//*}bound-dialog*/if(command==='showModal')node.dispatchEvent(new Event('exact-open'));
  /*}else{*//*}exits*/if(command==='showModal'&&!node.open)node.showModal();
  else if(command==='close'&&node.open/*exits{*/&&node.dispatchEvent(new Event('exact-close',{cancelable:true}))/*}else{*//*}exits*/)node.close();
}

// Public IDs address unique mounts. Keep the row ID for when a second copy appears.
const scopedIds=new WeakMap();
function mountedIds(){
  const root=r.getRootNode();
  for(const [/*form{*/name/*}else{*/id/*}form*/,{nodes}] of focusTargets){
    const live=/*covered{*/liveTargets(nodes)/*}else{*/nodes/*}covered*/;
    const target=live.size===1?live.values().next().value:null;
    for(const node of nodes){
      const scoped=scopedIds.get(node);
      if(scoped&&node!==target){node.id=scoped;scopedIds.delete(node);}
    }/*form{*/
    const id=target?.form?name.replace(/^(?:FIELD_NAMES)$/,'$&@field'):name;/*}else{*//*}form*/
    if(target&&focusRows.get(target)?.[0]&&target.id!==id&&!root.getElementById(id)){
      scopedIds.set(target,target.id);
      target.id=id;
    }
  }
}

function mountedReferences(records){
  if(records.length&&!records.some(record=>record.type==='attributes'||
    [...record.addedNodes,...record.removedNodes].some(node=>node.nodeType===1)))return;
  refreshFocusRecords(focusObserver.takeRecords());
  mountedIds();
  for(const node of r.querySelectorAll(refSelector)){
    for(const [i,attr] of refAttrs.entries()){
      const raw=node.getAttribute(attr);
      if(raw===null)continue;
      const ids=raw.match(/[^\t\n\f\r ]+/g)??[];
      const names=[]/*copies{*/,copies=refNames[i]==='commandfor'?JSON.parse(node.dataset.exactCopy??'[]'):[]/*}else{*//*}copies*/;
      for(const id of ids){
        const target=mountedTarget(id,node.dataset.k?.replace(/^n[0-9]+/,'')/*copies{*/,false,copies.find(([name])=>name===id)?.[1]/*}else{*//*}copies*/);
        if(!target){if(i>1)break;continue;}
        names.push(target.id);
      }
      const name=refNames[i];
      if(!names.length||i>1&&(names.length!==ids.length||i>=5&&ids.length>1))node.removeAttribute(name);
      else if(node.getAttribute(name)!==names.join(' '))node.setAttribute(name,names.join(' '));
    }
  }
  for(const {target,attributeName} of records){
    const index=refAttrs.indexOf(attributeName);
    if(index>=0&&!target.hasAttribute(attributeName))target.removeAttribute(refNames[index]);
  }
}
new MutationObserver(mountedReferences).observe(r,{subtree:true,childList:true,attributes:true,attributeFilter:['id','inert','data-route-top',/*covered{*/'data-route-pane',/*}else{*//*}covered*/...refAttrs]});
mountedReferences([]);
