const composing=new WeakSet();
r.addEventListener('compositionstart',e=>composing.add(e.target),true);
// A field that leaves the page gets no `compositionend`. Its next composition starts with a focus.
for(const type of ['compositionend','focus'])r.addEventListener(type,e=>composing.delete(e.target),true);
// Joins the call just before it.
function selectionThen(after){
  const call=browserCommands.at(-1);
  call[0]=answerSelection;
  call[1]=[call[1],after];
}
// The text and selection of a field, or the outcome of a call that cannot select in it.
function readSelection(node){
  // A modal dialog makes the rest of the page inert without an attribute. The one on top has the focus.
  const top=document.activeElement?.closest('dialog:modal'),dialogs=top?[top]:[...r.querySelectorAll('dialog:modal')];
  // The field of a styled editor is a `div`, which never matches `:disabled`.
  if(node?.selectionStart==null||node.disabled||node.matches(':disabled')||node.closest('[inert],[aria-hidden="true"]')||!node.checkVisibility({visibilityProperty:true})||dialogs.length&&!dialogs.some(dialog=>dialog.contains(node)))return 'unavailable';
  return composing.has(node)&&node.matches(':focus')?'composing':[node.value,node.selectionStart,node.selectionEnd];
}
function answerSelection([call,after],key){
  const refused=held=>typeof held==='string';
  let field;
  focusById(call[1],key,node=>{field=node;});
  let held=readSelection(field);
  if(!refused(held)){
    elementCommand(call,key);
    held=readSelection(field);
  }
  // The other commands of the turn run first, and one of them can change the field again. After
  // the turn its id can also name the field of another page.
  queueMicrotask(()=>{
    const now=refused(held)?held:readSelection(field);
    const kept=!refused(now)&&now.every((value,i)=>value===held[i]);
    turn(after(kept?'selected':refused(now)?now:'unavailable',...(kept?now.slice(1):[-1,-1])));
  });
}
