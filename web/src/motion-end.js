// `motion("card", then=advance)`. The action runs once each motion that its update starts on the
// element has ended. It never runs if another change takes one of them over.
const motionWaits=new Set(),lessMotion=matchMedia('(prefers-reduced-motion: reduce)');
// The browser cancels a transition when it reads the styles again. Without this read, a transition
// that another update reversed could still report its end in the next frame.
const motionChanges=new MutationObserver(checkMotions);
function checkMotions(){
  for(const wait of motionWaits)for(const node of wait.nodes){
    if(node.getAnimations().some(a=>wait.names.has(a.transitionProperty)&&!wait.motions.includes(a)))wait.lost=true;
  }
}
const elementMotions=node=>node.getAnimations().filter(a=>a.id!=='exact-move'&&a.timeline===document.timeline&&
  a.effect.getComputedTiming().endTime<Infinity&&!(a instanceof CSSAnimation&&a.playState==='paused'));
function motionTarget(id,key){
  refreshFocusRecords(focusObserver.takeRecords());
  const group=focusTargets.get(id),nodes=group&&(/*motion.targets*/);
  return nodes?.size===1?nodes.values().next().value:null;
}
// Notes what already moves before the patch. The wait begins before the other commands, since a
// focus command can run another update.
function beginMotion(id,key,after){
  const node=motionTarget(id,key),at=browserCommands.findLastIndex(([apply])=>apply===awaitMotion);
  browserCommands.splice(at+1,0,[awaitMotion,{id,after,node,held:node?elementMotions(node):[],own:node?._move},key]);
}
let motionStarts=[];
// Runs once the commands have closed what they close, or before the next update of the same task,
// which can take the motions over.
function startMotions(){
  const starts=motionStarts;
  if(!starts.length)return;
  motionStarts=[];
  // The layout script plays its part of the update now.
  r.dispatchEvent(new CustomEvent('exact-still',{detail:false}));
  for(const start of starts)start();
}
function awaitMotion({id,after,node:before,held,own},key){
  const target=motionTarget(id,key);
  // The page that this update opened has an element of its own. One that the update removed can
  // still play its exit.
  const nodes=new Set((target&&before?.isConnected?[target]:[before,target]).filter(Boolean));
  if(!motionStarts.length)queueMicrotask(startMotions);
  motionStarts.push(()=>{
    const motions=[...nodes].flatMap(elementMotions).filter(a=>!held.includes(a));
    const ends=[...nodes].map(node=>node._move).filter(end=>end&&end!==own);
    const wait={nodes,motions,names:new Set(motions.map(a=>a.transitionProperty).filter(Boolean))};
    // Reduce Motion lands a spring that a script plays. CSS transitions and animations keep their time.
    for(const a of motions)ends.push(a.finished.then(()=>true,()=>lessMotion.matches&&a.constructor===Animation));
    if(!motionWaits.size)motionChanges.observe(r,{subtree:true,childList:true,attributes:true});
    motionWaits.add(wait);
    Promise.all(ends).then(ends=>{
      motionWaits.delete(wait);
      if(!motionWaits.size)motionChanges.disconnect();
      if(!wait.lost&&ends.every(Boolean))turn(after());
    });
  });
}
