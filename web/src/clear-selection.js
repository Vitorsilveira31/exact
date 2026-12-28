// Outside a shadow tree, `getRangeAt` reports the tree's host in place of the selected text.
// Firefox can select several ranges. A collapsed range can be the caret of a focused input.
// In a shadow tree, Chromium reports a focused input or textarea as a range around that field.
// A selection within one editor drawn as text belongs to that editor.
function clearSelection(){
  const root=r.getRootNode(),selection=r.ownerDocument.getSelection();
  if(!selection?.rangeCount)return;
  const ranges=root.host&&selection.getComposedRanges?.({shadowRoots:[root]})||Array.from({length:selection.rangeCount},(_,i)=>selection.getRangeAt(i));
  const clears=({collapsed,startContainer:start,startOffset,endContainer:end,endOffset})=>!collapsed&&r.contains(start)&&r.contains(end)&&
    !(start===end&&endOffset===startOffset+1&&start.childNodes[startOffset]?.matches?.('input,textarea'))&&
    !(start.nodeType===1?start:start.parentElement)?.closest('[data-exact-editor],[data-exact-fonts]')?.contains(end);
  if(ranges.every(clears))selection.removeAllRanges();
}
