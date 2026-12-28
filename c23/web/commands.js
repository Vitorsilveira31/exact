// ex_row_key uses text for display and reordering. A reveal also needs
// the scalar type: strings "0" and "true" must not match 0 and true.
const keyTypes=['','string','number','boolean']; // EX_KEY_* in exact.h
export function matchesRowKey(ex,read,i,key) {
  const type=ex.ex_row_key_type(i);
  return type>0 && typeof key===keyTypes[type] &&
    read(ex.ex_row_key(i))===String(key);
}

// A repeated id is meaningful only when the command identifies one live
// element in this app. The platform adapters may supply just a document.
function target(ex,read,doc,items,{id,key,row}) {
  if (!id) return;
  let hit;
  if (!items && key===undefined) hit={el:doc.getElementById(id)};
  for (let i=0;items && i<items.length;i++) {
    const item=items[i];
    if (!item || item.covered || item.el.isConnected===false) continue;
    if (item.el.id===id && ex.ex_visible(i) && !item.el.closest?.('[data-route-frame][inert]') &&
        (row===undefined || matchesRowKey(ex,read,i,row))) {
      if (hit) return;
      hit={el:item.el,list:item.list,i};
    }
    // Virtual rows are mounted inside the list, outside the item table.
    if (item.list && key===undefined && ex.ex_visible(i)) {
      for (const el of item.el.querySelectorAll?.('[id]')??[]) {
        if (el.id!==id || el.closest?.('[data-route-frame][inert]')) continue;
        if (hit) return;
        hit={el};
      }
    }
  }
  if (!hit?.el) return;
  for (let node=hit.el;node;node=node.parentElement) {
    if (node.isConnected===false || node.hasAttribute?.('inert') || node.getAttribute?.('aria-hidden')==='true') return;
    if (node===doc.body) break;
  }
  return hit;
}

export function focusTarget(ex,read,doc,items,id) {
  target(ex,read,doc,items,{id})?.el.focus?.();
}

// A keyed command is consumed by the list. Do not fall back to scrolling
// the container itself when the requested row has gone away.
function scroll(ex,read,doc,items,{id,key,block,inline,behavior,row,offset}) {
  const found=target(ex,read,doc,items,{id,key,row});
  if (!found) return;
  const {el,list,i}=found;
  if (key===undefined) return el.scrollIntoView({block,inline,behavior});
  if (i===undefined || read(ex.ex_tag(i))!=='list') return;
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

import { openRoute } from './route-windows.js';

// Run local presentation commands only after the new view is mounted.
// Pop before synchronous focus/blur listeners can re-enter the host.
export function deliverCommands(ex,read,doc,items) {
  for (let kind; (kind=read(ex.ex_effect_kind()));) {
    const args=JSON.parse(read(ex.ex_effect_args()));
    ex.ex_effect_pop();
    if (typeof BUNDLED_VIDEO!=='undefined' && BUNDLED_VIDEO && kind==='fastSeek') {
      const hit=target(ex,read,doc,items,args);
      if (hit) mediaSeek([hit.el,args.seconds]);
    } else if (typeof WINDOW_COMMANDS!=='undefined' && WINDOW_COMMANDS && kind==='openWindow') {
      openRoute(doc.defaultView,args);
    } else if (kind==='focus') {
      if (args.id===undefined) doc.defaultView?.focus();
      else focusTarget(ex,read,doc,items,args.id);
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
