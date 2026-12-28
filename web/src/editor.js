// Send UTF-8 text to the shared Markdown engine. Its ranges are UTF-16.
function editorFacts(node,command='',arg=''/*atoms{*/,tokens/*}else{*//*}atoms*/){
/*atoms{*/  if(node._atoms&&!tokens){
    if(command&&node._atoms.plain)return;
    if(!command){
      const token=node._atoms.tokens?.find(([a,b])=>a===node.selectionStart&&b===node.selectionEnd);
      if(node._atoms.plain||token)return tokenSelection(node,token);
    }
  }
/*}else{*//*}atoms*/  if(!liveReader?.edit/*atoms{*/&&!tokens/*}else{*//*}atoms*/)return;
  const encode=new TextEncoder(),source=encode.encode(node.value),name=encode.encode(command),value=encode.encode(arg);
  const split=source.length+name.length,total=split+value.length;
  const at=liveReader.prepare(total);
  if(!at)return;
  const bytes=new Uint8Array(liveReader.memory.buffer,at,total);
  bytes.set(source);bytes.set(name,source.length);bytes.set(value,split);
  const result=/*atoms{*/tokens?liveReader.tokens(source.length,split,!node._atoms.plain):
    /*}else{*//*}atoms*/liveReader.edit(node.selectionStart,node.selectionEnd,source.length,split);
  if(result)return JSON.parse(new TextDecoder().decode(new Uint8Array(liveReader.memory.buffer,result,liveReader.size())));
}
/*format{*/// Unbound fields also need composition tracking.
for(const type of ['compositionstart','compositionend','input','focusout']){
  r.addEventListener(type,e=>{
    const n=e.target;
    if(!n.hasAttribute('data-exact-editor'))return;
    if(type==='input'&&!e.isTrusted||type==='focusout'&&document.hidden)return;
    n._formatComposing=type==='compositionstart'||e.isComposing===true;
  },true);
}
/*}else{*//*}format*/const canFormat=n=>n?.hasAttribute('data-exact-editor')&&!n.readOnly&&!n.disabled&&!n.composing&&!n._eventComposing&&!n._formatComposing;
function formatEditor(node,name,arg){
  if(!canFormat(node))return;
  const edit=editorFacts(node,name,arg);
  if(!edit?.replacements?.length)return;
  const source=node.value,parts=[];
  let at=0;
  for(const [from,to,replacement] of edit.replacements){
    parts.push(source.slice(at,from),replacement);
    at=to;
  }
  parts.push(source.slice(at));
  replaceEditor(node,parts.join(''),edit.selection,edit.replacements[0][0],at);
  return true;
}
// Run after the field's own key handler so an app can cancel any shortcut.
function editorKey(e){
  if(e.key==null||e.defaultPrevented||e.isComposing||e.keyCode===229||e.altKey)return;
  const mod=e.ctrlKey!==e.metaKey,key=e.key.toLowerCase();
  const command=mod?(e.shiftKey?(key==='x'&&'strike'):(key==='b'?'bold':key==='i'&&'italic')):
    !e.ctrlKey&&key==='enter'&&(e.shiftKey?'newline':editorReturn(e.target));
  if(command&&formatEditor(e.target,command))e.preventDefault();
}
function editorReturn(field){
  return field.dataset.markdownParagraphs==='true'?'paragraph':'newline';
}
// A virtual keyboard may send a textarea line break without a key event.
function editorBreak(e){
  if(!e.cancelable||e.defaultPrevented||e.isComposing)return;
  if(e.inputType!=='insertParagraph'&&e.inputType!=='insertLineBreak')return;
  if(formatEditor(e.target,editorReturn(e.target)))e.preventDefault();
}
r.addEventListener('focusin',e=>{
  if(!e.target.hasAttribute('data-exact-editor'))return;
  e.target.addEventListener('keydown',editorKey);
  e.target.addEventListener('beforeinput',editorBreak);
},true);
