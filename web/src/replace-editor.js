// insertText can issue an input for every line and break. Insert one text
// fragment where supported. HTML can lose a final newline or a null.
function insertLines(text){
  if(text.endsWith('\n')||text.includes('\0'))return;
  const span=document.createElement('span');
  span.textContent=text;
  try{return document.execCommand?.('insertHTML',false,span.innerHTML)}
  catch{return false}
}
function replaceEditor(node,text,[start,end],first,last){
  if(node._styled)return node._styled.replace(text,start,end);
  if(node.maxLength>=0&&text.length>node.maxLength)return;
  node.focus({preventScroll:true});
  if(document.activeElement!==node)return;
  // Native undo restores this range. Keep untouched text outside it.
  node.setSelectionRange(first,last);
  const insert=text.slice(node.selectionStart,text.length-(node.value.length-node.selectionEnd));
  const multiline=insert!=='\n'&&insert.includes('\n');
  let inserted=false;
  function select(e){
    if(e.target!==node)return;
    inserted=true;
    if(multiline)e.stopPropagation();
    else node.setSelectionRange(start,end);
  }
  window.addEventListener('input',select,true);
  try{
    if(!multiline||!insertLines(insert))document.execCommand?.(insert?'insertText':'delete',false,insert);
  }finally{window.removeEventListener('input',select,true)}
  if(inserted&&!multiline)return;
  if(node.value!==text)node.value=text;
  node.setSelectionRange(start,end);
  node.dispatchEvent(new InputEvent('input',{bubbles:true,inputType:'insertReplacementText',data:insert}));
}
