function readerSelection(node,local,source){
  const prefix=document.createRange();
  prefix.setStart(node,0);
  function offset(container,pos,end){
    prefix.setEnd(container,pos);
    let i=prefix.toString().length;
    if(node._ranges){
      let last=0;
      for(const [length,a,b] of node._ranges){
        if(i<length||(i===length&&end)){
          // A character reference or an atom has a place only at its ends.
          if(source&&(a==null||b-a!==length&&i%length))return;
          return a==null?last:i<length?Math.min(a+i,b):b;
        }
        i-=length;
        if(b!=null)last=b;
      }
      return last;
    }
    return i;
  }
  const atEnd=source&&local.startContainer.nodeType===3&&local.startOffset===local.startContainer.length;
  const start=offset(local.startContainer,local.startOffset,atEnd);
  const end=local.collapsed?start:offset(local.endContainer,local.endOffset,true);
  if(start===undefined||end===undefined)return;
  const rects=local.collapsed?[]:Array.from(local.getClientRects(),b=>[b.x,b.y,b.width,b.height,false,false]);
  return [/*tables{*/readerText(node,local)/*}else{*/local.toString()/*}tables*/,start,end,rects];
}/*tables{*/
// A range joins the text of cells. Separate them as the browser does in copied text.
function readerText(node,range){
  if(!node.querySelector('table'))return range.toString();
  const part=range.cloneContents();
  for(const cell of part.querySelectorAll('th+th,td+td'))cell.prepend('\t');
  const lines=part.querySelectorAll('tr,.exact-markdown-table+:not(.exact-markdown-table)');
  for(const [i,line] of lines.entries()){
    const before=document.createRange();
    before.setStart(part,0);before.setEndBefore(line);
    // A block of code before a table ends with a line break of its own.
    if(i&&!line.matches('thead *')||/[^\n]$/.test(before.toString()))line.prepend('\n');
  }
  return part.textContent;
}/*}else{*//*}tables*/
