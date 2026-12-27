import { describe } from './props.js';
import { save } from './documents.js';

const formats={WAV:'audio/wav',MP3:'audio/mpeg',MP4:'video/mp4'};
const accept=Object.fromEntries(Object.entries(formats).map(([ext,type])=>[type,['.'+ext.toLowerCase()]]));
async function chooseFiles() {
  if (window.showOpenFilePicker) {
    const handles=await window.showOpenFilePicker({multiple:true,types:[{description:'Tracks',accept}]});
    if (handles.length>32) throw Error('Too many tracks');
    return Promise.all(handles.map(handle=>handle.getFile()));
  }
  if (!navigator.userActivation?.isActive) return [];
  return new Promise(resolve=>{
    const field=document.createElement('input');
    field.type='file';
    field.multiple=true;
    field.accept='.wav,.mp3,.mp4';
    field.onchange=()=>resolve([...field.files]);
    field.oncancel=()=>resolve([]);
    if (field.showPicker) field.showPicker();
    else field.click();
  });
}

// Mirror the plain, unique names accepted by host/windows/src/playlist.rs.
// Never open paths in a playlist or use a supplied filename as a media URL.
function canExport(names) {
  return names.length>0 && new Set(names.map(n=>n.toUpperCase())).size===names.length &&
    names.every(n=>new TextEncoder().encode(n).length<=255) &&
    names.every(n=>n.trim()===n && n.length<=255 && !/[\u0000-\u001f\u007f-\u009f<>:"/\\|?*#%\uFEFF]/.test(n));
}

export function player(ex,read,write,refresh,items) {
  const files=new Map(), buttons=new WeakMap();
  let allowed=[],opening=false,queue;
  const choose=document.createElement('button');
  choose.type='button';
  choose.textContent='Choose tracks…';
  choose.setAttribute('aria-keyshortcuts','Control+O');
  Object.assign(choose.style,{position:'fixed',top:'50%',left:'50%',transform:'translate(-50%,-50%)',
    padding:'9px 19px',font:'600 16px system-ui',borderRadius:'6px',color:'white',border:'0',
    backgroundColor:'#14715e',cursor:'pointer'});
  choose.onclick=open;
  async function open() {
    if (opening) return;
    opening=true;
    choose.disabled=true;
    let ok=false;
    try {
      const selection=await chooseFiles();
      if (!selection.length || selection.length>32) throw Error('Select 1–32 tracks');
      const names=selection.map(file=>file.name);
      const eligible=canExport(names);
      const [prefix,random]=crypto.getRandomValues(new Uint32Array(2));
      const tracks=selection.map((file,i)=>{
        const split=file.name.lastIndexOf('.');
        const format=file.name.slice(split+1).toUpperCase();
        if (split<=0 || !(format in formats) || file.size>64*1024*1024 || /[/\\\0]/.test(file.name))
          throw Error('Invalid track');
        const id=prefix.toString(16)+'-'+i;
        files.set(id,file.slice(0,file.size,formats[format]));
        return {id,title:file.name.slice(0,split),format,name:eligible?file.name:''};
      });
      const seed=random%2147483646+1;
      const data=new TextEncoder().encode(JSON.stringify({tracks,seed}));
      if (data.length>65535) throw Error('Playlist too large');
      const ptr=ex.ex_response_buffer();
      const buf=new Uint8Array(ex.memory.buffer,ptr,data.length+1);
      buf.set(data);
      buf[data.length]=0;
      ok=!!ex.ex_open_document(ptr,data.length) && ex.ex_list_count(queue.index)>0;
      allowed=eligible?names:[];
    } catch {
      // Most browsers require a fresh user gesture to show a file chooser.
    }
    opening=false;
    if (ok) choose.remove();
    else {
      files.clear();
      ex.ex_open_document(0,0);
      choose.disabled=false;
      document.body.append(choose);
    }
    refresh();
  }
  function exportList(args) {
    const names=args.text.split('\n');
    if (names.pop()!=='' || names.length!==allowed.length || !canExport(names) ||
        !names.every(name=>allowed.includes(name))) return;
    if (confirm('Save the selected filenames in this order?\n\n'+names.join('\n')))
      save({text:args.text,suggestedName:'Playlist.m3u8'});
  }

  // The blob URL lives only for the current track. A fresh media element
  // prevents a delayed event for the previous source affecting this one.
  function media(i,item) {
    const attrs=item.old.attrs;
    const id=ex.ex_visible(i) && read(ex.ex_text(i));
    const source=id && files.get(id);
    const revision=source && id+':'+attrs['data-playback'];
    if (revision!==item.revision) {
      if (item.url) {
        item.el.pause();
        URL.revokeObjectURL(item.url);
        item.url=null;
        const node=item.el.cloneNode(false);
        node.removeAttribute('src');
        item.el.replaceWith(node);
        item.el=node;
      }
      item.revision=revision;
      item.wantPlay=false;
      if (!source) return;
      const el=item.el;
      const send=(kind,value=0,reason='')=>{
        if (el!==item.el || !item.url || !Number.isFinite(value) || value<0) return;
        if (ex.ex_video_event(i,kind,value,write(reason))) refresh();
      };
      el.preload='metadata';
      el.playsInline=true;
      el.ontimeupdate=()=>send(4,el.currentTime);
      el.ondurationchange=()=>send(5,el.duration);
      el.onended=()=>send(8);
      el.onratechange=()=>send(9,el.playbackRate);
      el.onerror=()=>send(3,0,'media');
      item.reject=reason=>queueMicrotask(()=>send(3,0,reason));
      item.url=URL.createObjectURL(source);
      el.src=item.url;
    }
    if (!source) return;
    const el=item.el;
    el.muted=attrs['data-muted']==='true';
    const volume=Number(attrs['data-volume']);
    if (volume>=0 && volume<=1 && el.volume!==volume) el.volume=volume;
    const rate=Number(attrs['data-playbackrate']);
    if (rate>0 && rate!==el.playbackRate) {
      try { el.playbackRate=rate; }
      catch { item.reject('playbackRate'); }
    }
    const want=attrs['data-paused']==='false';
    if (item.wantPlay===want) return;
    item.wantPlay=want;
    if (want) {
      const reject=item.reject;
      el.play().catch(()=>{ if (item.wantPlay && item.el===el) reject('media'); });
    } else el.pause();
  }
  function run(i,row,fn) {
    if (!ex.ex_list_bind(i,row)) return;
    const change=fn();
    ex.ex_list_bind(i,-1);
    if (change) refresh();
  }

  // Keep the visible rows and grip nodes stable across timeupdate events.
  function attach(i,el) {
    const spacer=document.createElement('div');
    spacer.setAttribute('aria-hidden','true');
    el.style.position='relative';
    el.setAttribute('role','list');
    el.append(spacer);
    const mounted=new Map();
    let queued;
    function redraw() {
      queued=0;
      const count=ex.ex_list_count(i);
      const offset=row=>ex.ex_list_offset(i,row);
      spacer.style.height=offset(count)+'px';
      const top=el.scrollTop,bottom=top+el.clientHeight;
      for (let row=0;row<32;row++) {
        let entry=mounted.get(row);
        if (row>=count || !el.clientHeight || offset(row+1)<top-48 || offset(row)>bottom+48) {
          if (entry && !entry.root.contains(document.activeElement)) {
            entry.root.remove();
            mounted.delete(row);
          }
          continue;
        }
        if (!ex.ex_list_bind(i,row)) continue;
        if (!entry) {
          const root=document.createElement('div');
          root.setAttribute('role','listitem');
          Object.assign(root.style,{position:'absolute',left:'0',right:'0'});
          el.insertBefore(root,[...el.children].find(node=>Number(node.dataset.index)>row)||null);
          root.dataset.index=String(row);
          entry={root,nodes:new Map([[i,root]])};
          mounted.set(row,entry);
        }
        const {root,nodes}=entry;
        root.style.top=offset(row)+'px';
        root.dataset.rowKey=read(ex.ex_list_key(i,row));
        root.setAttribute('aria-posinset',String(row+1));
        root.setAttribute('aria-setsize',String(count));
        for (let n=i+1;n<ex.ex_list_end(i);n++) {
          let node=nodes.get(n);
          const {name,attrs,style,text}=describe(ex,read,n);
          if (!node) {
            node=document.createElement(name);
            nodes.get(ex.ex_parent(n)).append(node);
            nodes.set(n,node);
            if (name==='button') {
              buttons.set(node,{i,row,n});
              node.onclick=()=>run(i,row,()=>ex.ex_press(n));
            }
          }
          if (!ex.ex_visible(n)) {
            style.display='none';
            delete attrs['data-testid'];
            delete attrs.id;
          }
          for (const key in node.previousAttrs) if (!(key in attrs)) node.removeAttribute(key);
          for (const key in attrs) if (node.previousAttrs?.[key]!==attrs[key]) node.setAttribute(key,attrs[key]);
          node.previousAttrs=attrs;
          for (const key in node.previousStyle) if (!(key in style)) node.style.removeProperty(key);
          for (const key in style) if (style[key]!==node.previousStyle?.[key]) node.style.setProperty(key,style[key]);
          node.previousStyle=style;
          if (attrs['data-reorderfor']) node.style.touchAction='none';
          if (text || node.hadText) node.textContent=text;
          node.hadText=!!text;
        }
      }
      ex.ex_list_bind(i,-1);
    }
    function schedule() {
      if (!queued) queued=requestAnimationFrame(redraw);
    }
    el.addEventListener('scroll',schedule,{passive:true});
    new ResizeObserver(schedule).observe(el);
    queue={
      index:i,redraw,
      reveal(key) {
        for (let row=0;row<ex.ex_list_count(i);row++) {
          if (read(ex.ex_list_key(i,row))!==String(key)) continue;
          const top=ex.ex_list_offset(i,row),end=ex.ex_list_offset(i,row+1);
          if (top<el.scrollTop) el.scrollTop=top;
          else if (end>el.scrollTop+el.clientHeight) el.scrollTop=end-el.clientHeight;
          redraw();
          break;
        }
      }
    };
    return schedule;
  }

  addEventListener('keydown',event=>{
    if (event.isComposing || event.defaultPrevented) return;
    const key=event.key;
    if (choose.isConnected && event.ctrlKey && key.toLowerCase()==='o') {
      event.preventDefault(); choose.click(); return;
    }
    const mods=+event.shiftKey + 2*event.ctrlKey + 4*event.altKey + 8*event.metaKey + 16*event.repeat;
    const ptr=write(key.length===1?key.toLowerCase():key);
    if (!ptr) return;
    function handle(i) {
      const changed=ex.ex_shortcut(i,ptr,mods);
      if (ex.ex_prevented()) event.preventDefault();
      return changed;
    }
    const slot=buttons.get(event.target);
    if (slot && event.target.dataset.reorderfor && mods===2 && ['ArrowUp','ArrowDown'].includes(key)) {
      const { i,row }=slot, count=ex.ex_list_count(i);
      const next=row+(key==='ArrowUp'?-1:1);
      event.preventDefault();
      if (next<0 || next>=count) return;
      const id=read(ex.ex_list_key(i,row));
      const before=read(ex.ex_list_key(i,next<row?next:next+1));
      const grip=event.target.id;
      const a=write(id,0,340), b=write(before,340,680), c=write(event.target.dataset.reorderfor,680);
      if (a && b && c && ex.ex_reorder(i,a,b,c)) {
        refresh();
        queue.reveal(id);
        document.getElementById(grip)?.focus();
      }
      return;
    }
    if (slot && (ex.ex_event_mask(slot.n)&65536)) run(slot.i,slot.row,()=>handle(slot.n));
    else if (handle(0)) refresh();
    if (event.defaultPrevented || event.repeat) return;
    const keyName=key===' '?'Space':key.length===1?key.toUpperCase():key;
    const shortcut=[event.ctrlKey && 'Control',event.altKey && 'Alt',event.shiftKey && 'Shift',
      event.metaKey && 'Meta',keyName].filter(Boolean).join('+');
    for (const button of document.querySelectorAll('button[aria-keyshortcuts]')) {
      if (!button.disabled && button.getClientRects().length && button.getAttribute('aria-keyshortcuts').split(/\s+/).includes(shortcut)) {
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
      if (kind==='openPlaylist') open();
      if (kind==='saveFile') exportList(args);
      if (kind==='scrollIntoView') queue?.reveal(args.key);
      if (kind==='fastSeek') {
        const media=document.getElementById(args.id);
        if (media instanceof HTMLMediaElement) {
          if (media.fastSeek) media.fastSeek(args.seconds);
          else media.currentTime=args.seconds;
        }
      }
    }
    const target=read(ex.ex_take_focus_id());
    if (target) {
      queue?.redraw();
      document.getElementById(target)?.focus();
    }
  }
  return {attach,media,update};
}
