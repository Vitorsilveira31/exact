// `motion(transition="none")`. The layout script hears `exact-still` before the patch, to play what
// earlier changes began, and after it, to land the boxes that this update moves.
const stillTransitions=()=>r.getAnimations({subtree:true}).filter(a=>a instanceof CSSTransition);
const landing=land=>r.dispatchEvent(new CustomEvent('exact-still',{detail:land}));
function beginStill(){
  landing(false);
  return new Set(stillTransitions());
}
function endStill(held){
  // A child that inherits the value starts its own transition once its parent's has ended.
  for(let depth=0;depth<64;depth++){
    const started=stillTransitions().filter(a=>!held.has(a));
    if(!started.length)break;
    for(const a of started)a.cancel();
  }
  landing(true);
}
