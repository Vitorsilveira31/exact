let caretResize;
function watchCaret(n){
  if(typeof ResizeObserver!=='function')return;
  caretResize??=new ResizeObserver(entries=>{for(const {target} of entries)keepCaret(target);});
  const start=()=>{n._caret=caretView(n);caretResize.observe(n);};
  n.addEventListener('focus',start);
  n.addEventListener('blur',()=>{caretResize.unobserve(n);n._caret=null;});
  // The browser can scroll while rewrapping. Only trust a scroll at the same size.
  n.addEventListener('scroll',()=>{
    const seen=n._caret;
    if(seen&&seen.width===n.clientWidth&&seen.height===n.clientHeight)n._caret=caretView(n);
  });
  if(n===n.getRootNode().activeElement)start();
}
function caretView(n){
  const mirror=document.createElement('div'),style=getComputedStyle(n),{clientWidth:width,clientHeight:height}=n;
  for(const name of ['fontFamily','fontSize','fontStyle','fontWeight','lineHeight','letterSpacing','wordSpacing','tabSize','direction','textAlign','textIndent','textTransform','whiteSpace','wordBreak','overflowWrap','padding'])mirror.style[name]=style[name];
  // Keep the fractional width unless a border or scrollbar takes some of it. Rounding can hide a thin border.
  const sameBox=width===n.offsetWidth&&style.borderInlineWidth==='0px';
  Object.assign(mirror.style,{position:'fixed',visibility:'hidden',display:'block',border:0,margin:0,left:0,top:0,
    boxSizing:sameBox?style.boxSizing:'border-box',width:sameBox?style.width:width+'px'});
  return {mirror,width,height,top:n.scrollTop,extent:n.scrollHeight,value:n.value};
}
function caretLine(n,{mirror,height,extent,value}){
  const at=n.selectionDirection==='backward'?n.selectionStart:n.selectionEnd,rest=document.createElement('span');
  // At the end, measure up from the field's own bottom instead of wrapping the text again.
  const end=at&&extent>height&&at===value.length&&value===n.value;
  // Later paragraphs cannot move the caret line. The rest of its own can: a word wraps as a whole.
  rest.append(end?'\u200b':n.value.slice(at).split('\n',1)[0]+'\n\u200b');
  mirror.replaceChildren(end?'':n.value.slice(0,at),rest);
  r.append(mirror);
  const line=rest.getClientRects()[0],box=mirror.getBoundingClientRect(),scale=box.height/mirror.offsetHeight;
  mirror.remove();
  return line&&[end?extent+(line.top-box.bottom)/scale:(line.top-box.top)/scale,line.height/scale];
}
function keepCaret(n){
  if(!n.isConnected){caretResize.unobserve(n);n._caret=null;}
  if(!n.clientHeight)return;
  const seen=n._caret,view=caretView(n);
  if(seen&&!n.readOnly&&(seen.mirror.style.cssText!==view.mirror.style.cssText||seen.height!==view.height)&&view.extent>view.height){
    const old=caretLine(n,seen),middle=old&&old[0]+old[1]/2-seen.top,line=middle>=0&&middle<seen.height&&caretLine(n,view);
    if(line)n.scrollTo({top:Math.min(line[0],Math.max(n.scrollTop,line[0]+line[1]-view.height)),behavior:'instant'});
  }
  view.top=n.scrollTop;
  n._caret=view;
}
