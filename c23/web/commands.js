// ex_row_key uses text for display and reordering. A reveal also needs
// the scalar type: strings "0" and "true" must not match 0 and true.
const keyTypes=['','string','number','boolean']; // EX_KEY_* in exact.h
export function matchesRowKey(ex,read,i,key) {
  const type=ex.ex_row_key_type(i);
  return type>0 && typeof key===keyTypes[type] &&
    read(ex.ex_row_key(i))===String(key);
}

// A keyed command is consumed by the list. Do not fall back to scrolling
// the container itself when the requested row has gone away.
function scroll(ex,read,doc,items,{id,key,block,inline,behavior,row,offset}) {
  if (key===undefined) {
    doc.getElementById(id)?.scrollIntoView({block,inline,behavior});
    return;
  }
  const i=items.findIndex((item,i)=>item?.el.id===id && ex.ex_visible(i) &&
    read(ex.ex_tag(i))==='list' && (row===undefined || matchesRowKey(ex,read,i,row)));
  if (i<0) return;
  const {el,list}=items[i];
  if (list?.reveal) return list.reveal({key,block,inline,behavior,offset});
  for (let j=0;j<ex.ex_style_count(i);++j) {
    if (read(ex.ex_style_key(i,j))!=='virtualized' || read(ex.ex_style_value(i,j))!=='true') continue;
    const child=items.find((item,n)=>item && ex.ex_parent(n)===i && ex.ex_visible(n) &&
      matchesRowKey(ex,read,n,key));
    if (!child) return;
    child.el.scrollIntoView({block:block??'start',inline:inline??'nearest',
      behavior:offset ? 'instant' : behavior??'auto'});
    if (offset) el.scrollBy({top:offset,behavior:'instant'});
    return;
  }
}

// Run local presentation commands only after the new view is mounted.
// Pop before synchronous focus/blur listeners can re-enter the host.
export function deliverCommands(ex,read,doc,items=[]) {
  for (let kind; (kind=read(ex.ex_effect_kind()));) {
    const args=JSON.parse(read(ex.ex_effect_args()));
    ex.ex_effect_pop();
    if (kind==='focus') {
      if (args.id===undefined) doc.defaultView?.focus();
      else doc.getElementById(args.id)?.focus?.();
    } else if (kind==='blur') {
      const active=doc.activeElement;
      if (active && active!==doc.body && doc.body.contains(active) &&
          (args.id===undefined || active.id===args.id)) active.blur?.();
    } else if (kind==='scrollIntoView') {
      scroll(ex,read,doc,items,args);
    } else if (kind==='setScheme') {
      if (['light','dark','system'].includes(args.scheme))
        doc.documentElement.style.colorScheme=args.scheme==='system' ? '' : args.scheme;
    } else {
      // Unprivileged pages can notify an embedding host without initiating
      // navigation, requesting permissions or touching the system clipboard.
      doc.dispatchEvent(new CustomEvent('exact-command',{detail:{kind,args}}));
    }
  }
}
