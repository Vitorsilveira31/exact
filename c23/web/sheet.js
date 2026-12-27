import {desktop} from './desktop.js';
import {save} from './documents.js';
import { calculate, sortRows } from '../../apps/sheet/app.ts';

const types={description:'Tables',accept:{'text/tab-separated-values':['.tsv'],'text/csv':['.csv']}};
async function selectFile() {
  if (window.showOpenFilePicker) {
    const [handle]=await window.showOpenFilePicker({multiple:false,types:[types]});
    return handle.getFile();
  }
  return new Promise((resolve,reject)=>{
    const input=document.createElement('input');
    input.type='file';
    input.accept='.tsv,.csv';
    input.onchange=()=>resolve(input.files[0]);
    input.oncancel=()=>reject(new DOMException('Cancelled','AbortError'));
    if (input.showPicker) input.showPicker(); else input.click();
  });
}
// Match the document choices offered by host/windows/sheet/main.rs.
function chooseTable() {
  return new Promise(resolve=>{
    const menu=document.createElement('dialog');
    menu.setAttribute('aria-label','Open or create a table');
    Object.assign(menu.style,{padding:'22px',border:'1px solid GrayText',borderRadius:'10px'});
    const title=document.createElement('div');
    title.textContent='Open or create a table';
    Object.assign(title.style,{fontWeight:'600',marginBottom:'14px'});
    const open=document.createElement('button'),blank=document.createElement('button');
    open.type=blank.type='button';
    open.textContent='Open table…';
    blank.textContent='New blank table';
    open.style.marginRight='10px';
    const stock=document.createElement('button');
    stock.type='button';
    stock.textContent='Stock.tsv';
    stock.style.marginLeft='10px';
    const error=document.createElement('div');
    error.setAttribute('role','alert');
    function finish(data) {
      menu.close();
      menu.remove();
      resolve(data);
    }
    blank.onclick=()=>finish({text:'\t\t\t\t\t\n'.repeat(20),csv:false});
    open.onclick=async()=>{
      try {
        const file=await selectFile();
        if (!/\.(csv|tsv)$/i.test(file.name)) { error.textContent='Choose a .tsv or .csv file.'; return; }
        if (file.size>65536) { error.textContent='Open a table of at most 64 KiB.'; return; }
        const text=new TextDecoder('utf-8',{fatal:true,ignoreBOM:true}).decode(await file.arrayBuffer());
        finish({text,csv:/\.csv$/i.test(file.name)});
      } catch (err) {
        if (err.name!=='AbortError') error.textContent='Save the table as UTF-8.';
      }
    };
    stock.onclick=()=>finish({text:SHEET_STOCK,csv:false});
    menu.oncancel=stock.onclick;
    menu.append(title,open,blank,stock,error);
    document.body.append(menu);
    menu.showModal();
  });
}

export function sheet(ex,read,write,refresh,items) {
  const encoder=new TextEncoder(), pending=[];
  let source, closing=false;
  async function request(slot,token) {
    // Keep each provider call outside the DOM update that issued it. Only
    // the latest token may publish the result of an asynchronous file pick.
    await Promise.resolve();
    if (token!==ex.ex_sheet_token(slot)) return;
    let data;
    try {
      const args=JSON.parse(read(ex.ex_sheet_args(slot)));
      if (slot===0) source??=await chooseTable();
      const result=slot===0 ? source : slot===1 ? calculate(...args) : sortRows(...args);
      if (result) data=encoder.encode(JSON.stringify(result));
    } catch {} // The contract shows failure and offers a retry.
    if (token!==ex.ex_sheet_token(slot)) return;
    let ptr=0,len=0;
    if (data && data.length<=4194304) {
      ptr=ex.ex_response_buffer();
      len=data.length;
      const memory=new Uint8Array(ex.memory.buffer,ptr,len+1);
      memory.set(data);
      memory[len]=0;
    }
    if (ex.ex_sheet_reply(slot,token,ptr,len)) refresh();
  }
  function update() {
    for (let slot=0;slot<3;slot++) {
      const token=ex.ex_sheet_token(slot);
      if (token===pending[slot]) continue;
      pending[slot]=token;
      if (token>0) request(slot,token);
    }
  }
  function effect(kind,args) {
    if (kind==='saveFile' && args.suggestedName==='Table.tsv') save(args);
    if (kind==='close') {
      closing=true;
      window.close();
      queueMicrotask(()=>{ closing=false; });
    }
    if (kind==='setRangeText' && args.id==='draft') {
      const field=document.getElementById('draft');
      field.focus();
      field.setRangeText(args.text,args.start,args.end,args.selectionMode);
      queueMicrotask(()=>field.dispatchEvent(new Event('input')));
    }
  }
  function shortcut(event) {
    if (event.target.id!=='draft' || event.key!=='Enter' || !event.ctrlKey ||
        event.shiftKey || event.metaKey || event.altKey) return false;
    const commit=document.getElementById('commit');
    if (!commit || commit.disabled || !commit.getClientRects().length) return false;
    event.preventDefault();
    if (!event.repeat) commit.click();
    return true;
  }
  addEventListener('beforeunload',event=>{
    if (closing) return;
    const changed=ex.ex_event(0,131072,write(''));
    if (ex.ex_prevented()) {
      event.preventDefault();
      event.returnValue=true;
    }
    if (changed) refresh();
  });
  return desktop(ex,read,write,refresh,items,{update,effect,shortcut});
}
