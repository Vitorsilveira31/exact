// A browser offers a user-selected surface and a document shortcut. It
// cannot report the global pointer, other displays or physical DPI.
async function selectedFrame() {
  if (document.hidden || !navigator.userActivation?.isActive) throw Error('Needs a user gesture');
  const stream=await navigator.mediaDevices.getDisplayMedia({video:true,audio:false});
  let frame, video, timeout;
  try {
    const [track]=stream.getVideoTracks();
    if (!track) throw Error('No selected display');
    const limit=new Promise((_,reject)=>{ timeout=setTimeout(()=>reject(Error('No frame')),10000); });
    if (typeof ImageCapture==='function') {
      frame=await Promise.race([new ImageCapture(track).grabFrame(),limit]);
    } else {
      video=document.createElement('video');
      video.muted=true;
      video.playsInline=true;
      video.srcObject=stream;
      await Promise.race([video.play(),limit]);
      frame=await createImageBitmap(video);
    }
    return 'Captured one selected surface ('+frame.width+' × '+frame.height+' px).';
  } finally {
    clearTimeout(timeout);
    stream.getTracks().forEach(track=>track.stop());
    if (video) video.srcObject=null;
    frame?.close();
  }
}
export function koma(ex,read,write,refresh) {
  let requested=false;
  document.addEventListener('keydown',e=>{
    if (e.repeat || !e.isTrusted || e.altKey || e.metaKey || !e.ctrlKey || !e.shiftKey || e.key!=='PrintScreen') return;
    const button=document.querySelector('button[aria-keyshortcuts="Control+Shift+PrintScreen"]:enabled');
    if (button && !document.hidden) { e.preventDefault(); button.click(); }
  });
  async function capture(i,token) {
    let reply='';
    try { reply=JSON.stringify(await selectedFrame()); } catch {}
    if (ex.ex_service_reply(i,token,reply?write(reply):0,new TextEncoder().encode(reply).length)) refresh();
  }
  return ()=>{
    if (requested) return;
    for (let i=0;i<ex.ex_service_count();i++) {
      const token=ex.ex_service_token(i);
      if (token>0 && read(ex.ex_service_name(i))==='captureScreens') {
        requested=true;
        capture(i,token);
        return;
      }
    }
  };
}
