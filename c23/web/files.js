import {directoryAccess} from './file-access.js';
import {markdown} from './documents.js';

function modifiers(event) {
  return +event.shiftKey + 2*event.ctrlKey + 4*event.altKey + 8*event.metaKey + 16*!!event.repeat;
}
function viewport(ex) {
  return ex.ex_viewport(innerWidth,innerHeight,+matchMedia('(prefers-reduced-motion:reduce)').matches,
    +matchMedia('(pointer:fine)').matches);
}
export function files(ex,read,write,refresh,items) {
  const access=directoryAccess(ex,read,refresh);
  const actions=new WeakMap();
  viewport(ex);
  addEventListener('resize',()=>{ if (viewport(ex)) refresh(); });
  function row(el,list,index,key,i) {
    function run(fn) {
      if (read(ex.ex_list_key(list,index))!==key || !ex.ex_list_bind(list,index)) return;
      const changed=fn(i);
      ex.ex_list_bind(list,-1);
      if (changed) refresh();
    }
    el.addEventListener('click',event=>run(n=>ex.ex_mouse_press(n,modifiers(event))));
    if (el.dataset.context) {
      actions.set(el,run);
      el.addEventListener('contextmenu',()=>run(n=>ex.ex_event(n,256,write(''))));
    }
  }
  addEventListener('contextmenu',e=>{
    const button=e.target.closest('[data-context]');
    const menu=button && document.getElementById(button.dataset.context);
    if (!menu?.showPopover) return;
    e.preventDefault();
    menu.showPopover();
    menu.style.margin='0';
    const bounds=menu.getBoundingClientRect();
    menu.style.left=Math.max(0,Math.min(e.clientX,innerWidth-bounds.width))+'px';
    menu.style.top=Math.max(0,Math.min(e.clientY,innerHeight-bounds.height))+'px';
  });
  addEventListener('dragstart',e=>{
    const link=e.target.closest('[draggable=true]');
    if (!link) return;
    e.dataTransfer.clearData();
    const text=items.find(item=>item?.el===link)?.old.transfer;
    if (!text) return e.preventDefault();
    e.dataTransfer.setData('text/plain',text);
    e.dataTransfer.effectAllowed='copy';
  });
  addEventListener('keydown',event=>{
    const key=event.key;
    if (event.isComposing || event.defaultPrevented || document.querySelector(':popover-open')) return;
    if (event.target.matches('input,textarea') && !(event.ctrlKey && key.toLowerCase()==='f')) return;
    const ptr=write(key.length===1?key.toLowerCase():key);
    if (!ptr) return;
    function handle(i) {
      const changed=ex.ex_shortcut(i,ptr,modifiers(event));
      if (ex.ex_prevented()) event.preventDefault();
      return changed;
    }
    const run=actions.get(event.target);
    if (run) run(handle);
    else if (handle(0)) refresh();
    if (event.defaultPrevented || event.repeat) return;
    const keys=[event.ctrlKey && 'Control',event.altKey && 'Alt',event.shiftKey && 'Shift',
      event.metaKey && 'Meta',key.length===1?key.toUpperCase():key].filter(Boolean).join('+');
    for (const button of document.querySelectorAll('button[aria-keyshortcuts]:enabled')) {
      if (button.getClientRects().length && button.getAttribute('aria-keyshortcuts')===keys) {
        event.preventDefault();
        button.click();
        break;
      }
    }
  });
  function update() {
    access.update();
    for (let kind; (kind=read(ex.ex_effect_kind()));) {
      const args=JSON.parse(read(ex.ex_effect_args()) || '{}');
      ex.ex_effect_pop();
      if (kind==='copyText') navigator.clipboard?.writeText(args.text).catch(()=>{});
      if (kind==='scrollIntoView')
        items.find(item=>item?.list && item.el.id===args.id && item.el.getClientRects().length)?.list.reveal(args);
    }
    const target=read(ex.ex_take_focus_id());
    if (target) requestAnimationFrame(()=>{
      const el=items.find(item=>item?.el.dataset.testid===target && item.el.getClientRects().length)?.el ||
        document.getElementById(target);
      el?.focus({preventScroll:true});
    });
  }
  return {image:access.image,row,update,markdown};
}
