function writeTextarea(n,value){
  const old=n.value;
  if(old===value)return;
  if(n!==document.activeElement||/*atoms{*/!n._styled&&(/*}else{*//*}atoms*/!old/*control.unsupported*//*atoms{*/)/*}else{*//*}atoms*/){n.value=value;return}
  if(value/*control.single*/)value=value.replace(/[\r\n]/g,'');
  let i=0,end=old.length,to=value.length;
  while(i<end&&old[i]===value[i])i++;
  for(;end>i&&to>i&&old[end-1]===value[to-1];end--)to--;
  let {selectionStart:a,selectionEnd:b,selectionDirection}=n;
  if(b>i){
    // Shift a selection in the unchanged suffix. Drop a selection over new text.
    b=Math.max(b,end)-end+to;
    a=a<end?b:a-end+to
  }
  // A new character can span an end of the selection. Put the caret after it.
  if(Intl.Segmenter)for(const p of [a,b]){
    const c=new Intl.Segmenter().segment(value).containing(p);
    if(c?.index<p)a=b=c.index+c.segment.length
  }
/*atoms{*/  if(n._styled)return n._styled.rewrite(value,a,b);
/*}else{*//*}atoms*/  n.setRangeText(value.slice(i,to),i,end);
  n.setSelectionRange(a,b,selectionDirection)
}
