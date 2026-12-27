// Same 900 × 1200 sample scene, crop, and marker as the Linux camera module.
function sampleScene() {
  const canvas=document.createElement('canvas');
  canvas.width=900;
  canvas.height=1200;
  const ctx=canvas.getContext('2d');
  function gradient(top,bottom,y,h) {
    const paint=ctx.createLinearGradient(0,y,0,y+h);
    paint.addColorStop(0,top);
    paint.addColorStop(1,bottom);
    ctx.fillStyle=paint;
    ctx.fillRect(0,y,900,h);
  }
  function shape(color,...points) {
    ctx.fillStyle=color;
    ctx.beginPath();
    for (let i=0;i<points.length;i+=2) ctx.lineTo(points[i],points[i+1]);
    ctx.fill();
  }
  gradient('#F89578','#FFE7A4',0,662);
  ctx.beginPath();
  ctx.arc(568,324,150,0,Math.PI*2);
  ctx.fillStyle='#FF4F27';
  ctx.fill();
  for (const [x,y] of [[211,310],[268,256],[322,292]])
    shape('#382D44',x-25,y-10,x-5,y-5,x,y,x+6,y-9,x+25,y-16,x+9,y-5,x,y+7);
  shape('#28375A',0,490,105,522,169,585,268,605,431,668,0,668);
  shape('#29394F',900,485,834,537,792,584,692,612,628,668,900,668);
  gradient('#5BC1B6','#056577',662,538);
  for (let i=0;i<24;i++) {
    const y=665+i*9+Math.floor(i*i/2), x=529+(i*53)%89, half=55+(i*11)%90;
    shape(i<12?'#FFE69D':'#FBA26A',x-half,y,x+half,y-2,x+Math.floor(half/2),y+6,x-Math.floor(half*3/5),y+8);
  }
  shape('#144059',0,670,398,670,220,689,306,698,155,706,211,726,0,777);
  shape('#22506B',900,670,671,670,783,687,729,697,900,732);
  shape('#FEF3CC',325,638,325,812,207,812);
  shape('#FF6336',337,676,408,810,337,810);
  shape('#172F41',189,824,430,824,384,851,225,851);
  shape('#96D8C5',190,859,438,856,231,869);
  shape('#FCDE9E',262,884,350,879,313,890,357,905,257,901);
  shape('#0A4957',0,911,85,939,181,1029,320,1084,425,1200,0,1200);
  shape('#152E3E',900,803,814,882,791,975,658,1028,592,1097,423,1158,402,1200,900,1200);
  shape('#10293B',0,948,83,980,156,1090,342,1155,408,1200,0,1200);
  return canvas;
}

function crop(image,area) {
  const w=image.videoWidth||image.width, h=image.videoHeight||image.height;
  const scale=Math.max(area.clientWidth/w,area.clientHeight/h);
  const width=Math.max(1,Math.round(area.clientWidth/scale)), height=Math.max(1,Math.round(area.clientHeight/scale));
  return [Math.floor((w-width)/2),Math.floor((h-height)/2),width,height];
}
function overlay(canvas,blank,grid,remaining,marker) {
  const w=canvas.clientWidth,h=canvas.clientHeight;
  if (!w||!h) return;
  canvas.width=Math.round(w*devicePixelRatio);
  canvas.height=Math.round(h*devicePixelRatio);
  const ctx=canvas.getContext('2d');
  ctx.scale(canvas.width/w,canvas.height/h);
  const circle=(x,y,r)=>{ctx.beginPath();ctx.arc(x,y,r,0,Math.PI*2);};
  if (blank) {
    ctx.fillStyle='#1b1f24';
    ctx.fillRect(0,0,w,h);
    ctx.strokeStyle='rgba(255,255,255,.46)';
    ctx.lineWidth=2;
    ctx.beginPath();
    for (const dx of [-1,1]) for (const dy of [-1,1]) {
      const x=w/2+dx*40, y=h/2+dy*35;
      ctx.moveTo(x-dx*17,y);
      ctx.lineTo(x,y);
      ctx.lineTo(x,y-dy*17);
    }
    ctx.stroke();
    circle(w/2,h/2,15);
    ctx.stroke();
    return;
  }
  if (grid) {
    ctx.strokeStyle='rgba(255,255,255,.7)';
    ctx.beginPath();
    for (const t of [1/3,2/3]) {
      ctx.moveTo(t*w,0); ctx.lineTo(t*w,h);
      ctx.moveTo(0,t*h); ctx.lineTo(w,t*h);
    }
    ctx.stroke();
  }
  if (remaining) {
    circle(w/2,h/2,66);
    ctx.fillStyle='rgba(0,0,0,.48)';
    ctx.fill();
    ctx.fillStyle='white';
    ctx.font='bold 82px sans-serif';
    ctx.textBaseline='middle';
    ctx.textAlign='center';
    ctx.fillText(String(remaining),w/2,h/2);
  }
  if (marker) {
    circle(w*marker.x,h*marker.y,16);
    ctx.globalAlpha=.95;
    for (const [size,color] of [[5,'black'],[3,'white']]) {
      ctx.lineWidth=size; ctx.strokeStyle=color; ctx.stroke();
    }
  }
}

export function frame(ex,read,write,refresh) {
  let view, pending;
  function attach(el,i) {
    const marks=document.createElement('canvas');
    const style='position:absolute;inset:0;width:100%;height:100%;display:block;object-fit:cover';
    el.style.position='relative';
    el.style.overflow='hidden';
    el.setAttribute('role','img');
    marks.style.cssText=style;
    el.append(marks);
    let feed, grid, image, shot, marker, timer, remaining=0, phase='ask', stream;
    const paint=()=>overlay(marks,!image,grid && !shot,remaining,marker);
    const event=(kind,value)=>{
      if (ex.ex_event(i,kind,write(value))) queueMicrotask(refresh);
    };
    function show(next) {
      el.setAttribute('aria-label',next==='review'?'Photo. Tap to pick a color':
        next==='sample'?'Sample landscape':'Camera preview');
      paint();
      if (phase===next) return;
      phase=next;
      event(65536,phase);
    }
    function mount(next) {
      image?.remove();
      image=next;
      if (image) {
        image.style.cssText=style;
        el.prepend(image);
      }
    }
    function stop() {
      clearTimeout(timer);
      remaining=0;
      stream?.getTracks().forEach(track=>track.stop());
      stream=null;
      marker=null;
      mount(null);
    }
    function resume() {
      stop();
      shot=null;
      if (feed==='sample') {
        mount(sampleScene());
        show('sample');
      } else show(feed?.startsWith('denied')?'denied':feed?.startsWith('error')?'error':'ask');
    }
    function pick(x,y) {
      if (!shot) return;
      const [left,top,w,h]=crop(shot,marks);
      const col=Math.min(shot.width-1,left+Math.floor(x*w));
      const row=Math.min(shot.height-1,top+Math.floor(y*h));
      const rgb=shot.getContext('2d').getImageData(col,row,1,1).data;
      const hex=Array.from(rgb.slice(0,3),v=>v.toString(16).padStart(2,'0')).join('');
      marker={x,y};
      paint();
      event(131072,'#'+hex.toUpperCase());
    }
    function freeze() {
      if (!image || !marks.clientWidth || !marks.clientHeight) return;
      const [x,y,w,h]=crop(image,marks);
      const next=document.createElement('canvas');
      next.width=w; next.height=h;
      next.getContext('2d').drawImage(image,x,y,w,h,0,0,w,h);
      stop();
      shot=next;
      mount(shot);
      show('review');
      pick(.5,.5);
    }
    function shutter(delay) {
      const end=performance.now()+(delay?3000:0);
      show('busy');
      function tick() {
        const left=end-performance.now();
        if (left<=0) return freeze();
        remaining=Math.ceil(left/1000);
        paint();
        timer=setTimeout(tick,Math.min(left,1000));
      }
      tick();
    }
    // Only a tap on Enable camera can trigger getUserMedia. Each response
    // belongs to its original request and each capture releases every track.
    async function enable(slot,token) {
      let granted, result;
      try {
        granted=await navigator.mediaDevices.getUserMedia({audio:false,video:{facingMode:{ideal:'environment'}}});
        result='approved-';
      } catch(e) {
        result=e.name==='NotAllowedError'?'denied-':'error-';
      }
      const stale=token!==ex.ex_service_token(slot) || document.hidden || feed==='sample';
      if (stale) granted?.getTracks().forEach(track=>track.stop());
      if (token!==ex.ex_service_token(slot)) return;
      const response=JSON.stringify(stale?feed:result+token);
      if (!ex.ex_service_reply(slot,token,write(response),response.length)) {
        granted?.getTracks().forEach(track=>track.stop());
        return;
      }
      refresh();
      if (!granted || stale) return;
      stream=granted;
      const video=document.createElement('video');
      video.muted=true;
      video.playsInline=true;
      video.srcObject=stream;
      mount(video);
      show('busy');
      const disconnected=()=>{
        if (stream!==granted) return;
        stop();
        show('error');
      };
      for (const track of stream.getTracks()) track.addEventListener('ended',disconnected,{once:true});
      try {
        await video.play();
        if (stream===granted) show('preview');
      } catch { disconnected(); }
    }
    new ResizeObserver(paint).observe(el);
    marks.addEventListener('click',e=>{
      const rect=marks.getBoundingClientRect();
      pick((e.clientX-rect.left)/rect.width,(e.clientY-rect.top)/rect.height);
    });
    const suspend=()=>{
      if (stream) { stop(); show('ask'); }
    };
    window.addEventListener('pagehide',suspend);
    document.addEventListener('visibilitychange',()=>{ if (document.hidden) suspend(); });
    view={enable,command(kind,args) {
      if (args.target!==el.id) return;
      if (kind==='shutter' && (phase==='sample' || phase==='preview')) shutter(args.delay);
      if (kind==='retake' && (phase==='review' || phase==='error')) {
        if (feed==='sample') resume();
        else { stop(); shot=null; show('ask'); }
      }
      // Browsers have no portable command for opening site permissions.
      if (kind==='settings' && phase==='denied') show('error');
    }};
    return props=>{
      const changed=feed!==props.feed;
      feed=props.feed;
      grid=props.grid==='true';
      if (changed) resume();
      else paint();
    };
  }
  function services() {
    for (let i=0;i<ex.ex_service_count();++i) {
      const token=ex.ex_service_token(i);
      if (token>0 && token!==pending && read(ex.ex_service_name(i))==='enable') {
        pending=token;
        view.enable(i,token);
      }
    }
    for (;;) {
      const kind=read(ex.ex_effect_kind());
      if (!kind) break;
      const args=JSON.parse(read(ex.ex_effect_args()));
      ex.ex_effect_pop();
      if (kind==='copyText') navigator.clipboard?.writeText(args.text).catch(()=>{});
      else view.command(kind,args);
    }
  }
  return {attach,services};
}
