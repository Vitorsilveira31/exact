import {afterAll, beforeAll, expect, test} from 'bun:test';
import {mkdirSync, mkdtempSync, rmSync, writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
import {cdpBrowser} from '../../../../tools/browser/launch.mjs';
import {fixtureReady, webPublisher} from '../../../../web/tests/support/browser.mjs';

const GRADIENT=`struct Uniforms { time: f32, resolution: vec2f, level: f32 }
@group(0) @binding(0) var<uniform> u: Uniforms;
@fragment
fn main(@builtin(position) pixel: vec4f) -> @location(0) vec4f {
  return vec4f(pixel.xy / u.resolution * u.level, u.time / 255.0, 1.0);
}`;
const STILL=`@fragment fn still() -> @location(0) vec4f { return vec4f(0.0, 0.5, 0.0, 0.5); }`;
const app=(canvas,id='fog')=>`use shader, ShaderState from "@exact/shader"
component App:
  resource fx = exactSurface("${id}") as shape ShaderState
  state rate = 1
  action faster:
    rate = 3
  action reverse:
    rate = -1
  view:
    column width="100%":
      canvas ${canvas} width=200 height=100 background-color="#123456" aria-hidden=true:
        button "Faster" testId="faster" press=faster
        button "Reverse" testId="reverse" press=reverse
      text (fx.ready ? "ready" : "waiting") testId="ready"
      text fx.error testId="error"
`;
const fog=args=>app(`id="fog" surface=shader(src="assets/fog.wgsl", ${args})`);

const tmp=mkdtempSync(join(tmpdir(),'exact-shader-'));
let browser, sites=0;
// The headless shell presents a WebGPU canvas only when Skia draws with Vulkan too.
const SOFTWARE=['--enable-unsafe-webgpu','--use-webgpu-adapter=swiftshader','--use-angle=swiftshader','--enable-features=Vulkan','--use-vulkan=swiftshader','--disable-vulkan-surface'];
beforeAll(async()=>{browser=await cdpBrowser({args:SOFTWARE});});
afterAll(async()=>{await browser?.close();rmSync(tmp,{recursive:true,force:true});});

function publish(contract,wgsl){
  const dir=join(tmp,`app-${sites++}`),out=join(dir,'out');
  mkdirSync(join(dir,'assets'),{recursive:true});
  writeFileSync(join(dir,'app.json'),JSON.stringify({name:'Fog',app:{id:'dev.exact.fog',name:'Fog'},packages:['@exact/shader']}));
  writeFileSync(join(dir,'app.contract'),contract);
  writeFileSync(join(dir,'assets/fog.wgsl'),wgsl);
  const built=Bun.spawnSync([webPublisher(process.env.EXACT_WEB_PUBLISHER),'--static-web','build',dir,'--out',out,'--json']);
  return {out,built:JSON.parse(built.stdout.toString())};
}

// Counts the pictures a page presents. With `stepped`, the page draws only when the test calls `step`.
const OBSERVE=`
  window.pictures=0;
  const take=GPUCanvasContext.prototype.getCurrentTexture;
  GPUCanvasContext.prototype.getCurrentTexture=function(){pictures++;return take.call(this);};`;
const STEPPED=`
  window.frames=[];
  let asked=0;
  window.requestAnimationFrame=f=>{const frame=now=>f(now);frame.id=++asked;frames.push(frame);return asked;};
  window.cancelAnimationFrame=id=>{frames=frames.filter(frame=>frame.id!==id);};
  window.step=now=>{for(const f of frames.splice(0))f(now);};`;

async function open({contract,wgsl=GRADIENT,setup='',seed=text=>text}){
  const {out,built}=publish(contract,wgsl);
  expect(built.verdict,JSON.stringify(built.findings)).toBe('pass');
  const server=Bun.serve({hostname:'127.0.0.1',port:0,async fetch(request){
    const {pathname}=new URL(request.url),file=Bun.file(join(out,pathname==='/'?'index.html':pathname));
    if(!await file.exists())return new Response(null,{status:404});
    const type={'mjs':'text/javascript','wgsl':'text/wgsl'}[pathname.split('.').pop()]??'text/html';
    return new Response(seed(await file.text(),pathname),{headers:{'Content-Type':type}});
  }});
  const {targetId,sessionId}=await browser.page();
  const send=(method,params)=>browser.cdp.send(method,params,sessionId);
  const evaluate=async expression=>{
    const {result,exceptionDetails}=await send('Runtime.evaluate',{expression,awaitPromise:true,returnByValue:true});
    if(exceptionDetails)throw Error(exceptionDetails.exception?.description??exceptionDetails.text);
    return result.value;
  };
  await send('Page.enable',{});
  await send('Page.addScriptToEvaluateOnNewDocument',{source:setup});
  await send('Page.navigate',{url:server.url.href});
  const page={
    send,evaluate,
    until:(name,signal)=>fixtureReady({evaluate},name,signal),
    text:id=>evaluate(`document.querySelector('[data-testid=${id}]').textContent`),
    press:id=>evaluate(`document.querySelector('[data-testid=${id}]').click()`),
    /** One frame at \`now\` seconds, once its picture is presented. */
    async step(now){
      await page.until('a requested frame','frames.length>0');
      const before=await evaluate('pictures');
      await evaluate(`step(${now*1000})`);
      await page.until('a picture',`pictures>${before}`);
    },
    /** What the screen shows at each point of the canvas, in CSS pixels. */
    pixels:(...points)=>page.pixelsOf('canvas',...points),
    async pixelsOf(canvas,...points){
      const clip=await evaluate(`(({x,y,width,height})=>({x,y,width,height,scale:1}))(document.querySelector(${JSON.stringify(canvas)}).getBoundingClientRect())`);
      const {data}=await send('Page.captureScreenshot',{format:'png',clip});
      return evaluate(`(async()=>{
        const image=await createImageBitmap(await (await fetch('data:image/png;base64,${data}')).blob());
        const c=new OffscreenCanvas(image.width,image.height).getContext('2d');
        c.drawImage(image,0,0);
        return ${JSON.stringify(points)}.map(([x,y])=>[...c.getImageData(x,y,1,1).data.slice(0,3)]);
      })()`);
    },
    async close(){await browser.cdp.send('Target.closeTarget',{targetId});server.stop(true);},
  };
  return page;
}

function near(actual,expected,tolerance){
  actual.forEach((pixel,i)=>pixel.forEach((channel,j)=>
    expect(Math.abs(channel-expected[i][j]),`point ${i}: ${pixel}, expected ${expected[i]}`).toBeLessThanOrEqual(tolerance)));
}

test.each([[1,200,100],[0.5,100,50]])('a gradient keeps its place at renderScale %p',async(scale,width,height)=>{
  const page=await open({contract:fog(`renderScale=${scale}, playbackRate=rate, level=1`),setup:OBSERVE+STEPPED});
  try{
    await page.step(0);
    const points=[[20,85],[100,85],[180,85],[190,50]];
    near(await page.pixels(...points),points.map(([x,y])=>[x/200*255,y/100*255,0]),4);
    expect(await page.evaluate(`[document.querySelector('canvas').width,document.querySelector('canvas').height]`)).toEqual([width,height]);
    await page.until('the state',`document.querySelector('[data-testid=ready]').textContent==='ready'`);
    expect(await page.text('error')).toBe('');
  }finally{await page.close();}
},30000);

const timeAfterChange=async seed=>{
  const page=await open({contract:fog('playbackRate=rate, level=1'),setup:OBSERVE+STEPPED,seed});
  try{
    await page.step(0);
    await page.step(60);
    const [[,,before]]=await page.pixels([190,50]);
    await page.press('faster');
    await page.step(60.016);
    const [[,,after]]=await page.pixels([190,50]);
    return {page,before,after};
  }catch(error){await page.close();throw error;}
};

test('time goes on from the value it reached when playbackRate changes, and stands while nothing shows it',async()=>{
  const {page,before,after}=await timeAfterChange();
  try{
    expect([before,after]).toEqual([60,60]);
    await page.step(62.016);
    near(await page.pixels([190,50]),[[242,127,66]],3);
    // Out of view: no frame is asked for, and the first one back shows the same time.
    const move=y=>page.evaluate(`document.body.style.transform='translateY(${y}px)',new Promise(done=>new IntersectionObserver((rows,o)=>{if(rows[0].isIntersecting===${y===0}){o.disconnect();setTimeout(done);}}).observe(document.querySelector('canvas')))`);
    await move(5000);
    await page.evaluate('step(100000)');
    expect(await page.evaluate('frames.length')).toBe(0);
    await move(0);
    await page.step(200);
    near(await page.pixels([190,50]),[[242,127,66]],3);
    await page.send('Emulation.setEmulatedMedia',{features:[{name:'prefers-reduced-motion',value:'reduce'}]});
    await page.evaluate('step(300000)');
    expect(await page.evaluate('frames.length')).toBe(0);
    await page.press('reverse');
    await page.until('the refusal',`document.querySelector('[data-testid=error]').textContent!==''`);
    expect(await page.text('error')).toBe('playbackRate: expected a number of at least 0');
    expect(await page.text('ready')).toBe('ready');
  }finally{await page.close();}
},30000);

test('a clock that multiplies by the rate jumps',async()=>{
  const {page,after}=await timeAfterChange((text,path)=>path.endsWith('/timeline.mjs')
    ?text.replace(/advance\(now\)\{[^]*?\n  \}/,'advance(now){return this.time=now/1000*this.rate;}'):text);
  await page.close();
  expect(after).toBe(180);
},30000);

test('a still shader draws once, and lets the page through its soft edge',async()=>{
  const page=await open({contract:app('surface=shader(src="assets/fog.wgsl", alphaMode="premultiplied")','shader'),wgsl:STILL,setup:OBSERVE});
  try{
    await page.until('a picture','pictures>0');
    await new Promise(resolve=>setTimeout(resolve,2000));
    expect(await page.evaluate('pictures')).toBe(1);
    near(await page.pixels([190,50]),[[9,26+128,43]],2);
  }finally{await page.close();}
},30000);

test('maxFps draws fewer pictures of a running shader',async()=>{
  const inOneSecond=async args=>{
    const page=await open({contract:fog(args),setup:OBSERVE});
    try{
      await page.until('a picture','pictures>0');
      return await page.evaluate(`(async()=>{const before=pictures;await new Promise(done=>setTimeout(done,1000));return pictures-before;})()`);
    }finally{await page.close();}
  };
  const free=await inOneSecond('level=1'),limited=await inOneSecond('maxFps=10, level=1');
  expect(limited).toBeGreaterThan(0);
  expect(limited*2).toBeLessThan(free);
},30000);

test('a changed maxFps counts from the change',async()=>{
  const page=await open({contract:fog('maxFps=rate, level=1'),setup:OBSERVE+STEPPED});
  try{
    await page.step(0);
    await page.press('faster');
    await page.step(0.1);
    await page.until('a requested frame','frames.length>0');
    expect(await page.evaluate('step(300),[frames.length,pictures]')).toEqual([1,2]);
    await page.step(0.45);
  }finally{await page.close();}
},30000);

test('a still shader draws a new value at once, whatever its maxFps',async()=>{
  const page=await open({contract:fog('playbackRate=0, maxFps=1, level=rate'),setup:OBSERVE+STEPPED});
  try{
    await page.step(0);
    await page.press('faster');
    await page.until('a requested frame','frames.length>0');
    expect(await page.evaluate('step(16),[frames.length,pictures]')).toEqual([0,2]);
  }finally{await page.close();}
},30000);

// The first device is lost as its second picture is done, each later one before it draws.
const LOSSES=`
  window.devices=0;
  const losses=new WeakMap(),pop=GPUDevice.prototype.popErrorScope,request=GPUAdapter.prototype.requestDevice;
  Object.defineProperty(GPUDevice.prototype,'lost',{get(){return losses.get(this).promise;}});
  GPUAdapter.prototype.requestDevice=async function(...args){
    const device=await request.apply(this,args);
    losses.set(device,{...Promise.withResolvers(),first:++devices===1});
    return device;
  };
  GPUDevice.prototype.popErrorScope=function(){
    const {first,resolve}=losses.get(this);
    return pop.call(this).then(error=>{if(!first||pictures>1)resolve();return error;});
  };`;
test('a canvas asks for one new device, also when it loses the first as a picture ends',async()=>{
  const page=await open({contract:fog('level=1'),setup:OBSERVE+LOSSES});
  try{
    await page.until('the reason',`document.querySelector('[data-testid=error]').textContent!==''`);
    // Time for a third request, which would follow the second loss at once.
    await new Promise(resolve=>setTimeout(resolve,300));
    expect(await page.evaluate('devices')).toBe(2);
  }finally{await page.close();}
},30000);

const PAIR=`use shader, ShaderState from "@exact/shader"
component App:
  resource first = exactSurface("first") as shape ShaderState
  resource second = exactSurface("second") as shape ShaderState
  state one = true
  state two = true
  action hide:
    one = false
  action clear:
    one = false
    two = false
  action show:
    one = true
    two = true
  view:
    column width="100%":
      if one:
        canvas id="first" surface=shader(src="assets/fog.wgsl", level=1) width=200 height=100 aria-hidden=true
      if two:
        canvas id="second" surface=shader(src="assets/fog.wgsl", level=0.5) width=200 height=100 aria-hidden=true
      button "Hide" testId="hide" press=hide
      button "Clear" testId="clear" press=clear
      button "Show" testId="show" press=show
      text \`\${first.error}\${second.error}\` testId="error"
`;
const LENT=`
  window.made=[];window.ended=0;window.textures=0;
  const request=GPUAdapter.prototype.requestDevice,end=GPUDevice.prototype.destroy,drop=GPUTexture.prototype.destroy;
  GPUAdapter.prototype.requestDevice=async function(...args){const device=await request.apply(this,args);made.push(device);return device;};
  GPUDevice.prototype.destroy=function(){ended++;return end.call(this);};
  GPUTexture.prototype.destroy=function(){textures++;return drop.call(this);};
  window.lose=()=>end.call(made.at(-1));`;
test('the canvases of a page share a device, which outlives the first to leave and is asked for once when lost',async()=>{
  const page=await open({contract:PAIR,setup:OBSERVE+STEPPED+LENT});
  const counts=()=>page.evaluate('[made.length,ended]');
  /** One frame of `canvases` at `now` seconds. */
  const draw=async(now,canvases)=>{
    await page.until('the requested frames',`frames.length===${canvases}`);
    const before=await page.evaluate('pictures');
    await page.evaluate(`step(${now*1000})`);
    await page.until('the pictures',`pictures===${before+canvases}`);
  };
  const shows=async(id,level,time)=>near(await page.pixelsOf('#'+id+' canvas, canvas#'+id,[100,50]),[[128*level,128*level,time]],3);
  try{
    await draw(0,2);
    await shows('first',1,0);
    await shows('second',0.5,0);
    expect(await counts()).toEqual([1,0]);
    await page.until('the next frames','frames.length===2');
    await page.press('hide');
    await page.until('the memory of the closed canvas','textures===1');
    await draw(60,1);
    await shows('second',0.5,60);
    expect(await counts()).toEqual([1,0]);
    await page.press('show');
    await draw(60,2);
    expect(await counts()).toEqual([1,0]);
    const before=await page.evaluate('lose(),pictures');
    await page.until('the pictures of a second device',`step(60000),pictures>=${before+4}`);
    await shows('first',1,0);
    await shows('second',0.5,60);
    expect(await page.text('error')).toBe('');
    expect(await counts()).toEqual([2,1]);
    await page.press('clear');
    await page.until('the end of the second device','ended===2');
  }finally{await page.close();}
},30000);

// The first device is lost while it makes the first pipeline.
const LOST_IN_SETUP=`
  const make=GPUDevice.prototype.createRenderPipelineAsync;
  GPUDevice.prototype.createRenderPipelineAsync=function(...args){
    const made=make.apply(this,args);
    GPUDevice.prototype.createRenderPipelineAsync=make;
    lose();
    return made;
  };`;
test('canvases that lose their device while they set up draw with the next one',async()=>{
  const page=await open({contract:PAIR,setup:OBSERVE+LENT+LOST_IN_SETUP});
  try{
    await page.until('a picture or a reason',`pictures>3||document.querySelector('[data-testid=error]').textContent!==''`);
    expect(await page.text('error')).toBe('');
    expect(await page.evaluate('made.length')).toBe(2);
  }finally{await page.close();}
},30000);

test('a browser without WebGPU shows the background and says why',async()=>{
  const page=await open({contract:fog('level=1'),setup:`Object.defineProperty(Navigator.prototype,'gpu',{value:undefined});`});
  try{
    await page.until('the reason',`document.querySelector('[data-testid=error]').textContent!==''`);
    expect(await page.text('error')).toBe('This browser has no WebGPU');
    expect(await page.text('ready')).toBe('waiting');
    expect(await page.pixels([190,50])).toEqual([[0x12,0x34,0x56]]);
  }finally{await page.close();}
},30000);
