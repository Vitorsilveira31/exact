// The publisher and the live document fold the same visible head bindings.
// A deeper site wins per field. Equal depths retain source order, so the last
// declaration wins without dropping other fields inherited from ancestors.
export const headTags=[
  ['description','meta','name','description','content'],
  ['image','meta','property','og:image','content'],
  ['canonical','link','rel','canonical','href'],
  ['robots','meta','name','robots','content']
];

function checkUrl(key,value) {
  if (/\p{Cc}|^ *[/\\]{2}/u.test(value) || /^ *[^/?#\\:]*:/.test(value) &&
      !(key==='image' ? /^ *(?:https?:|data:image\/(?:png|jpeg|webp|gif);base64,)/i :
        /^ *(?:https?|mailto|tel):/i).test(value))
    throw Error('Unsafe head '+key+' URL');
}

export function headReader(ex,read,title,items) {
  const sites=[];
  for (let i=0;i<ex.ex_count();++i) {
    if (read(ex.ex_tag(i))!=='head') continue;
    const parent=ex.ex_parent(i);
    let depth=0;
    for (let p=parent;p>=0;p=ex.ex_parent(p)) ++depth;
    sites.push({i,parent,depth});
  }
  sites.sort((a,b)=>a.depth-b.depth);
  return () => {
    const head={title};
    for (const {i,parent} of sites) {
      if (!ex.ex_visible(i) || items?.[parent]?.el.closest('[inert],[data-route-top=false]')) continue;
      for (let j=0;j<ex.ex_style_count(i);++j) {
        const key=read(ex.ex_style_key(i,j)), value=read(ex.ex_style_value(i,j));
        if (key==='image' || key==='canonical') checkUrl(key,value);
        head[key]=value;
      }
    }
    return head;
  };
}

export function metadataTags(head,escape) {
  return headTags.map(([key,tag,attr,name,field])=>head[key]===undefined ? '' :
    '<'+tag+' '+attr+'="'+name+'" '+field+'="'+escape(head[key])+'">').join('');
}
