// Match the previous view before any sibling can move a departing box.
let exitView;
const exitMotion=matchMedia('(prefers-reduced-motion: reduce)'),exitCopies=new Set();
function patch(parent,rows,...rest){
  if(parent!==r)return patchContent(parent,rows,...rest);
  // The keyed writer owns only live children. Take the copies out and
  // remember where they were on the screen.
  for(const entry of exitCopies){
    if(entry.layer.isConnected)entry.at=exitPoint(entry.mark=entry.layer);
    else retireExit(entry);
  }
  for(const {layer} of exitCopies)layer.remove();
  let leaving=[];
  try{
    const lost=departing(rows);
    patchContent(parent,rows,...rest);
    exitView=rows;
    for(const entry of leaving=lost)exitCopies.add(entry);
  }finally{
    placeExits();
  }
  leaving.forEach(playExit);
}
function departing(rows){
  const leaving=[];
  /*slide{*/if(published?.stack.at(-1)?.[0]!==routeTop()[0]){
    clearExits();
    exitView=null;
  }/*}else{*//*}slide*/
  if(exitView&&!exitMotion.matches){
    function visit(parent,before,after,removed){
      if(before===after||!Array.isArray(before))return;
      const next=new Map(after?.map(row=>[row.key,row]));
      for(const entry of exitCopies){
        if(entry.owner===parent&&next.has(entry.key))retireExit(entry);
      }
      let nodes;
      /*windows{*/
      // Slots keep their positions until the next frame. The key index
      // already reflects every intervening change to the collection.
      const list=windowLists.get(parent);
      if(list){
        nodes=new Map();
        const mounted=[];
        for(const slot of list.slots.values()){
          const key=slot.dataset.k.slice(2);
          const item=before[list.keys.get(key)];
          if(!item||!slot.firstElementChild)continue;
          nodes.set(key,slot.firstElementChild);
          mounted.push(item._r||item);
/*lazy{*/          const kept=next.get(key);
          if(kept?._w)next.set(key,kept._r||windowResolve(slot,kept));
/*}else{*//*}lazy*/        }
        before=mounted;
      }
      /*}else{*//*}windows*/
      for(const row of before){
        const kept=next.get(row.key);
        if(row===kept||kept&&kept.children===row.children)continue;
        const lost=removed||(!kept&&{owner:parent,key:row.key});
        /*groups{*/if(row.group){
          visit(parent,row.children,kept?.children,lost);
          continue;
        }/*}else{*//*}groups*/
        nodes??=new Map(Array.from(parent.children,n=>[n._k??n.dataset.k,n]));
        const node=nodes.get(row.key);
        if(!node)continue;
        if(lost&&row.exit)captureExit(node,row.exit,lost,leaving);
        else visit(node,row.children,kept?.children,lost);
      }
    }
    visit(r,exitView,rows);
  }
  return leaving;
}

function captureExit(node,effects,lost,leaving){
  const box=node.getBoundingClientRect();
  if(!box.width||!box.height)return;
  const copy=node.cloneNode(true),css=getComputedStyle(node);
  if(typeof effects==='function')effects=effects(css);
  /*fields{*/
  // Cloning keeps a field's edited value and loses every scroll offset.
  const offsets=[];
  exitNodes(node).forEach(({scrollLeft:left,scrollTop:top},i)=>{
    if(left||top)offsets.push([i,{left,top,behavior:'instant'}]);
  });
  /*}else{*//*}fields*/
  copy.inert=true;
  copy.setAttribute('aria-hidden','true');
  for(const element of exitNodes(copy)){
    for(const attr of element.getAttributeNames()){
      if(/^data-(destructive|exact-(layout|control|mode|ink|material|blur|own-ink))$/.test(attr))continue;
      if(attr.startsWith('data-')||['id','name','form','autofocus'].includes(attr))element.removeAttribute(attr);
    }
  }
  /*modes{*/
  for(const name of css)if(name.startsWith('--exact-mode-'))copy.style.setProperty(name,css.getPropertyValue(name));
  /*}else{*//*}modes*/
  // The holder has no size, so take the box from the used values. A shorthand can
  // return an authored percentage. The transforms and the opacity hold what a
  // running animation shows.
  for(const name of ['font','lineHeight','color','colorScheme','direction','textAlign',
                     'letterSpacing','wordSpacing','whiteSpace','paddingTop','paddingRight',
                     'paddingBottom','paddingLeft','boxSizing','width','height',
                     'opacity','translate','rotate','scale','transform'])copy.style[name]=css[name];
  // An inline box has no used width.
  if(css.width==='auto')Object.assign(copy.style,{boxSizing:'border-box',width:node.offsetWidth+'px',height:node.offsetHeight+'px'});
  Object.assign(copy.style,{
    position:'absolute',margin:0,inset:'auto',left:0,top:0,minWidth:0,minHeight:0,maxWidth:'none',maxHeight:'none',
    pointerEvents:'none',transition:'none',animation:'none'
  });
  // The holder stands in the parent of the departing box and takes its clips,
  // effects and transforms. Layout containment keeps it out of the scroll range.
  const layer=document.createElement('div');
  layer.dataset.exactLeaving='';
  layer.style.cssText='position:'+(css.position==='fixed'?'fixed':'absolute')+';left:0;top:0;width:0;height:0;contain:layout;z-index:'+css.zIndex;
  const axes=['left','top'].map(side=>{
    const probe=document.createElement('div');
    probe.style.cssText='position:absolute;left:0;top:0;'+side+':100px';
    return probe;
  });
  layer.append(copy,...axes);
  leaving.push({...lost,copy,layer,axes,effects,at:exitPoint(node),mark:copy,animations:[],/*ends{*/node,/*}else{*//*}ends*//*fields{*/offsets/*}else{*//*}fields*/});
}
// A transform moves the center of a box as it moves the box.
function exitPoint(node){
  const {x,y,width,height}=node.getBoundingClientRect();
  return [x+width/2,y+height/2];
}
function placeExits(){
  for(const entry of exitCopies){
    if(!entry.owner.isConnected){
      retireExit(entry);
      continue;
    }
    /*windows{*/
    // Commit the shorter rail before measuring. It can clamp the scroll offset.
    for(let box=entry.owner;box&&box!==r;box=box.parentElement){
      const state=windowLists.get(box);
      if(state?.shorter)windowBand(box,state);
    }
    /*}else{*//*}windows*/
    entry.owner.append(entry.layer);
  }
  // Read every position before moving a copy, so the browser lays out once.
  const moves=Array.from(exitCopies,entry=>{
    const {copy,layer,axes,mark,at}=entry;
    const from=(node,[x,y])=>{const p=exitPoint(node);return [p[0]-x,p[1]-y];};
    const origin=exitPoint(layer),[a,b]=from(axes[0],origin),[c,d]=from(axes[1],origin);
    const [x,y]=from(mark,at),area=b*c-a*d,scale=100/area;
    // A parent that is hidden or scaled to nothing has no place for the copy.
    if(!area)return ()=>retireExit(entry);
    // Parents can be scaled or turned. The axes show 100px of their coordinates.
    return ()=>{
      copy.style.left=parseFloat(copy.style.left)+(x*d-y*c)*scale+'px';
      copy.style.top=parseFloat(copy.style.top)+(y*a-x*b)*scale+'px';
    };
  });
  for(const move of moves)move();
  /*fields{*/for(const {copy,offsets} of exitCopies){
    if(!offsets.length)continue;
    const nodes=exitNodes(copy);
    for(const [i,to] of offsets)nodes[i].scroll(to);
  }/*}else{*//*}fields*/
}
function exitNodes(node){
  return [node,...node.querySelectorAll('*')];
}
function playExit(entry){
  const {copy,effects}=entry;
  entry.animations=effects.map(([frames,timing])=>copy.animate(frames,timing));
  Promise.allSettled(entry.animations.map(a=>a.finished)).then(()=>retireExit(entry));
/*ends{*/  // Reduce Motion takes the copies away at once, which ends the motion as well.
  entry.node._move=Promise.all(entry.animations.map(a=>a.finished)).then(()=>true,()=>exitMotion.matches);
/*}else{*//*}ends*/}
function retireExit(entry){
  if(!exitCopies.delete(entry))return;
  entry.layer.remove();
  for(const a of entry.animations)a.cancel();
}
function clearExits(){
  for(const entry of exitCopies)retireExit(entry);
}
exitMotion.addEventListener('change',clearExits/*embed{*/,{signal:routeEmbedAc.signal}/*}else{*//*}embed*/);
addEventListener('pagehide',clearExits);
/*embed{*/routeEmbedAc.signal.addEventListener('abort',clearExits);/*}else{*//*}embed*/
