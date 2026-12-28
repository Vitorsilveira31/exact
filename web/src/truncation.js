// Whether `line-clamp` or `text-overflow` cuts a text. No event tells, so the page reads each
// listening text in the frame after a box, a word, a style or a font has changed.
const cutTexts=new Map();
let cutFrame=0;
// Ranges include the lines after the clamp, even when the box is tall enough
// for all of them. Several runs and the ellipsis can share a line.
function pastClamp(node,limit){
  const range=document.createRange();
  range.selectNodeContents(node);
  let top=-Infinity,bottom=-Infinity;
  for(const rect of range.getClientRects()){
    if(!rect.height)continue;
    // Tight leading lets glyphs overlap. On a new line both edges move down.
    if(rect.top>top&&rect.bottom>bottom){
      if(--limit<0)return true;
      top=rect.top;
    }
    bottom=Math.max(bottom,rect.bottom);
  }
  return false;
}
function readCuts(){
  cutFrame=0;
  for(const [node,text] of cutTexts){
    if(!r.contains(node))continue;
    const style=getComputedStyle(node);
    // An explicit display:block disables the clamp but leaves its number in computed style.
    const clamp=(style.display==='flow-root'||style.display==='-webkit-box')&&parseInt(style.webkitLineClamp);
    // Letters can reach out of a low line, but a hidden line adds its whole height.
    const line=parseFloat(style.lineHeight)||parseFloat(style.fontSize);
    const unwrapped=style.whiteSpace==='nowrap'||style.whiteSpace==='pre';
    const ellipsis=style.overflowX!=='visible'&&style.textOverflow!=='clip';
    const cut=clamp>0&&(node.scrollHeight-node.clientHeight>line/2||pastClamp(node,clamp))||
      unwrapped&&ellipsis&&node.clientWidth>parseFloat(style.paddingLeft)+parseFloat(style.paddingRight)&&
      node.scrollWidth>node.clientWidth;
    if(cut===text.cut)continue;
    text.cut=cut;
    text.run({target:node,truncated:cut,stopPropagation(){}});
  }
}
const cutLater=()=>{if(cutTexts.size)cutFrame||=requestAnimationFrame(readCuts);};
const cutBoxes=new ResizeObserver(cutLater);
const cutChanges=new MutationObserver(cutLater);
// WebKit can resolve ready without sending loadingdone.
const cutLoading=()=>document.fonts.ready.then(cutLater);
function observeCut(node,run){
  if(!cutTexts.size){
    const changes={subtree:true,childList:true,characterData:true,attributes:true};
    cutChanges.observe(document.documentElement,changes);
    cutChanges.observe(r,changes);
    document.fonts?.addEventListener('loading',cutLoading);
    if(document.fonts?.status==='loading')cutLoading();
  }
  cutTexts.set(node,{run});
  cutBoxes.observe(node);
  cutLater();
}
function stopCuts(){
  cutChanges.disconnect();
  document.fonts?.removeEventListener('loading',cutLoading);
  cancelAnimationFrame(cutFrame);
  cutFrame=0;
}
function retireCut(node){
  if(!cutTexts.delete(node))return;
  cutBoxes.unobserve(node);
  if(!cutTexts.size)stopCuts();
}
r.addEventListener('exact-retire',()=>{
  cutTexts.clear();
  cutBoxes.disconnect();
  stopCuts();
});
