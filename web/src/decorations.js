// Paint the ranges an app computed for a field's text (LLP 1114.007). A browser without
// `createValueRange` or custom highlights shows the plain text.
function syncDecorations(n,row){
  if(!n.createValueRange/*fonts{*//*}else{*/||!globalThis.CSS?.highlights/*}fonts*/)return;
  if(!n._decorated)for(const kind of ['input','compositionend','focusout'])
    // The field's own handler runs first, and it can write the text back.
    n.addEventListener(kind,()=>syncDecorations(n,n._decorated));
  n._decorated=row;
/*fonts{*/  // A composition moves the ranges with the text that it changes.
  if(row.fonts&&n._styled?.follow()||!globalThis.CSS?.highlights)return;
/*}else{*//*}fonts*/  for(const [name,marks] of CSS.highlights)if(name.startsWith('exact-'))
    for(const mark of marks)if(/*fonts{*/
      // WebKit can return a fresh Range wrapper without `field`.
      !(mark.field??=mark.startContainer?.parentElement?.closest('[data-exact-fonts]'))||
      /*}else{*//*}fonts*/mark.field===n||!mark.field.isConnected)marks.delete(mark);
/*fonts{*/  const layers=decorationLayers(n,row),length=n.value.length;
  if(!layers)return;
/*}else{*//*layers*//*}fonts*/  for(const [layer,marks] of Object.entries(layers))for(let i=0,j;i<length;i=j){
    for(j=i+1;j<length&&marks[j]===marks[i];)j++;
    if(!marks[i])continue;
    const name='exact-'+marks[i],mark=n.createValueRange(i,j);
    mark.field=n;
    if(!CSS.highlights.has(name))CSS.highlights.set(name,new Highlight());
    const highlight=CSS.highlights.get(name).add(mark);
    // A line takes the colour of the text below it.
    if(layer>'c')highlight.priority=1;
  }
}
/*fonts{*/function decorationLayers(n,row){
/*layers*/  return layers;
}
// The runs of a field whose decorations change its letters. Each run has one font, and each line
// break is a run of its own.
function decoratedRuns(n){
  const text=n.value,row=n._decorated,runs=[],lines=[];
  const layers=row?Object.values(decorationLayers(n,{...row,paints:row.fonts})??{}):[];
  for(let i=0,j;i<text.length;i=j){
    const end=text[i]==='\n';
    for(j=i+1;!end&&j<text.length&&text[j]!=='\n'&&layers.every(fonts=>fonts[j]===fonts[i]);)j++;
    runs.push([i,j,text.slice(i,j),end?'':layers.map(fonts=>fonts[i]??'').join('')]);
    if(end)lines.push([j]);
  }
  n._pairs=[];n._indents=[];
  n._lines=text?[...lines,[text.length+1]]:null;
  return runs;
}/*}else{*//*}fonts*/