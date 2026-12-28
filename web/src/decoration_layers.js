  const {decorations:[value,spans],paints}=row,text=n.value,length=text.length;
  if(!spans.every(span=>Number.isFinite(span[1])&&Number.isFinite(span[2])))return;
  // The one replacement between the app's text and this one moves the ends as a DOM `Range` moves them.
  let from=0,end=value.length,to=length;
  while(from<end&&from<to&&value[from]===text[from])from++;
  // Two emoji can share one half of a surrogate pair, and an end never stands between the halves.
  if(value.codePointAt(from-1)>0xffff)from--;
  while(end>from&&to>from&&value[end-1]===text[to-1]){end--;to--;}
  if(end>from&&value.codePointAt(end-1)>0xffff){end++;to++;}
  const moved=p=>{
    p=Math.min(Math.max(Math.trunc(p),0),value.length);
    return p<=from?p:p<end?from:p+to-end;
  };
  // A later span wins for each colour it sets, and lines add up.
  const layers={};
  for(const [name,...ends] of spans)for(const [layer,highlight] of Object.entries(paints[name]??{}))
    (layers[layer]??=Array(length).fill()).fill(highlight,...ends.map(moved));
