function hoverBox(e){
  /* An inline element has a box in each line. A pointer that has left has none. */
  const inside=q=>e.clientX>=q.left&&e.clientX<=q.right&&e.clientY>=q.top&&e.clientY<=q.bottom;
  const boxes=e.type==='pointerenter'?[...e.target.getClientRects()]:[],q=boxes.find(inside)??boxes[0];
  return [q?.x??0,q?.y??0,q?.width??0,q?.height??0,e.pointerType||'mouse'];
}
