// Same 480-point illustration and 960px source as Midnight.swift and
// apps/badge/modules/cropper/linux/lib.rs. No image or file provider is needed.
const WIDTH = 960;
const full = {x:0,y:0,width:WIDTH,turns:0};
function midnight(ctx) {
  const fur='#212137', cream='#fff6c8', peach='#ffbba6', mint='#80e2c1';
  function polygon(color,...coords) {
    ctx.fillStyle=color;
    ctx.beginPath();
    for (let i=0;i<coords.length;i+=2) ctx.lineTo(coords[i],coords[i+1]);
    ctx.fill();
  }
  function oval(color,x,y,w,h) {
    ctx.fillStyle=color;
    ctx.beginPath();
    ctx.ellipse(x,y,w/2,h/2,0,0,Math.PI*2);
    ctx.fill();
  }
  ctx.fillStyle='#fcd55a';
  ctx.fillRect(0,0,480,480);
  for (const [x,y,r] of [[53,110,20],[235,58,14],[430,157,12],[52,349,11],[402,380,24],[95,434,9]]) {
    polygon(cream,x,y-r*1.4,x+r*.25,y-r*.3,x+r,y,x+r*.25,y+r*.3,
      x,y+r*1.4,x-r*.25,y+r*.3,x-r,y,x-r*.25,y-r*.3);
  }
  oval(fur,240,467,276,330);
  ctx.save();
  ctx.beginPath();
  ctx.rect(0,380,480,100);
  ctx.clip();
  oval('#f35d3f',240,467,276,330);
  ctx.clip();
  ctx.fillStyle=cream;
  for (const y of [399,435,471]) ctx.fillRect(0,y,480,12);
  ctx.restore();
  polygon(fur,95,213,117,66,224,147);
  polygon(fur,256,147,363,66,385,213);
  polygon(peach,122,172,133,106,188,148);
  polygon(peach,292,148,347,106,358,172);
  oval(fur,240,240,319,239);
  ctx.lineCap='round';
  ctx.lineWidth=4;
  ctx.strokeStyle=fur;
  for (const sign of [-1,1]) {
    for (const slope of [-1,0,1]) {
      ctx.beginPath();
      ctx.moveTo(240+sign*115,282+slope*11);
      ctx.lineTo(240+sign*200,284+slope*31);
      ctx.stroke();
    }
    const x=240+sign*70;
    oval(mint,x,232,122,122);
    oval(fur,x,232,105,105);
    oval(cream,x,232,87,87);
    oval(fur,x+7,226,38,72);
    oval('#fff',x+13,208,12,12);
  }
  ctx.fillStyle=mint;
  ctx.fillRect(228,226,24,9);
  polygon(peach,224,275,256,275,240,292);
  ctx.strokeStyle=cream;
  for (const x of [227,253]) {
    ctx.beginPath();
    ctx.arc(x,293,13,0,Math.PI);
    ctx.stroke();
  }
}

function draw(canvas,square,editor=false) {
  const {x,y,width,turns}=square || full;
  const w=canvas.clientWidth,h=canvas.clientHeight;
  if (!w || !h) return;
  const radius=Math.min(w,h)/2, scale=radius*2/width;
  canvas.width=Math.round(w*devicePixelRatio);
  canvas.height=Math.round(h*devicePixelRatio);
  const ctx=canvas.getContext('2d');
  ctx.scale(canvas.width/w,canvas.height/h);
  ctx.translate(w/2,h/2);
  ctx.save();
  if (!editor && square) {
    ctx.beginPath();
    ctx.arc(0,0,radius,0,2*Math.PI);
    ctx.clip();
  }
  ctx.translate(-radius,-radius);
  ctx.scale(scale,scale);
  ctx.translate(480-x,480-y);
  ctx.rotate(turns*Math.PI/2);
  ctx.scale(2,2);
  ctx.translate(-240,-240);
  ctx.beginPath();
  ctx.rect(0,0,480,480);
  ctx.clip();
  midnight(ctx);
  ctx.restore();
  if (!editor) return;
  ctx.beginPath();
  ctx.rect(-w,-h,2*w,2*h);
  ctx.moveTo(radius,0);
  ctx.arc(0,0,radius,0,Math.PI*2);
  ctx.fillStyle='rgba(8,5,26,.66)';
  ctx.fill('evenodd');
  ctx.strokeStyle='#fff';
  ctx.lineWidth=2;
  ctx.stroke();
}

function pan(square,dx,dy) {
  const move = n=>Math.max(0,Math.min(WIDTH-square.width,Math.round(n)));
  return {...square,x:move(square.x-dx),y:move(square.y-dy)};
}
function edit(done) {
  let square=full;
  const dialog=document.createElement('dialog');
  dialog.setAttribute('aria-label','Crop badge');
  dialog.style.cssText='border:0;border-radius:16px;padding:16px;width:min(510px,calc(100vw - 48px));box-sizing:content-box';
  dialog.innerHTML='<div style="display:flex;flex-direction:column;gap:12px">'+
    '<div style="display:flex;justify-content:space-between;align-items:center">'+
    '<button type="button">Cancel</button><strong>Crop badge</strong><button type="button">Done</button></div>'+
    '<canvas tabindex="0" role="img" aria-label="Move the illustration with the arrow keys or drag it" '+
    'style="width:100%;height:min(510px,65dvh);min-height:196px;touch-action:none;cursor:grab"></canvas>'+
    '<div style="display:flex;align-items:center;gap:10px">'+
    '<button type="button">Rotate</button><label for="badge-zoom">Zoom</label>'+
    '<input id="badge-zoom" style="flex:1;min-width:0" type="range" min="1" max="4" step="0.05" value="1">'+
    '<output>960 px</output></div></div>';
  const area=dialog.querySelector('canvas'), zoom=dialog.querySelector('input');
  const [cancel,accept,rotate]=dialog.querySelectorAll('button');
  const output=dialog.querySelector('output');
  function redraw(next=square) {
    square=next;
    output.value=square.width+' px';
    draw(area,square,true);
  }
  function resize(value) {
    zoom.value=String(value);
    const width=Math.round(WIDTH/+zoom.value);
    const offset=(width-square.width)/2;
    redraw(pan({...square,width},offset,offset));
  }
  zoom.oninput=()=>resize(+zoom.value);
  area.addEventListener('wheel',e=>{
    e.preventDefault();
    resize(+zoom.value-Math.sign(e.deltaY)*0.25);
  },{passive:false});
  area.onkeydown=e=>{
    const direction={ArrowLeft:[-12,0],ArrowRight:[12,0],ArrowUp:[0,-12],ArrowDown:[0,12]}[e.key];
    if (!direction) return;
    e.preventDefault();
    redraw(pan(square,...direction));
  };
  const pointers=new Map();
  function distance() {
    const [a,b]=pointers.values();
    return Math.hypot(a.clientX-b.clientX,a.clientY-b.clientY);
  }
  let initial;
  area.onpointerdown=e=>{
    if (e.button || pointers.size>=2) return;
    area.focus();
    if (e.isTrusted) area.setPointerCapture(e.pointerId);
    pointers.set(e.pointerId,e);
    initial=pointers.size===1 ? {square,e} : {zoom:+zoom.value,distance:distance()};
  };
  area.onpointermove=e=>{
    if (!pointers.has(e.pointerId)) return;
    pointers.set(e.pointerId,e);
    if (pointers.size===2) {
      if (initial.distance) resize(initial.zoom*distance()/initial.distance);
      return;
    }
    const scale=initial.square.width/Math.min(area.clientWidth,area.clientHeight);
    redraw(pan(initial.square,(e.clientX-initial.e.clientX)*scale,(e.clientY-initial.e.clientY)*scale));
  };
  area.onpointerup=area.onpointercancel=area.onlostpointercapture=e=>{
    if (pointers.delete(e.pointerId)) initial={square,e:pointers.values().next().value};
  };
  rotate.onclick=()=>redraw({...square,x:WIDTH-square.y-square.width,y:square.x,turns:(square.turns+1)%4});
  cancel.onclick=()=>dialog.close();
  accept.onclick=()=>dialog.close('done');
  const observer=new ResizeObserver(()=>redraw());
  dialog.onclose=()=>{
    observer.disconnect();
    dialog.remove();
    done(dialog.returnValue==='done' ? square : null);
  };
  document.body.append(dialog);
  dialog.showModal();
  observer.observe(area);
  area.focus();
  redraw();
}

export function badges(ex,read,write,refresh) {
  const session=crypto.randomUUID();
  let token='', selection=null, active=false;
  function preview(el) {
    const canvas=document.createElement('canvas');
    canvas.style.cssText='display:block;width:100%;height:100%';
    el.style.position='relative';
    canvas.style.position='absolute';
    el.setAttribute('role','img');
    el.append(canvas);
    let current;
    const paint=()=>draw(canvas,current===token ? selection : null);
    new ResizeObserver(paint).observe(el);
    return attrs=>{
      if (current===attrs.token) return;
      current=attrs.token;
      paint();
    };
  }
  function services() {
    if (active) return;
    for (let i=0; i<ex.ex_service_count(); ++i) {
      const request=ex.ex_service_token(i);
      if (request<=0 || read(ex.ex_service_name(i))!=='edit') continue;
      active=true;
      edit(next=>{
        active=false;
        if (request!==ex.ex_service_token(i)) return;
        const result={token:'',size:''};
        if (next) {
          selection=next;
          const {x,y,width,turns}=next;
          token=result.token=['v1',session,x,y,width,turns].join('/');
          result.size=width+' × '+width+' px';
        }
        const response=JSON.stringify(result);
        if (ex.ex_service_reply(i,request,write(response),new TextEncoder().encode(response).length)) refresh();
      });
      break;
    }
  }
  return {preview,services};
}
