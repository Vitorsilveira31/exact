// LLP 1240.006 D3: what a page stores for a resource with `keep` over a `live` source, as the
// next launch shows it without a connection.
import {afterAll, beforeAll, expect, test} from 'bun:test';
import {mkdirSync, mkdtempSync, rmSync, writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
import {suiteBrowser} from '../../tools/browser/launch.mjs';
import {staticPublication} from '../serve/static-publication.mjs';
import {webPublisher} from './support/browser.mjs';

const source=`routes nav:
  home "/"
type Board = { kind: string, rows: string[]? }
source list(token: string) -> Board:
  origin serving
  url "/board"
  method "POST"
  header "Authorization" "Bearer {token}"
  body json
  readonly
  live
component App:
  state token = "" persist
  resource board = list(token) when token != "" keep
  action enter(who: string):
    token = who
  action leave:
    token = ""
    nav = reset(nav, path("home"))
  view:
    column navigationKey=\`\${top(nav).id}\`:
      button "Ann" press=enter("ann")
      button "Bo" press=enter("bo")
      button "Leave" press=leave
      text (failed(board) ? "failed" : "fine") testId="state"
      text (board.rows ?? []).join(", ") testId="rows"
`;
// The rows wait for the answer of another kept resource. The app has no routes.
const chained=token=>`type Board = { kind: string, rows: string[]? }
api work:
  origin serving
  body json${token?'\n  header "Authorization" "Bearer {token}"':''}
  source open(${token?'token: string':''}) -> Board:
    post "/open"
    readonly
  source list(${token?'token: string':''}) -> Board:
    post "/list"
    readonly
component App:${token?'\n  state token = "" persist':''}
  resource opened = work.open(${token?'token) when token != ""':')'} keep
  resource board = work.list(${token?'token':''}) when opened.kind == "Page" keep${token?'\n  action enter:\n    token = "ann"':''}
  view:
    column:${token?'\n      button "Ann" press=enter':''}
      text (failed(opened) ? "failed" : "fine") testId="state"
      text (board.rows ?? []).join(", ") testId="rows"
`;
const waiting=[],servers={};
let root,browser,offline=false,now={rows:'Oak',tag:'"1"'},closed=false;
const reply=({rows,tag,status=200,kind='Page',cache=kind==='Page'?'private, no-cache':'no-store'})=>new Response(
  JSON.stringify(kind==='Page'?{kind,rows:[rows]}:{kind}),
  {status,headers:{'Content-Type':'application/json','Cache-Control':cache,...tag&&{ETag:tag}}});
beforeAll(async()=>{
  root=mkdtempSync(join(tmpdir(),'exact-kept-live-'));
  servers.live=publish('live',source);
  servers.plain=publish('plain',chained(false));
  servers.token=publish('token',chained(true));
  servers.window=publish('window',chained(true),{web_settings:{version:1,slots:{token:{scope:'window'}}}});
  browser=await suiteBrowser();
},120000);
afterAll(async()=>{
  await browser?.close();
  for(const server of Object.values(servers))server.stop(true);
  if(root)rmSync(root,{recursive:true,force:true});
});

function publish(name,source,manifest={}){
  const app=join(root,name),out=app+'-site';
  mkdirSync(app);
  writeFileSync(join(app,'app.json'),JSON.stringify({name:'Board',app:{id:'dev.exact.board',name:'Board'},...manifest}));
  writeFileSync(join(app,'app.contract'),source);
  const built=Bun.spawnSync([webPublisher(process.env.EXACT_WEB_PUBLISHER),'--static-web','build',app,'--out',out,'--json']);
  expect(built.exitCode,built.stdout.toString().slice(0,1300)).toBe(0);
  writeFileSync(out+'.json',built.stdout);
  const serve=staticPublication(out);
  return Bun.serve({hostname:'127.0.0.1',port:0,idleTimeout:60,fetch:async request=>{
    const {pathname}=new URL(request.url);
    if(request.method!=='POST')return new Response((await serve(pathname)).found.body,
      {headers:{'Content-Type':/\.m?js$/.test(pathname)?'text/javascript':'text/html; charset=utf-8'}});
    if(pathname==='/open'&&closed)return reply({kind:'Closed',status:401});
    // An ask that the server may hold waits for the test.
    if(request.headers.get('If-None-Match')===now.tag&&request.headers.has('Prefer'))
      return new Promise(done=>waiting.push({who:request.headers.get('Authorization'),done}));
    return reply(now);
  }});
}

async function visit(body,server=servers.live){
  waiting.length=0;
  offline=closed=false;
  now={rows:'Oak',tag:'"1"'};
  const context=await browser.newContext(),errors=[];
  await context.route('**/*',route=>offline&&route.request().method()==='POST'?route.abort():route.continue());
  try{
    await body({
      async open(init){
        const page=await context.newPage();
        page.setDefaultTimeout(5000);
        page.on('pageerror',error=>errors.push(error.message));
        if(init)await page.addInitScript(init);
        await page.goto(server.url.href);
        return page;
      },
      async held(count=1){
        for(let i=0;i<1000&&waiting.length<count;i++)await Bun.sleep(5);
        expect(waiting.length,'asks that the server holds').toBe(count);
        return waiting.splice(0);
      },
      /** What a launch without a connection shows. */
      async relaunch(){
        for(const page of context.pages())await page.close();
        offline=true;
        const page=await this.open();
        await shows(page,'state','failed');
        return page.getByTestId('rows').textContent();
      },
    });
    expect(errors).toEqual([]);
  }finally{await context.close();}
}
/** How many stored answers have rows. */
const kept=page=>page.evaluate(()=>Object.entries(localStorage).filter(([key,text])=>key.startsWith('exact:kept:')&&/Oak|Pine|Fir/.test(text)).length);
const press=(page,name)=>page.getByRole('button',{name,exact:true}).click();
const shows=(page,id,text)=>page.waitForFunction(([id,text])=>document.querySelector(`[data-testid="${id}"]`)?.textContent===text,[id,text]);

test('a changed answer to a held ask is the one that the next launch shows',()=>visit(async app=>{
  const page=await app.open();
  await press(page,'Ann');
  await shows(page,'rows','Oak');
  const [ask]=await app.held();
  now={rows:'Pine',tag:'"2"'};
  ask.done(reply(now));
  await shows(page,'rows','Pine');
  expect(await app.relaunch()).toBe('Pine');
}));

test('a refusal of a held ask deletes the stored answer',()=>visit(async app=>{
  const page=await app.open();
  await press(page,'Ann');
  await shows(page,'rows','Oak');
  const [ask]=await app.held();
  now={kind:'Unavailable'};
  ask.done(reply(now));
  await shows(page,'rows','');
  expect(await app.relaunch()).toBe('');
}));

test('a held ask that gets 401 deletes the stored answer, also if the next ask gets lost',()=>visit(async app=>{
  const page=await app.open();
  await press(page,'Ann');
  await shows(page,'rows','Oak');
  const [ask]=await app.held();
  offline=true;
  ask.done(reply({kind:'Closed',status:401}));
  await page.waitForFunction(()=>performance.getEntriesByType('resource').filter(e=>e.name.endsWith('/board')).length>2);
  expect(await app.relaunch()).toBe('');
}));

test('after a reset no tab stores an answer to an ask from before it',()=>visit(async app=>{
  const first=await app.open();
  await press(first,'Ann');
  await shows(first,'rows','Oak');
  // This tab does not hear of the reset, as one that is busy at that moment.
  const second=await app.open(()=>addEventListener('storage',event=>event.stopImmediatePropagation(),true));
  await shows(second,'rows','Oak');
  const asks=await app.held(2);
  await press(first,'Leave');
  await shows(first,'rows','');
  expect(await kept(first)).toBe(0);
  now={rows:'Pine',tag:'"2"'};
  asks.forEach(ask=>ask.done(reply(now)));
  await shows(second,'rows','Pine');
  expect(await kept(first)).toBe(0);
  await press(first,'Bo');
  await shows(first,'rows','Pine');
  expect(await app.relaunch()).toBe('Pine');
}));

test('a reset reaches the other tabs although the storage is full',()=>visit(async app=>{
  const first=await app.open();
  await press(first,'Ann');
  await shows(first,'rows','Oak');
  const second=await app.open();
  await shows(second,'rows','Oak');
  await first.evaluate(()=>{
    for(let size=1<<22;size;size>>=1)
      for(let i=0;;i++)try{localStorage.setItem('fill:'+size+':'+i,'x'.repeat(size));}catch{break;}
  });
  await press(first,'Leave');
  await shows(first,'rows','');
  expect(await kept(first)).toBe(0);
  expect(await second.evaluate(()=>Object.keys(localStorage).filter(key=>key.startsWith('exact:af:')).length)).toBe(1);
}));

test('a held answer with the same rows and `no-store` deletes them, and `Unchanged` does not',()=>visit(async app=>{
  const page=await app.open();
  await press(page,'Ann');
  await shows(page,'rows','Oak');
  const [first]=await app.held();
  first.done(reply({kind:'Unchanged',tag:'"1"',cache:'private, no-cache'}));
  const [second]=await app.held();
  expect(await kept(page)).toBe(1);
  now={...now,tag:'"2"'};
  second.done(reply({...now,cache:'no-store'}));
  await app.held();
  expect(await kept(page)).toBe(0);
}));

for(const name of ['plain','token'])
  test(`a launch opens a kept resource that waits for another kept one: ${name}`,()=>visit(async app=>{
    const page=await app.open();
    if(name==='token')await press(page,'Ann');
    await shows(page,'rows','Oak');
    expect(await app.relaunch()).toBe('Oak');
  },servers[name]));

test('a 401 also deletes the rows that waited for the refused answer',()=>visit(async app=>{
  const page=await app.open();
  await press(page,'Ann');
  await shows(page,'rows','Oak');
  expect(await kept(page)).toBe(2);
  closed=true;
  await page.reload();
  await shows(page,'state','failed');
  await shows(page,'rows','');
  expect(await kept(page)).toBe(0);
},servers.token));

test('rows that were asked with a token of one tab are not stored for others',()=>visit(async app=>{
  const page=await app.open();
  await press(page,'Ann');
  await shows(page,'rows','Oak');
  expect(await kept(page)).toBe(0);
},servers.window));
