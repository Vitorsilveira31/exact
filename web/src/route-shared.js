// Moves an element that two adjacent pages name with `sharedElement` (LLP 1013.000 D8).
let sharedNamed=[],sharedShow;
function sharedName(nodes){
  for(const node of sharedNamed)node.style.viewTransitionName='';
  sharedNamed=nodes;
  nodes.forEach((node,i)=>{node.style.viewTransitionName='exact-shared-'+i;});
}
// The page changes at once: its update must not start the second capture of a push.
function sharedDrop(){
  slideAnimation=null;
  sharedName([]);
}
function sharedPage(entry){
  return entry&&r.querySelector(`[data-exact-visit="${entry[0]}"]`);
}
function sharedIn(page){
  const found=new Map();
  for(const node of page?.querySelectorAll('[data-exact-shared]')??[]){
    const name=node.dataset.exactShared;
    if(name&&node.getClientRects().length&&!node.closest('dialog,[popover]'))
      found.set(name,found.has(name)?null:node);
  }
  return found;
}
// A covered page is hidden and keeps its layout, so only its boxes can tell what it shows.
function sharedInView(node){
  if(!node)return false;
  let {left,top,right,bottom}=node.getBoundingClientRect();
  function clip(box){
    left=Math.max(left,box.left);
    top=Math.max(top,box.top);
    right=Math.min(right,box.right);
    bottom=Math.min(bottom,box.bottom);
  }
  clip({left:0,top:0,right:innerWidth,bottom:innerHeight});
  for(let box=node.parentElement;box&&box!==r;box=box.parentElement)
    if(getComputedStyle(box).overflow!=='visible')clip(box.getBoundingClientRect());
  return right>left&&bottom>top;
}
// Each pair is the element of the top page and the one of the page beneath it.
function sharedPairs(){
  const lower=sharedIn(sharedPage(nav.stack.at(-2)));
  if(!lower.size)return [];
  return [...sharedIn(sharedPage(nav.stack.at(-1)))]
    .map(([name,node])=>[node,lower.get(name)])
    .filter(pair=>pair.every(sharedInView));
}
// The names of an opening page are known only after its commit. The page beneath is still mounted
// then, so show it alone once more and capture it with the names that have a pair.
function sharedPush(under,before,types){
  const pairs=sharedPairs(),top=sharedPage(nav.stack.at(-1)),named=sharedNamed.length;
  if(!pairs.length&&!named)return;
  if(!top){
    // This route has no page that could slide.
    slideAnimation.skipTransition();
    sharedName([]);
    return;
  }
  under.dataset.routePane='0';
  const {x,y}=under.getBoundingClientRect();
  if(under!==sharedPage(nav.stack.at(-2))||x!==before.x||y!==before.y){
    // A page in the flow of the document has already moved.
    under.dataset.routePane='';
    if(named)slideAnimation.skipTransition();
    sharedName([]);
    return;
  }
  top.dataset.exactHeld='';
  sharedName(pairs.map(pair=>pair[1]));
  const show=sharedShow=()=>{
    if(sharedShow!==show)return;
    sharedShow=null;
    under.dataset.routePane='';
    delete top.dataset.exactHeld;
    sharedName(pairs.map(pair=>pair[0]));
  };
  let trip;
  try{trip=slideAnimation=document.startViewTransition(show);}
  catch{show();sharedName([]);return;}
  for(const type of types)trip.types.add(type);
  trip.ready.catch(()=>{});
  const finish=()=>{
    show();
    if(slideAnimation!==trip)return;
    slideAnimation=null;
    sharedName([]);
  };
  trip.finished.then(finish,finish);
}
