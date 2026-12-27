import {markdown} from './documents.js';

const key='com.exact.fieldbook.v1';
const maxSize=1048576;
const id=name=>document.querySelector('[data-testid="'+name+'"]');

export function fieldbook(ex,read,write,refresh) {
  const encoder=new TextEncoder();
  let baseline=null, version, blocked=false, warning;
  function warn(message) {
    if (!warning) {
      warning=document.createElement('div');
      warning.setAttribute('role','alert');
      Object.assign(warning.style,{position:'fixed',bottom:'0',left:'0',right:'0',padding:'8px',
        background:'Canvas',color:'CanvasText',borderTop:'1px solid',zIndex:10});
      document.body.append(warning);
    }
    warning.textContent=message;
  }
  function failed(message) {
    blocked=true;
    warn(message+' Copy your changes before reloading.');
  }
  function restore(data) {
    if (data.length>maxSize) return false;
    const bytes=encoder.encode(data);
    if (!bytes.length || bytes.length>maxSize) return false;
    const ptr=ex.ex_response_buffer();
    const buffer=new Uint8Array(ex.memory.buffer,ptr,bytes.length+1);
    buffer.set(bytes);
    buffer[bytes.length]=0;
    if (!ex.ex_book_restore(ptr,bytes.length)) return false;
    baseline=data;
    return true;
  }
  try {
    const saved=localStorage.getItem(key);
    if (saved!==null && !restore(saved)) failed('Could not load the stored library. Saving is paused.');
  } catch { failed('Local storage is unavailable.'); }
  version=ex.ex_book_version();

  // The C library includes the unsaved draft. Never replace an open draft
  // with another window's snapshot or overwrite a newer revision on disk.
  function reconcile() {
    if (blocked) return;
    try {
      const current=localStorage.getItem(key);
      if (current===baseline) return;
      // Drafts are recovery data for the writer. An idle second window
      // observes the published revision only, so it cannot autosave a
      // first window's in-progress draft on the next tick.
      if (!ex.ex_book_dirty() && current?.length<=maxSize && JSON.parse(current).draft) return;
      if (ex.ex_book_dirty() || current===null || !restore(current))
        return failed('The library changed in another window. Saving is paused.');
      version=ex.ex_book_version();
      refresh();
    } catch { failed('Could not read the stored library.'); }
  }
  function persist() {
    if (blocked || version===ex.ex_book_version()) return;
    const data=read(ex.ex_book_data());
    if (!data || encoder.encode(data).length>maxSize)
      return failed('The library exceeds local storage limits.');
    try {
      if (localStorage.getItem(key)!==baseline)
        return failed('The library changed in another window. Saving is paused.');
      localStorage.setItem(key,data);
      baseline=data;
      version=ex.ex_book_version();
    } catch { failed('Could not save the library locally.'); }
  }
  function input(i,el) {
    const ptr=write(el.value,0,16385);
    if (ptr && ex.ex_input(i,ptr)) {
      if (!blocked) { warning?.remove(); warning=null; }
      refresh();
    } else {
      el.value=read(ex.ex_text(i));
      if (!blocked) warn('The edit exceeded the field limit and was not applied.');
    }
  }
  function preview(el,value) {
    el.setAttribute('role','textbox');
    el.setAttribute('aria-readonly','true');
    el.tabIndex=0;
    markdown(el,value||el.getAttribute('placeholder')||'');
  }
  function update() {
    persist();
    while (read(ex.ex_effect_kind())) {
      if (read(ex.ex_effect_kind())==='openWindow')
        window.open(location.href,'_blank','noopener,noreferrer');
      ex.ex_effect_pop();
    }
  }

  function workspace() {
    for (const [pane,range] of [['sidebar','sidebar-size'],['note-list-pane','list-size']]) {
      const column=id(pane), field=id(range), handle=document.createElement('div');
      if (!column || !field) continue;
      Object.assign(handle.style,{position:'absolute',right:'-3px',width:'7px',top:'0',bottom:'0',
        cursor:'col-resize',touchAction:'none',zIndex:2,userSelect:'none'});
      column.append(handle);
      let start;
      handle.addEventListener('pointerdown',e=>{
        if (e.button || !e.isPrimary) return;
        start=e.clientX-field.valueAsNumber;
        handle.setPointerCapture(e.pointerId);
      });
      handle.addEventListener('pointermove',e=>{
        if (!handle.hasPointerCapture(e.pointerId)) return;
        field.valueAsNumber=e.clientX-start;
        field.dispatchEvent(new Event('input'));
      });
    }
    addEventListener('storage',e=>{ if (e.key===key || e.key===null) reconcile(); });
    function focus() {
      if (document.hasFocus()) reconcile();
      if (ex.ex_book_focus(+document.hasFocus())) refresh();
    }
    addEventListener('focus',focus);
    addEventListener('blur',focus);
    focus();
    addEventListener('keydown',e=>{
      if (e.defaultPrevented || !e.metaKey || e.altKey || e.ctrlKey || e.repeat ||
          e.isComposing || ex.ex_dialog()>=0) return;
      const key='Meta+'+(e.shiftKey?'Shift+':'')+e.key.toUpperCase();
      for (const button of document.querySelectorAll('button[aria-keyshortcuts]:enabled')) {
        if (button.getAttribute('aria-keyshortcuts')!==key || !button.getClientRects().length) continue;
        e.preventDefault();
        button.click();
        break;
      }
    });
  }
  return {input,preview,update,workspace};
}
