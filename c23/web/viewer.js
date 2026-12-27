const endpoint='http://127.0.0.1:8090/frames';
const limit=8<<20;

// Mirror Frames.swift. A JPEG may straddle packets; metadata preceding the
// first scan may itself contain a complete thumbnail (including ff d9).
async function* images(reader) {
  const data=new Uint8Array(limit);
  let used=0, cursor=0, scan=false, inFrame=false;
  for (;;) {
    const {value,done}=await reader.read();
    if (done) return;
    let offset=0;
    while (offset<value.length) {
      const size=Math.min(value.length-offset,data.length-used);
      if (!size) throw Error('Image too large');
      data.set(value.subarray(offset,offset+size),used);
      used+=size;
      offset+=size;
      let start=0;
      while (cursor+1<used) {
        const marker=data.indexOf(255,cursor);
        if (marker<0 || marker>=used-1) {
          cursor=marker===used-1?marker:used;
          break;
        }
        cursor=marker;
        const code=data[cursor+1];
        if (!inFrame) {
          if (code===216) { start=cursor; inFrame=true; scan=false; cursor+=2; }
          else cursor++;
          continue;
        }
        if (code===216) throw Error('Malformed JPEG');
        if (code===217) {
          cursor+=2;
          yield new Blob([data.subarray(start,cursor)],{type:'image/jpeg'});
          start=cursor;
          inFrame=false;
          continue;
        }
        if (code===255) { cursor++; continue; }
        if (!code || code===1 || code>=208 && code<=215) { cursor+=2; continue; }
        if (cursor+4>used) break;
        const count=data[cursor+2]*256+data[cursor+3];
        if (count<2 || scan && ![196,218,219,220,221].includes(code)) throw Error('Malformed segment');
        if (code===218) scan=true;
        cursor+=count+2;
      }
      if (!inFrame) start=Math.min(cursor,used);
      if (start) {
        data.copyWithin(0,start,used);
        used-=start;
        cursor-=start;
      }
    }
  }
}
export function attachVideo(ex,el,i,write,refresh) {
  const canvas=document.createElement('canvas');
  const ctx=canvas.getContext('2d');
  canvas.style.cssText='width:100%;height:100%;display:block;object-fit:contain;background:black';
  canvas.setAttribute('role','img');
  el.append(canvas);
  let current, timer, retry, stalled=false, active, angle=0, relay=false, interactive=false;
  function emit(kind,value) {
    if (ex.ex_event(i,kind,write(value))) queueMicrotask(refresh);
  }
  function stop() {
    clearTimeout(retry); retry=null;
    clearTimeout(timer);
    current?.abort();
    current=null;
  }
  function lost(message) {
    stop();
    retry=setTimeout(()=>{retry=null;sync();},500);
    if (!stalled) emit(262144,message);
    stalled=true;
  }
  function deadline() {
    clearTimeout(timer);
    timer=setTimeout(()=>lost('No video for three seconds'),3000);
  }
  async function start() {
    const session=current=new AbortController();
    deadline();
    let reported='';
    try {
      const response=await fetch(endpoint,{method:'GET',cache:'no-store',signal:session.signal,
        redirect:'error',credentials:'omit',referrerPolicy:'no-referrer'});
      if (response.status!==200 || !response.body) throw Error('No video');
      for await (const data of images(response.body.getReader())) {
        if (session!==current) return;
        const picture=await createImageBitmap(data);
        try {
          if (session!==current) return;
          const {width,height}=picture;
          if (width>16384 || height>16384) throw Error('Unsupported video size');
          const [w,h]=angle%180?[height,width]:[width,height];
          if (canvas.width!==w) canvas.width=w;
          if (canvas.height!==h) canvas.height=h;
          ctx.setTransform(1,0,0,1,w/2,h/2);
          ctx.rotate(angle*Math.PI/180);
          ctx.drawImage(picture,-width/2,-height/2);
          deadline();
          stalled=false;
          const size=JSON.stringify({width,height});
          if (size!==reported) emit(65536,reported=size);
        } finally { picture.close(); }
      }
    } catch {
      // An interrupted or malformed stream gets the same bounded retry.
    }
    if (current===session) lost('Stream interrupted');
  }
  function sync() {
    if (!active || document.hidden) stop();
    else if (!current && !retry) start();
  }
  document.addEventListener('visibilitychange',sync);
  window.addEventListener('pagehide',stop);
  window.addEventListener('pageshow',sync);
  // Only the kind reaches the local UI. No keyboard data, token lookup, or
  // unauthenticated input relay ever runs in a Web document.
  for (const kind of ['focus','blur','pointerdown','pointerup','pointermove','pointercancel','wheel']) {
    canvas.addEventListener(kind,e=>{
      if (!interactive || kind==='pointermove' && !e.buttons) return;
      if (kind==='pointerdown' && e.isTrusted) canvas.setPointerCapture(e.pointerId);
      emit(131072,JSON.stringify({kind:kind==='wheel'?'scroll':kind}));
      if (relay) setTimeout(()=>emit(32768,'Check the loopback receiver and VIEWER_INPUT_TOKEN.'),0);
    });
  }
  return ()=>{
    const props=el.dataset;
    angle=Number(props.rotation);
    interactive=props.interactive==='true';
    relay=interactive && props.relay==='true';
    canvas.tabIndex=interactive?0:-1;
    canvas.setAttribute('aria-label',props.description);
    active=props.paused!=='true' && props.source===endpoint && props.format==='mjpeg' && [0,90,180,270].includes(angle);
    sync();
  };
}
