// Names the text of each field that has given a range. A change of the text ends the name, and
// with it every range that carries it (LLP 1258.001 D3.2).
const rangeTexts=new Map(),rangeComposing=new WeakSet();
function seeRanges(){
  for(const [mount,held] of rangeTexts){
    const {node}=held;
    if(!node.isConnected||node._retired)rangeTexts.delete(mount);
    else if(node.value!==held.text){held.text=node.value;held.edits++}
  }
}
r.addEventListener('input',seeRanges,true);
r.addEventListener('compositionstart',e=>rangeComposing.add(e.target),true);
// A field that leaves the page gets no `compositionend`. Its next composition starts with a focus.
for(const type of ['compositionend','focus'])r.addEventListener(type,e=>rangeComposing.delete(e.target),true);
function textRange(node){
  seeRanges();
  let [mount,held]=[...rangeTexts].find(([,held])=>held.node===node)??[];
  if(!held){
    mount=Math.random().toString(36).slice(2);
    rangeTexts.set(mount,held={node,text:node.value,edits:0});
  }
  return [node.selectionStart??0,node.selectionEnd??0,mount+'.'+held.edits];
}
// Checks a range and replaces its text, in one step with one Undo.
function commitRange([[first,last,name],replacement,start=first,end=last]){
  const [mount,edits]=name.split('.');
  seeRanges();
  const held=rangeTexts.get(mount);
  if(!held)return ['stale',null];
  const {node,text}=held;
  // The focus that an edit needs would also end the composition of another field.
  if(rangeComposing.has(node)||replacement!==null&&rangeComposing.has(document.activeElement))return ['composing',null];
  if(held.edits!==+edits)return ['stale',null];
  // A modal dialog makes the rest of the page inert without an attribute. The one on top has the focus.
  const top=document.activeElement?.closest('dialog:modal'),dialogs=top?[top]:[...r.querySelectorAll('dialog:modal')];
  // The field of a styled editor is a `div`, which never matches `:disabled`.
  if(node.readOnly||node.disabled||node.matches(':disabled')||node.closest('[inert]')||node.selectionStart==null||!node.checkVisibility({visibilityProperty:true})||dialogs.length&&!dialogs.some(dialog=>dialog.contains(node)))return ['readonly',null];
  const invalid=at=>!Number.isInteger(at)||at<0||at>text.length||at>0&&/^[\ud800-\udbff][\udc00-\udfff]/.test(text.slice(at-1,at+1));
  if(start>first||end<last||invalid(start)||invalid(end))return ['invalid',null];
  if(replacement===null)return ['current',[start,end,name]];
  let insert=replacement.replace(/\r\n?/g,'\n');
  if(node.matches('input'))insert=insert.replaceAll('\n','');
  // A selection of the range moves behind the new text. Any other stays on its text.
  const next=document.createElement('textarea'),{selectionStart,selectionEnd}=node;
  next.value=text;
  next.setSelectionRange(selectionStart,selectionEnd);
  next.setRangeText(insert,start,end,selectionStart===start&&selectionEnd===end?'end':'preserve');
  if(insert||start<end){
    // The limit is for the person. The browser records an Undo only in the focused field.
    const limit=node.getAttribute('maxlength'),focused=document.activeElement;
    node.removeAttribute('maxlength');
    try{replaceEditor(node,next.value,[next.selectionStart,next.selectionEnd],start,end)}
    finally{
      if(limit!==null)node.setAttribute('maxlength',limit);
      if(focused===document.body)node.blur();
      else if(focused!==node)focused?.focus({preventScroll:true});
    }
  }
  seeRanges();
  if(rangeTexts.has(mount)&&node.value===next.value)return ['applied',[start,start+insert.length,mount+'.'+held.edits]];
  return [node.value===text?'readonly':'applied',null];
}
// Runs after the turn that sent it, whose patch can still change the field.
function rangeStart(entry){
  const {capability,request:{range}}=entry;
  Promise.resolve().then(()=>commitRange(range))
    .then(value=>complete(capability,{value}),why=>complete(capability,{kind:'Refused',message:String(why)}));
}
