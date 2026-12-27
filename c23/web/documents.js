export function save({text,suggestedName}) {
  const type=suggestedName.endsWith('.json') ? 'application/json' :
    suggestedName.endsWith('.tsv') ? 'text/tab-separated-values;charset=utf-8' :
    suggestedName.endsWith('.m3u8') ? 'audio/x-mpegurl;charset=utf-8' : 'text/markdown;charset=utf-8';
  const url=URL.createObjectURL(new Blob([text],{type}));
  const link=document.createElement('a');
  link.download=suggestedName;
  link.href=url;
  link.click();
  setTimeout(()=>URL.revokeObjectURL(url),60000);
}

// Keep model output inert. Only text and the local styles for headings,
// emphasis and code are projected. Images and links stay literal.
export function markdown(el,text) {
  const fragment=document.createDocumentFragment();
  let code=false;
  for (const line of text.split('\n')) {
    if (/^\s*```/.test(line)) { code=!code; continue; }
    if (fragment.lastChild) fragment.append('\n');
    const heading=!code && line.match(/^(#{1,6})\s+/);
    const span=document.createElement('span');
    if (heading) {
      span.style.fontWeight='700';
      span.style.fontSize=[1.68,1.31,1.19,1,1,1][heading[1].length-1]+'em';
    }
    if (code) {
      span.style.fontFamily='ui-monospace,monospace';
      span.textContent=line;
    } else {
      for (const part of line.slice(heading ? heading[0].length : 0).split(/(\*\*[^*]+\*\*|\*[^*]+\*|`[^`]+`)/)) {
        const tag=part.startsWith('**') && part.endsWith('**') ? 'strong' :
          part.startsWith('*') && part.endsWith('*') ? 'em' :
          part.startsWith('`') && part.endsWith('`') ? 'code' : '';
        if (!tag) { span.append(part); continue; }
        const node=document.createElement(tag),n=tag==='strong'?2:1;
        node.textContent=part.slice(n,-n);
        span.append(node);
      }
    }
    fragment.append(span);
  }
  el.replaceChildren(fragment);
}

// Files are opened only through the browser's chooser. Chromium may refuse
// the initial prompt until the user presses the contract's Try again button.
async function choose() {
  if (window.showOpenFilePicker) {
    const [file]=await window.showOpenFilePicker({
      multiple:false,types:[{description:'JSON conversation',accept:{'application/json':['.json']}}]
    });
    return file.getFile();
  }
  if (!navigator.userActivation?.isActive) return null;
  return new Promise(resolve=>{
    const field=document.createElement('input');
    field.type='file';
    field.accept='.json,application/json';
    field.onchange=()=>resolve(field.files[0]);
    field.oncancel=()=>resolve(null);
    if (field.showPicker) field.showPicker();
    else field.click();
  });
}

export function conversation(ex,read,write,refresh,items) {
  let opening=false;
  async function open() {
    if (opening) return;
    opening=true;
    let ptr=0,length=0;
    try {
      const file=await choose();
      if (file && file.size<=1048576) {
        const data=new Uint8Array(await file.arrayBuffer());
        ptr=ex.ex_response_buffer();
        const buffer=new Uint8Array(ex.memory.buffer,ptr,data.length+1);
        buffer.set(data);
        buffer[data.length]=0;
        length=data.length;
      }
    } catch {
      ptr=0;
    }
    opening=false;
    ex.ex_open_document(ptr,length);
    refresh();
  }
  addEventListener('keydown',event=>{
    if (event.isComposing || event.defaultPrevented) return;
    const mods=+event.shiftKey + 2*event.ctrlKey + 4*event.altKey + 8*event.metaKey;
    const key=event.key;
    const input=event.target.matches?.('input,textarea,[contenteditable=true]');
    if (input && key!=='F3' && !(event.ctrlKey && key.toLowerCase()==='f')) return;
    const ptr=write(key);
    if (ptr && ex.ex_shortcut(0,ptr,mods)) {
      const handled=ex.ex_prevented();
      refresh();
      if (handled) { event.preventDefault(); return; }
    }
    const keys=[event.ctrlKey && 'Control',event.altKey && 'Alt',event.shiftKey && 'Shift',
      event.metaKey && 'Meta',key.length===1?key.toUpperCase():key].filter(Boolean).join('+');
    for (const button of document.querySelectorAll('button[aria-keyshortcuts]')) {
      if (!button.disabled && button.getClientRects().length && button.getAttribute('aria-keyshortcuts')===keys) {
        event.preventDefault();
        button.click();
        return;
      }
    }
  });
  function update() {
    for (let kind; (kind=read(ex.ex_effect_kind()));) {
      const args=JSON.parse(read(ex.ex_effect_args()) || '{}');
      ex.ex_effect_pop();
      if (kind==='openDocument') open();
      if (kind==='saveFile') save(args);
      if (kind==='copyText') navigator.clipboard?.writeText(args.text).catch(()=>{});
      if (kind==='scrollIntoView') {
        const item=items.find(item=>item?.list && item.el.id===args.id && item.el.getClientRects().length);
        item?.list.reveal(args);
      }
    }
    items[ex.ex_take_focus_target()]?.el.focus();
  }
  return {update,markdown};
}
