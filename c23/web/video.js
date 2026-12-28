// Keep the same video across file changes. The browser controller from
// web/src/media.js tracks the last displayed frame and pending part.
export function updateVideo(ex,read,write,refresh,i,item) {
  const {el,old:{attrs}}=item;
  el.hidden=!ex.ex_visible(i);
  if (el.hidden) return;
  const src=read(ex.ex_text(i));
  if (!item.videoBound) {
    item.videoBound=true;
    const send=(kind,value=0,code='')=>{
      if (el.isConnected && ex.ex_video_event(i,kind,value,write(code))) refresh();
    };
    el.onplay=()=>send(1);
    el.onpause=()=>send(2);
    el._mediaError=e=>send(3,0,e.mediaError || mediaErrorCode(el));
    el.onerror=el._mediaError;
    el.ontimeupdate=()=>send(4,el.currentTime);
    el.ondurationchange=()=>send(5,el.duration);
    el.onloadedmetadata=()=>send(7);
    el.onended=()=>send(8);
    el.onratechange=()=>send(9);
    if (el.hasAttribute('data-exact-video')) item.source=src;
  }
  if (src!==item.source) {
    item.source=src;
    if (item.url) URL.revokeObjectURL(item.url);
    const size=ex.ex_asset_size(i);
    if (size) {
      const bytes=new Uint8Array(ex.memory.buffer,ex.ex_asset_data(i),size);
      el.src=item.url=URL.createObjectURL(new Blob([bytes],{type:'video/mp4'}));
    } else {
      item.url=null;
      el.removeAttribute('src');
      el.load();
      // A dynamic source can refer only to a file packed by the compiler.
      if (src) queueMicrotask(()=>{
        if (item.source===src) el._mediaError({mediaError:'src-not-supported'});
      });
    }
  }
  el.autoplay=attrs['data-autoplay']==='true';
  const props={src};
  for (const key of ['muted','paused','volume','playbackRate','startTime','endTime','currentTime','playbackVisibilityThreshold']) {
    const value=attrs['data-'+key.toLowerCase()];
    if (value!==undefined) props[key]=key==='paused'||key==='muted' ? value==='true' : Number(value);
  }
  mediaSync(el,props);
}
