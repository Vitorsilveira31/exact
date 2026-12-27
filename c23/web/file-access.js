// Adapt only the handles returned by an explicit, read-only directory picker.
// Logical names and user text are never interpreted as URLs or absolute paths.
const photoPattern=/\.(png|jpe?g|webp|heic|avif)$/i;
const textPattern=/\.(txt|md)$/i;
const encoder=new TextEncoder();
function validName(name) {
  return !!name && name!=='.' && name!=='..' && !/[\\/\x00-\x1F\x7F-\x9F]/.test(name);
}
async function choose() {
  if (window.showDirectoryPicker) return window.showDirectoryPicker({mode:'read'});
  const input=document.createElement('input');
  if (!('webkitdirectory' in input)) throw Error('No directory picker');
  input.type='file';
  input.webkitdirectory=true;
  input.multiple=true;
  const selected=await new Promise((resolve,reject)=>{
    input.onchange=()=>resolve(input.files);
    input.oncancel=()=>reject(Error('Cancelled'));
    if (input.showPicker) input.showPicker(); else input.click();
  });
  // The input fallback contains the selected files, but no empty directories.
  function directory(name) {
    const children=new Map();
    return {kind:'directory',name,children,values:()=>children.values()};
  }
  let root;
  for (const file of selected) {
    const parts=file.webkitRelativePath.split('/');
    if (parts.length<2 || parts.some(name=>!validName(name)) || parts.pop()!==file.name) continue;
    const first=parts.shift();
    root??=directory(first);
    if (root.name!==first) throw Error('More than one folder');
    let node=root;
    for (const name of parts) {
      if (!node.children.has(name)) node.children.set(name,directory(name));
      node=node.children.get(name);
    }
    node.children.set(file.name,{kind:'file',name:file.name,getFile:async()=>file});
  }
  if (!root) throw Error('No files in the selected folder');
  return root;
}

async function text(file) {
  if (!textPattern.test(file.name) || file.size>12*1024) throw Error('Unsupported file');
  const value=new TextDecoder('utf-8',{fatal:true}).decode(await file.arrayBuffer());
  if (/[\x00-\x08\x0b\x0c\x0e-\x1f\x7f-\x9f]/.test(value)) throw Error('Not plain text');
  return value;
}

// Preserve spelling around the first matching line, even when lowercasing
// changes the number of characters. See host/windows/files/main.rs.
function firstHit(value,needle) {
  const lines=value.split(/\r\n?|\n/);
  for (let j=0;j<lines.length;j++) {
    const at=lines[j].toLowerCase().indexOf(needle);
    if (at===-1) continue;
    const letters=Array.from(lines[j]);
    let n=0;
    for (let pos=0;pos<at;pos+=letters[n++].toLowerCase().length) {}
    const start=letters.length>160 ? Math.max(0,n-16) : 0;
    return {line:j+1,excerpt:(start?'…':'')+letters.slice(start,start+160).join('')+(start+160<letters.length?'…':'')};
  }
}
async function photo(file) {
  if (!photoPattern.test(file.name) || !file.size || file.size>8*1024*1024)
    throw Error('Unsupported image');
  // Send only typed raster bytes to the decoder. Never embed an original
  // file as an HTML document, SVG or navigable link.
  const bytes=new Uint8Array(await file.slice(0,32).arrayBuffer());
  const head=String.fromCharCode(...bytes);
  const mime=head.startsWith('\x89PNG\r\n\x1a\n') ? 'image/png' :
    head.startsWith('\xff\xd8\xff') ? 'image/jpeg' :
    head.startsWith('RIFF') && head.slice(8,12)==='WEBP' ? 'image/webp' :
    head.slice(4,12)==='ftypavif' ? 'image/avif' :
    head.slice(4,12)==='ftypheic' ? 'image/heic' : '';
  if (!mime) throw Error('Not a raster image');
  const blob=file.slice(0,file.size,mime);
  const bitmap=await createImageBitmap(blob);
  const {width,height}=bitmap;
  bitmap.close();
  return {width,height,blob};
}

export function directoryAccess(ex,read,refresh) {
  const nodes=new Map(), images=new Map(), pending=[];
  let serial=0;
  function ask() {
    return new Promise((resolve,reject)=>{
      const button=document.createElement('button');
      button.type='button';
      button.textContent='Choose folder…';
      Object.assign(button.style,{position:'fixed',top:'50%',left:'50%',transform:'translate(-50%,-50%)',
        borderRadius:'6px',background:'#147563',font:'600 16px system-ui',padding:'10px 18px',
        border:'0',color:'white',cursor:'pointer'});
      button.onclick=async()=>{
        button.disabled=true;
        try { resolve(await choose()); }
        catch (err) { reject(err); }
        finally { button.remove(); }
      };
      document.body.append(button);
    });
  }

  async function directory({id,term,inText},token) {
    if (!nodes.has('') && id==='') {
      const handle=await ask();
      nodes.set('',{handle,location:handle.name,up:'',children:new Map()});
    }
    const node=nodes.get(id);
    const needle=(term||'').toLowerCase();
    if (node?.handle.kind!=='directory' || (inText && !needle.trim())) throw Error('Invalid folder query');
    const entries=[];
    let skipped=0,count=0;
    for await (const handle of node.handle.values()) {
      if (token!==ex.ex_files_token(0)) return;
      if (++count>1024) throw Error('Folder limit exceeded');
      const name=handle.name;
      if (!validName(name) || (inText && !textPattern.test(name))) continue;
      const folder=handle.kind==='directory';
      const type=(folder?'d':'f')+name;
      if (!node.children.has(type)) node.children.set(type,'e'+(++serial).toString(36));
      const key=node.children.get(type);
      const children=folder ? (nodes.get(key)?.children || new Map()) : undefined;
      nodes.set(key,{handle,location:node.location+'  /  '+name,up:id,children});
      let file;
      if (handle.kind==='file') {
        try { file=await handle.getFile(); }
        catch {} // The original lists unavailable entries with both flags false.
      }
      let match={line:0,excerpt:''};
      if (inText) {
        try { match=firstHit(await text(file),needle); }
        catch { skipped++; continue; }
        if (!match) continue;
      }
      entries.push({id:key,name,file:!!file,folder,size:file?.size||0,modified:file?.lastModified||0,...match});
    }
    images.clear();
    return {entries,location:node.location,up:node.up,skipped};
  }
  async function picture(id) {
    if (!images.has(id)) {
      if (images.size>=5) images.delete(images.keys().next().value);
      images.set(id,nodes.get(id).handle.getFile().then(photo));
    }
    return images.get(id);
  }
  async function request(slot,token) {
    let data;
    try {
      const args=JSON.parse(read(ex.ex_files_args(slot)));
      let result;
      if (slot===0) result=await directory(args,token);
      if (slot===1) result=await text(await nodes.get(args.id).handle.getFile());
      if (slot===2) {
        const {width,height}=await picture(args.id);
        result={source:args.id,width,height};
      }
      if (result!==undefined) data=encoder.encode(JSON.stringify(result));
    } catch {} // Report cancellation or refusal to the contract's failure branch.
    if (pending[slot]!==token || ex.ex_files_token(slot)!==token) return;
    let ptr=0,len=0;
    if (data && data.length<=1048576) {
      ptr=ex.ex_response_buffer();
      len=data.length;
      const memory=new Uint8Array(ex.memory.buffer,ptr,len+1);
      memory.set(data);
      memory[len]=0;
    }
    if (ex.ex_files_reply(slot,token,ptr,len)) refresh();
  }
  function update() {
    for (let slot=0;slot<3;slot++) {
      const token=ex.ex_files_token(slot);
      if (pending[slot]===token) continue;
      pending[slot]=token;
      if (token>0) request(slot,token);
    }
  }
  async function image(i,item) {
    const source=ex.ex_visible(i) && read(ex.ex_text(i));
    if (source===item.source) return;
    if (item.url) URL.revokeObjectURL(item.url);
    item.el.removeAttribute('src');
    item.source=source;
    item.url=null;
    const revision=item.revision=(item.revision||0)+1;
    if (!source) return;
    try {
      const {blob}=await picture(source);
      if (item.revision===revision) item.el.src=item.url=URL.createObjectURL(blob);
    } catch {} // Leave the contract's label visible on unsupported thumbnails.
  }
  return {update,image};
}
