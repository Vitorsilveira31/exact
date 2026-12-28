// Runs one surface on its own thread. The page's embed.mjs opens it, then sends one array for each
// event: the export to call, a text for it to read or null, and its numbers.
import {bindEncoder,webGpuDeviceDescriptor} from './ring.mjs';
import {decodeReplies} from './shared/replies.mjs';
import {glyphs} from './glyphs.mjs';

const NO_GPU='This browser has no WebGPU. Show another view from error=.';
const CANVAS=0,DRAW_AND_PRESENT=0,DRAW=1,PRESENT=2,MOST_LOSSES=5;
const encoder=new TextEncoder(),decoder=new TextDecoder();

let wasm,session,device,submit,canvas,kinds,most;
let size=[0,0],visible=true,busy=true,lost=false,ended=false,watching=false,losses=0,submission=0n;
let raf=0,timer=0,panic;
/** What came before the surface was open. */
let early=[];

const text=(at,length)=>decoder.decode(new Uint8Array(wasm.memory.buffer,at,length));
const answered=()=>text(wasm.text(session),wasm.text_len(session));

function put(bytes) {
  const at=wasm.put(session,bytes.length);
  new Uint8Array(wasm.memory.buffer,at,bytes.length).set(bytes);
}

/** Tells the page what the surface told the app. */
function tell() {
  for(let told;(told=wasm.take(session));)postMessage([told,answered()]);
}

/** An error ends the surface, and the canvas keeps its last picture. */
function end(error) {
  if(ended)return;
  ended=true;
  cancelAnimationFrame(raf);
  clearTimeout(timer);
  if(session&&!panic)tell();
  postMessage([0,panic??error.message]);
}

/** Asks for a frame when the surface wants one. */
function look() {
  if(ended||busy||raf||!visible)return;
  clearTimeout(timer);
  const due=wasm.due(session,Number(lost));
  if(due<0)return;
  const wait=due-performance.now();
  if(wait>0)timer=setTimeout(look,wait);
  else raf=requestAnimationFrame(now=>frame(now).catch(end));
}

async function frame(now) {
  raf=0;
  wasm.clock(session,now);
  if(!lost&&wasm.early(session))return look();
  busy=true;
  while(lost)await recover();
  const [width,height]=size;
  if(canvas.width===width&&canvas.height===height)await run(DRAW_AND_PRESENT);
  else{
    // A canvas loses its picture with its size, so the new one is ready before that.
    await run(DRAW);
    if(!lost&&wasm.pictured(session)){
      await device.resize(CANVAS,width,height);
      await run(PRESENT);
    }
  }
  if(ended)return;
  if(!lost)losses=0;
  busy=false;
  tell();
  look();
}

async function run(what) {
  try{submit(++submission,what,0);}
  catch(error){
    if(!/device lost/.test(error.message))throw error;
    lost=true;
    return;
  }
  await settle();
}

/** Waits until the frame is committed. */
async function settle() {
  for(;;){
    const replies=decodeReplies(device.poll()).map(({body})=>body);
    if(replies.some(({name})=>name==='DeviceLost')){lost=true;return;}
    for(const reply of replies){
      if(reply.name==='Refused')throw Error(reply.refusal.reason);
      if(reply.name==='Fault')throw Error(reply.reason);
    }
    if(!device.pending())return;
    if(replies.some(({name})=>name==='Committed'))return watch();
    await device.settled();
  }
}

/** Hears a fault that the device finds after the commit. */
function watch() {
  if(watching)return;
  watching=true;
  device.settled().then(()=>{
    watching=false;
    if(!busy&&!ended&&!lost)return settle();
  }).catch(end);
}

async function request() {
  const adapter=await navigator.gpu?.requestAdapter();
  if(!adapter)throw Error(NO_GPU);
  const raw=await adapter.requestDevice(webGpuDeviceDescriptor(adapter,[]));
  most=raw.limits.maxTextureDimension2D;
  return raw;
}

function guard() {
  device.lost().then(()=>{lost=true;look();});
}

async function recover() {
  if(++losses>MOST_LOSSES)throw Error(`The GPU was lost ${MOST_LOSSES} times with no frame between.`);
  device.poll();
  await device.recover();
  lost=false;
  guard();
  wasm.device(session,device.generation());
}

/** The arguments as Args::read takes them: the name, the type and the value of each. */
function encodeArgs(values) {
  const fields=kinds.flatMap(([name,known],i)=>{
    // JSON has no NaN and writes null for it.
    const given=values[i]??NaN,kind=known||typeof given;
    const value=kind==='number'?new Uint8Array(new Float64Array([given]).buffer):
      kind==='color'?Uint8Array.from(given):typeof given==='boolean'?Uint8Array.of(Number(given)):encoder.encode(given);
    return [encoder.encode(name),encoder.encode(kind),value];
  });
  const bytes=new Uint8Array(fields.reduce((n,field)=>n+4+field.length,0));
  const view=new DataView(bytes.buffer);
  let at=0;
  for(const field of fields){
    view.setUint32(at,field.length,true);
    bytes.set(field,at+4);
    at+=4+field.length;
  }
  return bytes;
}

function hear([name,given,...numbers]) {
  if(ended)return;
  if(name==='hide'){
    visible=!numbers[0];
    if(!visible){
      cancelAnimationFrame(raf);
      raf=0;
    }
  }
  if(name==='resize'){
    size=numbers.slice(0,2).map(n=>Math.min(n,most));
    numbers=[...size,numbers[2]];
  }
  if(given!==null)put(name==='args'?encodeArgs(JSON.parse(given)):encoder.encode(given));
  wasm[name](session,...numbers);
  tell();
  look();
}

const face=async({family,url,weight,italic})=>{
  const font=new FontFace(family,`url(${JSON.stringify(url)})`,{weight:weight.join(' '),style:italic?'italic':'normal'});
  try{self.fonts.add(await font.load());}
  catch(error){console.warn(`The font ${family} did not load: ${error.message}`);}
};

async function open({canvas:given,row,args,fonts}) {
  canvas=given;
  kinds=args;
  const [raw,module]=await Promise.all([
    request(),
    WebAssembly.compileStreaming(fetch(new URL('./surface.wasm',import.meta.url))),
    ...fonts.map(face),
  ]);
  const wake=()=>queueMicrotask(()=>{
    if(ended)return;
    tell();
    look();
  });
  const imports={exact_surface:{
    wake,
    panicked(at,length){
      panic=text(at,length);
      queueMicrotask(()=>end());
    },
    ...glyphs(()=>wasm.memory,fonts),
  }};
  // A crate that uses wasm-bindgen imports the glue that the build put beside this file.
  const names=new Set(WebAssembly.Module.imports(module).map(row=>row.module));
  names.delete('exact_surface');
  for(const name of names)imports[name]=await import(name);
  const refused=()=>Error(answered());
  ({wasm,pointer:session,device,draw:submit}=bindEncoder(raw,module,{identity:BigInt(row),imports,request,refused}));
  for(const name of names)imports[name].__wbg_set_wasm?.(wasm);
  wasm.__wbindgen_start?.();
  guard();
  await device.attach(CANVAS,canvas);
  wasm.open(session);
  wasm.device(session,device.generation());
  busy=false;
  const events=early;
  early=null;
  events.forEach(hear);
  tell();
  look();
}

onmessage=({data})=>{
  if(!canvas){
    open(data).catch(end);
    canvas=data.canvas;
  }else if(early)early.push(data);
  else try{hear(data);}catch(error){end(error);}
};
