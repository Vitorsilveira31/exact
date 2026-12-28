// Draws one `@exact/shader` canvas (LLP 1181), mounted as a game's embed.mjs is.
import {RingDevice,encodeWire} from './ring.mjs';
import {frameSchema} from './frame-schema.mjs';
import {decodeReplies} from './shared/replies.mjs';
import {Timeline} from './timeline.mjs';

// One triangle covers the canvas. It follows the app's text, so a browser's message about the
// shader has the line of the app's file.
const VERTEX=`
@vertex fn exact_shader_vertex(@builtin(vertex_index) i:u32)->@builtin(position) vec4<f32>{return vec4<f32>(f32(i&1u)*4.0-1.0,f32(i&2u)*2.0-1.0,0.0,1.0);}`;
const STALE=Error('the device was replaced');
const RGBA={name:'Rgba8Unorm'},SURFACE=0;

const number=(holds,expected)=>value=>{
  if(typeof value!=='number'||!holds(value))throw Error('expected '+expected);
  return value;
};
const whole=(min,max)=>number(n=>Number.isInteger(n)&&n>=min&&n<=max,`a whole number from ${min} to ${max}`);
const finite=number(n=>Number.isFinite(Math.fround(n)),'a finite number');
const list=count=>value=>{
  if(!Array.isArray(value)||value.length!==count)throw Error(`expected a list of ${count} numbers`);
  return value.map(finite);
};
/** How each kind of argument is read. A refused value leaves the last good one in place. */
const READ={
  renderScale:number(n=>n>0&&n<=1,'a number above 0 and at most 1'),
  maxFps:number(n=>Number.isInteger(n)&&n>=0,'a whole number of at least 0'),
  playbackRate:number(n=>n>=0,'a number of at least 0'),
  f32:finite,i32:whole(-2147483648,2147483647),u32:whole(0,4294967295),
  vec2f:list(2),vec3f:list(3),vec4f:list(4),
};

async function request() {
  const adapter=await navigator.gpu.requestAdapter();
  if(!adapter)throw Error('This browser has no WebGPU adapter');
  return adapter.requestDevice();
}
/** Asks for a device that every shader canvas of `page` can use until it is lost. */
function lend(page) {
  const loan={users:0},end=()=>{if(page.loan===loan)page.loan=null;};
  loan.raw=request().then(raw=>{
    const {destroy}=raw;
    raw.lost.then(end);
    // Each RingDevice calls this as it is freed. The last one ends the device.
    raw.destroy=()=>{
      if(--loan.users)return;
      end();
      destroy.call(raw);
    };
    return raw;
  });
  loan.raw.catch(end);
  return loan;
}
function borrow(page) {
  const loan=page.loan??=lend(page);
  loan.users++;
  return loan.raw;
}

export function mount(canvas,{wgsl,entry,size,members,values,live,alphaMode,onRecord}) {
  const kinds=new Map(members),timeline=new Timeline(),listeners=new AbortController(),{signal}=listeners;
  const reduced=matchMedia('(prefers-reduced-motion: reduce)');
  const given={renderScale:1,maxFps:0,playbackRate:1,...values};
  const timed=kinds.has('time');
  timeline.rate=given.playbackRate;
  let device,target,box,inView=false,dirty=true,busy=true,drawn=false,losses=0,attempt=0,raf=0,due=0,submission=0n,record=0,reported;
  let refused='',failure='';

  const report=()=>{
    const error=failure||refused,ready=drawn&&!failure,text=JSON.stringify([ready,error]);
    if(signal.aborted||text===reported)return;
    reported=text;
    onRecord({ready,error},++record);
  };
  const shown=()=>inView&&!document.hidden&&box?.width>0&&box.height>0;
  const moving=()=>timed&&given.playbackRate>0&&!reduced.matches;
  const wake=()=>{
    if(signal.aborted||!shown()||!moving())timeline.hold();
    if(raf||busy||failure||signal.aborted||!shown()||!(dirty||moving()))return;
    raf=requestAnimationFrame(frame);
  };
  const change=()=>{dirty=true;wake();};

  /** Run commands, and wait for a terminal reply to each of them. */
  async function run(commands,bytes=new Uint8Array()) {
    const on=device;
    on.submit(++submission,encodeWire({commands,bytes},frameSchema,frameSchema.record));
    for(;;){
      for(const {body} of decodeReplies(on.poll())){
        if(body.name==='Refused')throw Error(body.refusal.reason);
        if(body.name==='Fault')throw Error(body.reason);
      }
      if(!on.pending())return;
      await on.settled();
      if(on!==device)throw STALE;
    }
  }

  let index=0;
  const handle=()=>({index:++index,generation:device.generation()});

  async function open() {
    if(!navigator.gpu)throw Error('This browser has no WebGPU');
    const borrowed=borrow(canvas._gameShared);
    const [source,raw]=await Promise.all([
      fetch(wgsl).then(reply=>{if(!reply.ok)throw Error(`The shader returned HTTP ${reply.status}`);return reply.text();}),
      borrowed,
    ]).catch(error=>{borrowed.then(raw=>raw.destroy(),()=>{});throw error;});
    if(signal.aborted){raw.destroy();return;}
    index=0;
    const on=device=new RingDevice(raw);
    on.lost().then(()=>{if(on===device&&!signal.aborted)lost();});
    const text=new TextEncoder(),chunks=[source+VERTEX,'exact_shader_vertex',entry].map(s=>text.encode(s));
    const bytes=new Uint8Array(chunks.reduce((n,c)=>n+c.length,0)),ranges=[];
    let at=0;
    for(const chunk of chunks){bytes.set(chunk,at);ranges.push({offset:at,length:chunk.length});at+=chunk.length;}
    const shader=handle(),group=handle(),layout=handle(),pipeline=handle(),commands=[
      {name:'CreateShaderModule',handle:shader,source:ranges[0],requires:0},
      {name:'CreateBindGroupLayout',handle:group,entries:size?[{binding:0,visibility:{name:'Fragment'},kind:{name:'Uniform'}}]:[]},
      {name:'CreatePipelineLayout',handle:layout,groups:size?[group]:[]},
      {name:'CreateRenderPipeline',handle:pipeline,desc:{
        layout,shader,vertex_entry:ranges[1],fragment_entry:ranges[2],vertices:[],
        targets:[{format:RGBA,blend:null,write_mask:15}],
        depth:null,topology:{name:'TriangleList'},strip_index:null,samples:{name:'One'},cull:{name:'None'},front:{name:'Ccw'},
      }},
    ];
    let buffer,binding;
    if(size){
      buffer=handle();binding=handle();
      commands.push({name:'CreateBuffer',handle:buffer,desc:{size,usage:18}},
        {name:'CreateBindGroup',handle:binding,layout:group,entries:[{binding:0,resource:{name:'Buffer',handle:buffer,offset:0,size}}]});
    }
    await run(commands,bytes);
    target={pipeline,buffer,binding,limit:raw.limits.maxTextureDimension2D,attached:false};
  }

  // Another canvas can lose the device before this one draws. A second loss with no picture between
  // would repeat.
  function lost() {
    device.free();
    device=target=null;
    drawn=false;
    attempt++;
    if(++losses>1){fail(Error('The GPU device was lost'));return;}
    start();
  }
  function fail(error) {
    if(signal.aborted||error===STALE)return;
    failure=error.message;
    if(target?.attached){device.detach(SURFACE);target.attached=false;}
    report();
  }
  function start() {
    const own=attempt;
    busy=true;
    // After a loss, the attempt that it interrupted still ends, with an error that no longer counts.
    open().catch(error=>{if(own===attempt)fail(error);})
      .finally(()=>{if(own!==attempt)return;busy=false;release();change();});
  }
  /** Gives the memory and the device back once the canvas is closed and no frame is under way. */
  function release() {
    if(!signal.aborted||busy||!device)return;
    const {texture,buffer}=target??{};
    if(target?.attached)device.detach(SURFACE);
    const commands=Object.entries({Texture:texture,Buffer:buffer}).filter(([,handle])=>handle)
      .map(([name,handle])=>({name:'Destroy',kind:{name},handle}));
    if(commands.length)device.submit(++submission,encodeWire({commands,bytes:new Uint8Array()},frameSchema,frameSchema.record));
    device.free();
    device=null;
  }

  function uniforms(time) {
    const bytes=new Uint8Array(size),view=new DataView(bytes.buffer);
    const filled={time,resolution:[target.width,target.height],devicePixelRatio:devicePixelRatio*given.renderScale};
    for(const [name,[kind,offset]] of kinds){
      const value=filled[name]??given[name];
      const write=kind==='i32'?'setInt32':kind==='u32'?'setUint32':'setFloat32';
      [value??0].flat().forEach((n,i)=>view[write](offset+i*4,n,true));
    }
    return bytes;
  }

  async function draw(time) {
    const [width,height]=[box.width,box.height].map(n=>Math.min(target.limit,Math.max(1,Math.round(n*given.renderScale))));
    if(target.width!==width||target.height!==height){
      // The last picture stays, stretched, until the new texture exists.
      const texture=handle(),view=handle(),old=target.texture;
      await run([
        {name:'CreateTexture',handle:texture,desc:{size:{width,height},format:RGBA,usage:9,samples:{name:'One'},layers:0}},
        {name:'CreateTextureView',handle:view,texture},
        ...(old?[{name:'Destroy',kind:{name:'TextureView'},handle:target.view},{name:'Destroy',kind:{name:'Texture'},handle:old}]:[]),
      ]);
      Object.assign(target,{texture,view,width,height});
      if(target.attached)await device.resize(SURFACE,width,height);
      else{
        canvas.width=width;canvas.height=height;
        await device.attach(SURFACE,canvas,alphaMode);
        target.attached=true;
      }
    }
    const {pipeline,buffer,binding,texture,view}=target;
    await run([
      ...(size?[{name:'WriteBuffer',buffer,offset:0,bytes:{offset:0,length:size}}]:[]),
      {name:'BeginRenderPass',desc:{colors:[{view,resolve:null,load:{name:'Clear',value:[0,0,0,0]},store:{name:'Store'}}],depth:null,reads:[],pass:0}},
      {name:'SetPipeline',handle:pipeline},
      ...(size?[{name:'SetBindGroup',index:0,handle:binding}]:[]),
      {name:'Draw',vertices:{start:0,end:3},instances:{start:0,end:1}},
      {name:'EndRenderPass'},
      {name:'Present',target:{name:'Surface',surface:SURFACE,texture}},
    ],uniforms(time));
  }

  function frame(now) {
    raf=0;
    if(!target||!shown()){wake();return;}
    // The limit is for a running animation. Any other picture is due at once.
    if(given.maxFps&&moving()){
      if(now<due-1){wake();return;}
      const interval=1000/given.maxFps;
      due=due+interval<now?now+interval:due+interval;
    }
    if(moving())timeline.advance(now);
    dirty=false;busy=true;
    const on=device;
    draw(timeline.time).then(()=>{if(on===device){drawn=true;losses=0;}},error=>{if(on===device)fail(error);})
      .finally(()=>{if(on!==device)return;busy=false;release();report();wake();});
  }

  const sizes=new ResizeObserver(([row])=>{
    const device=row.devicePixelContentBoxSize?.[0],css=row.contentBoxSize[0];
    const ratio=device?1:devicePixelRatio,read=device??css;
    box={width:read.inlineSize*ratio,height:read.blockSize*ratio};
    change();
  });
  // Safari has no device-pixel box.
  try{sizes.observe(canvas,{box:'device-pixel-content-box'});}catch{sizes.observe(canvas);}
  const views=new IntersectionObserver(rows=>{inView=rows.at(-1).isIntersecting;wake();});
  views.observe(canvas);
  document.addEventListener('visibilitychange',wake,{signal});
  reduced.addEventListener('change',wake,{signal});
  start();

  return {
    // The page around the canvas waits for nothing here: `ShaderState` says when it draws.
    ready:Promise.resolve(true),
    /** The computed arguments' values, in the order of `live`. */
    values(text) {
      refused='';
      const {maxFps}=given;
      JSON.parse(text).forEach((value,i)=>{
        const name=live[i];
        try{given[name]=READ[kinds.get(name)?.[0]??name](value);}
        catch(error){refused=`${name}: ${error.message}`;}
      });
      timeline.rate=given.playbackRate;
      if(given.maxFps!==maxFps)due=0;
      // The page binds these in the middle of an update, and a record is an update of its own.
      queueMicrotask(report);
      change();
    },
    close() {
      listeners.abort();
      cancelAnimationFrame(raf);
      sizes.disconnect();views.disconnect();
      release();
    },
  };
}
