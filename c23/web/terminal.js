// Project the example's generated log, including its fixed 200 × 60 load
// measurement. All line contents, clocks and pane lifetimes belong to C.
const columns=200, rows=60;
const texture=document.createElement('canvas');
texture.width=columns;
texture.height=rows;
const paint=texture.getContext('2d');
const cells=paint.createImageData(columns,rows);
for (let i=0;i<columns*rows;i++) {
  cells.data[i*4]=Math.floor(i/columns)*4;
  cells.data[i*4+2]=Math.floor(i%columns/2);
  cells.data[i*4+3]=255;
}
function background(ctx,frame,width,height) {
  for (let i=1;i<cells.data.length;i+=4) cells.data[i]=frame%128;
  paint.putImageData(cells,0,0);
  ctx.imageSmoothingEnabled=false;
  ctx.drawImage(texture,0,0,columns*width,rows*height);
}

export function attachTerminal(ex,i,canvas,read,refresh) {
  const ctx=canvas.getContext('2d',{alpha:false});
  canvas.style.cssText='display:block;height:0;touch-action:none';
  const points=new Map();
  let lineHeight=17, timer, frameRequest;
  function render(frame) {
    const scale=devicePixelRatio, width=canvas.clientWidth, height=canvas.clientHeight;
    if (!width || !height) return;
    if (canvas.width!==Math.round(width*scale)) canvas.width=Math.round(width*scale);
    if (canvas.height!==Math.round(height*scale)) canvas.height=Math.round(height*scale);
    ctx.setTransform(scale,0,0,scale,0,0);
    ctx.fillStyle='#0d0d12';
    ctx.fillRect(0,0,width,height);
    if (frame<0) return;
    const size=ex.ex_terminal_size(i);
    ctx.font=size+'px monospace';
    lineHeight=Math.ceil(size*1.2);
    const shown=frame ? rows : Math.max(1,Math.floor(height/lineHeight));
    if (frame) background(ctx,frame,ctx.measureText('M').width,lineHeight);
    for (let y=0;y<shown;++y) {
      const line=read(ex.ex_terminal_row(i,y,shown));
      if (!line) continue;
      ctx.fillStyle=line.includes(' 500 ')?'#ff786e':'#dedede';
      ctx.fillText(line,0,y*lineHeight+size);
    }
  }
  function draw() { render(ex.ex_terminal_frame(i)); }
  function tick() {
    clearTimeout(timer);
    cancelAnimationFrame(frameRequest);
    if (!ex.ex_visible(i) || document.hidden) return;
    const changed=ex.ex_terminal_tick(i,performance.now());
    const frame=ex.ex_terminal_frame(i);
    render(frame);
    if (changed) queueMicrotask(refresh);
    if (frame>0) frameRequest=requestAnimationFrame(tick);
    else if (frame===0 && canvas.dataset.work==='lines') timer=setTimeout(tick,100);
  }
  function distance() {
    const [a,b]=points.values();
    return Math.hypot(a.clientX-b.clientX,a.clientY-b.clientY);
  }
  canvas.addEventListener('wheel',e=>{
    e.preventDefault();
    if (e.ctrlKey) ex.ex_terminal_zoom(i,Math.exp(-e.deltaY*.005));
    else ex.ex_terminal_scroll(i,e.deltaY*(e.deltaMode===1?1:e.deltaMode===2?canvas.clientHeight/lineHeight:1/lineHeight));
    draw();
  },{passive:false});
  canvas.onpointerdown=e=>{
    if (e.button || points.size>=2) return;
    if (e.isTrusted) canvas.setPointerCapture(e.pointerId);
    points.set(e.pointerId,e);
  };
  canvas.onpointermove=e=>{
    const last=points.get(e.pointerId);
    if (!last) return;
    const before=points.size===2 && distance();
    points.set(e.pointerId,e);
    if (before) ex.ex_terminal_zoom(i,distance()/before);
    else ex.ex_terminal_scroll(i,(last.clientY-e.clientY)/lineHeight);
    draw();
  };
  canvas.onpointerup=canvas.onpointercancel=canvas.onlostpointercapture=e=>points.delete(e.pointerId);
  new ResizeObserver(draw).observe(canvas);
  document.addEventListener('visibilitychange',tick);
  return tick;
}
