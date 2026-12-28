// LLP 1162.003: a source that answers an `Image`. The app of `pictures/` shows twelve of a long
// list of pictures at a time, and a large one above them.
import {afterAll, beforeAll, expect, test} from 'bun:test';
import {cpSync, mkdtempSync, readFileSync, rmSync, writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
import {suiteBrowser} from '../../tools/browser/launch.mjs';
import {staticPublication} from '../serve/static-publication.mjs';
import {webPublisher} from './support/browser.mjs';

const fixture=join(import.meta.dir,'pictures');
const png=readFileSync(join(fixture,'assets/thumb.png'));
const cors={'Access-Control-Allow-Origin':'*','Access-Control-Allow-Headers':'Authorization'};
const picture={headers:{...cors,'Content-Type':'image/png'},body:png};
let browser,root,url;
const servers=[];

/** Publish the app in `dir`, serve it, and give its address, page and recorded policy. */
function site(name,dir){
  const out=join(root,name);
  const built=Bun.spawnSync([webPublisher(process.env.EXACT_WEB_PUBLISHER),'--static-web','build',dir,'--out',out,'--json']);
  expect(built.exitCode,built.stdout.toString().slice(0,1300)).toBe(0);
  writeFileSync(out+'.json',built.stdout);
  const policy=JSON.parse(built.stdout).result.head_policies?.['index.html'];
  const serve=staticPublication(out);
  const server=Bun.serve({hostname:'127.0.0.1',port:0,fetch:async request=>{
    const {pathname}=new URL(request.url),{found}=await serve(pathname);
    const type=pathname.endsWith('.js')?'text/javascript':'text/html; charset=utf-8';
    const headers={'Content-Type':type,...(found.policy&&{'Content-Security-Policy':found.policy})};
    return new Response(found.body,{headers});
  }});
  servers.push(server);
  return {url:server.url.href,html:readFileSync(join(out,'index.html'),'utf8'),policy};
}

beforeAll(async()=>{
  root=mkdtempSync(join(tmpdir(),'exact-pictures-'));
  // The first publication can compile the publisher.
  ({url}=site('site',fixture));
  browser=await suiteBrowser(process.env.EXACT_WINDOW_BROWSER||'chromium');
},600000);
afterAll(async()=>{
  await browser?.close();
  for(const server of servers)server.stop(true);
  if(root)rmSync(root,{recursive:true,force:true});
});

/** Publish a copy of the fixture that `edit` changes. */
function variant(name,edit){
  const dir=join(root,name+'-app');
  cpSync(fixture,dir,{recursive:true});
  for(const [file,change] of Object.entries(edit))writeFileSync(join(dir,file),change(readFileSync(join(dir,file),'utf8')));
  return site(name,dir);
}

/** Run `body` on a page whose photo server replies what `reply(id, token)` gives. */
async function visit(reply,body,address=url){
  const page=await browser.newPage(),errors=[],asked=[];
  page.on('pageerror',error=>errors.push(error.message));
  await page.addInitScript(()=>{
    globalThis.live=new Set();
    globalThis.made=0;
    const {createObjectURL,revokeObjectURL}=URL;
    URL.createObjectURL=blob=>{const src=createObjectURL.call(URL,blob);made++;live.add(src);return src;};
    URL.revokeObjectURL=src=>{live.delete(src);revokeObjectURL.call(URL,src);};
    // While `holding`, a picture that has loaded waits in `held` for the test.
    globalThis.held=[];
    const {Image}=globalThis;
    globalThis.Image=function(){
      const image=new Image;
      if(globalThis.holding)Object.defineProperty(image,'onload',{set:done=>image.addEventListener('load',()=>held.push(done))});
      return image;
    };
  });
  await page.route(/photos\.example/,route=>{
    const request=route.request();
    if(request.method()==='OPTIONS')return route.fulfill({status:204,headers:cors});
    const id=Number(request.url().split('/').at(-2)),token=request.headers().authorization;
    asked.push([id,token]);
    return route.fulfill(reply(id,token));
  });
  try{
    await page.goto(address,{waitUntil:'domcontentloaded'});
    await body(page,asked);
    expect(errors).toEqual([]);
  }finally{await page.close();}
}
const live=page=>page.evaluate(()=>live.size);
const shown=(page,id)=>page.waitForFunction(id=>{
  const image=document.querySelector(`[data-testid="${id}"]`),img=image?.matches('img')?image:image?.querySelector('img');
  return img?.src.startsWith('blob:')&&img.naturalWidth===16;
},id,{timeout:10000});
const reads=(page,id,text)=>page.waitForFunction(([id,text])=>document.querySelector(`[data-testid="${id}"]`)?.textContent===text,[id,text],{timeout:10000});

test('the request has the header and the page shows the picture',()=>visit(()=>picture,async(page,asked)=>{
  await shown(page,'large');
  for(let i=0;i<12;i++)await shown(page,`picture-${i}`);
  await reads(page,'size-11','11: 16');
  expect(asked.length).toBe(13);
  expect(asked.every(([,token])=>token==='Bearer one')).toBe(true);
  expect(await live(page)).toBe(13);
  await page.getByTestId('close').click();
  await page.waitForFunction(()=>live.size===12);
}),60000);

test('a picture that loads after its item has left is let go at once',()=>visit(()=>picture,async page=>{
  await shown(page,'picture-11');
  await shown(page,'large');
  await page.evaluate(()=>{globalThis.holding=true;});
  await page.getByTestId('next').click();
  await page.waitForFunction(()=>held.length===4);
  await page.getByTestId('leave').click();
  await page.waitForFunction(()=>live.size===4);
  await page.evaluate(()=>{for(const done of held)done();});
  await page.waitForFunction(()=>live.size===0,null,{timeout:5000});
}),60000);

test('200 pictures passed by leave the addresses of 12',()=>visit(()=>picture,async(page,asked)=>{
  for(let top=0;top<=188;top+=4){
    if(top)await page.getByTestId('next').click();
    await reads(page,'size-11',`${top+11}: 16`);
    expect(await live(page)).toBeLessThanOrEqual(13);
  }
  await shown(page,'picture-11');
  expect(asked.length).toBe(201);
  expect(new Set(asked.map(([id])=>id)).size).toBe(201);
  expect(await page.evaluate(()=>made)).toBe(201);
  expect(await live(page)).toBe(13);
}),120000);

test('a refused token fails, a new token shows the pictures, and leaving removes them',()=>visit(
  (id,token)=>token==='Bearer two'?picture:{status:401,headers:cors,body:'{}'},
  async(page,asked)=>{
    await page.waitForFunction(()=>document.querySelector('[data-testid="failure"]').textContent.includes('401'));
    expect(await live(page)).toBe(0);
    await page.getByTestId('renew').click();
    await shown(page,'large');
    await shown(page,'picture-11');
    await reads(page,'failure','');
    expect(asked.length).toBe(26);
    await page.getByTestId('leave').click();
    await page.waitForFunction(()=>live.size===0);
    expect(await page.getByTestId('large').count()+await page.getByTestId('picture-0').count()).toBe(0);
  }),60000);

for(const [name,reply,failure] of [
  ['HTML',{headers:{...cors,'Content-Type':'text/html'},body:'<html>Sign in</html>'},'error: the reply is no picture'],
  ['HTML that says it is a PNG',{headers:picture.headers,body:'<html>Sign in</html>'},'error: the reply is no picture'],
  ['SVG, which can run a script',{headers:{...cors,'Content-Type':'image/svg+xml'},body:'<svg xmlns="http://www.w3.org/2000/svg" width="16" height="16"/>'},'error: the reply is no picture'],
  ['more than 16 MiB',{headers:picture.headers,body:Buffer.concat([png,Buffer.alloc(16777217-png.length)])},'refused: the picture is larger than 16 MiB'],
])test(`a reply of ${name} fails the resource`,()=>visit(id=>id===1000?reply:picture,async page=>{
  await reads(page,'failure',failure);
  await shown(page,'picture-11');
  expect(await page.getByTestId('large').count()).toBe(0);
  expect(await live(page)).toBe(12);
}),60000);

test('a page of a route asks once for each picture',async()=>{
  // The launch script of a view this large has the transport of every request, and asks for `about`.
  const routed=variant('routed',{'app.contract':text=>`routes nav
  tab home "/"
  tab other "/other"

type Album = { name: string }

source album(id: number) -> Album
  url "http://photos.example/api/{id}/album"

`+text.replace('  view\n    column\n',`  resource about = album(2000)
  view
    column
      text about.name testId="about"
`)+'      text "row"\n'.repeat(1200)});
  expect(routed.html).toContain('data-exact-route-requests');
  const album={headers:{...cors,'Content-Type':'application/json'},body:'{"name":"Lakes"}'};
  await visit(id=>id===2000?album:picture,async(page,asked)=>{
    await shown(page,'large');
    for(let i=0;i<12;i++)await shown(page,`picture-${i}`);
    await reads(page,'about','Lakes');
    expect(asked.length).toBe(14);
    expect(await live(page)).toBe(13);
  },routed.url);
},60000);

test('a policy that names image origins takes `blob:` only for a source that answers an `Image`',async()=>{
  const named=text=>JSON.stringify({...JSON.parse(text),host:{web:{csp:{'img-src':['https://images.example']}}}});
  const pictures=variant('policy',{'app.json':named});
  expect(pictures.policy).toEndWith("; img-src 'self' data: https://images.example blob:");
  await visit(()=>picture,page=>shown(page,'picture-11'),pictures.url);
  // An app's own type of that name is JSON.
  const own=text=>'type Image = { src: string, width: number, height: number }\n'+text;
  const {html,policy}=variant('json',{'app.json':named,'app.contract':own});
  expect(policy).toEndWith("; img-src 'self' data: https://images.example");
  expect(html).not.toContain('blob:');
  expect(html).not.toContain('createObjectURL');
},60000);
