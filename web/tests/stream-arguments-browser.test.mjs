// A stream follows its arguments (LLP 1016.000 D7), reopens a dropped connection (D8) and reads
// NDJSON (D10).
import {expect, test} from 'bun:test';
import {mkdtempSync, readFileSync, rmSync, writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
import {suiteBrowser} from '../../tools/browser/launch.mjs';
import {staticPublication} from '../serve/static-publication.mjs';
import {webPublisher} from './support/browser.mjs';

const cli=webPublisher(process.env.EXACT_WEB_PUBLISHER);
async function until(predicate,description){
  for(let i=0;i<400;i++){
    if(await predicate())return;
    await Bun.sleep(10);
  }
  throw Error('No '+description);
}
const frame=value=>'data: '+JSON.stringify(value)+'\n\n';

// `extra` adds declarations beside the stream, which select another gate runtime of the page.
const roomApp=({source='',extra='',views='',context='',args='id, token',beside=''}={})=>`type Event = { text: string }
source room(id: string, token: string) -> Event:
${source||`  origin serving
  url "/rooms/{id}/events"
  header "X-Token" "{token}"`}
${extra.split('---')[0]}
component App:
  state id = "a"
  state token = "one"
  state open = true
  state log: string[] = []
  state opens = 0
  state ends = 0
${extra.split('---')[1]??''}
  resource event = room(${context?'id) with token':args+')'} when open as shape Event?
${beside}  action opened:
    opens = opens + 1
  action record:
    log = log.concat([match event { case some(e) => e.text, case none => "none" }])
  action closed:
    ends = ends + 1
  action noted:
    log = log.concat(["noted"])
  action choose(next: string):
    id = next
  action hop:
    id = "b"
    id = "a"
  action renew:
    token = "two"
  action toggle:
    open = !open
  view:
    column:
      text (match event { case some(e) => e.text, case none => "none" }) testId="event"
      text log.join(",") testId="log"
      text opens testId="opens"
      text ends testId="ends"
      text (failed(event) ? "failed" : pending(event) ? "waiting" : "ready") testId="status"
      text (current(event) ? "current" : "old") testId="current"
      button "A" press=choose("a")
      button "B" press=choose("b")
      button "Hop" press=hop
      button "Renew" press=renew
      button "Toggle" press=toggle
${views}`;

function write(root,source,manifest={}){
  writeFileSync(join(root,'app.contract'),source);
  writeFileSync(join(root,'app.json'),JSON.stringify({name:'Rooms',app:{id:'dev.exact.rooms',name:'Rooms'},
    event_streams:{event:{on_open:'opened',on_event:'record',on_end:'closed'}},...manifest}));
}

/** Publish `source`, serve it with event streams under `/rooms/`, and drive the page. */
async function rooms(source,drive,{dev=false,socket=false,script,streams,init,answers,status=()=>200,media='text/event-stream'}={}){
  const root=mkdtempSync(join(tmpdir(),'exact-rooms-')),out=join(root,'site');
  const calls=[],refused=[],errors=[];
  let browser,serve;
  const server=Bun.serve({hostname:'127.0.0.1',port:0,idleTimeout:0,
    async fetch(req,srv){
      const {pathname,searchParams}=new URL(req.url);
      if(pathname==='/more')return Response.json({items:['x'],next:null});
      if(pathname==='/picked')return Response.json('b');
      if(pathname.startsWith('/title/'))return Response.json('title '+pathname.slice(7));
      if(pathname.startsWith('/rooms/')){
        const call={room:decodeURIComponent(pathname.split('/')[2]),token:req.headers.get('x-token')??searchParams.get('token'),
          from:searchParams.get('from'),accept:req.headers.get('accept'),closed:false};
        await answers?.(refused.length+calls.length);
        const code=status(refused.length+calls.length);
        if(code!==200){refused.push(code);return new Response(null,{status:code});}
        if(socket)return srv.upgrade(req,{data:call})?undefined:new Response(null,{status:400});
        const body=new ReadableStream({start(c){call.send=text=>c.enqueue(new TextEncoder().encode(text));call.end=()=>c.close();}});
        req.signal.addEventListener('abort',()=>call.closed=true);
        if(media==='text/event-stream')call.send(': open\n\n');
        calls.push(call);
        return new Response(body,{headers:{'Content-Type':media}});
      }
      const {found}=await serve(pathname);
      if(!found)return new Response(null,{status:404});
      return new Response(found.body,{headers:{'Content-Type':pathname==='/'?'text/html':'text/javascript','Content-Security-Policy':found.policy}});
    },
    websocket:{
      open(ws){ws.data.send=text=>ws.send(text);ws.data.end=code=>ws.close(code);calls.push(ws.data);},
      message(ws,text){(ws.data.heard??=[]).push(text);},
      close(ws,code){ws.data.closed=code;},
    }});
  try{
    const origin=`ws://127.0.0.1:${server.port}`;
    write(root,source.replaceAll('ORIGIN',origin),{...streams&&{event_streams:streams},...socket&&{grants:['net.websocket '+origin]}});
    if(script)writeFileSync(join(root,'app.ts'),script);
    const built=Bun.spawnSync([cli,'--static-web','build',root,...dev||socket?['--dev']:[],'--out',out,'--json']);
    expect(built.exitCode,built.stdout.toString().slice(0,1500)).toBe(0);
    writeFileSync(out+'.json',built.stdout);
    serve=staticPublication(out);
    browser=await suiteBrowser();
    const page=await browser.newPage();
    page.on('pageerror',error=>errors.push(error.message));
    if(init)await page.addInitScript(init);
    await page.goto(server.url.href,{waitUntil:'domcontentloaded'});
    const text=id=>page.getByTestId(id).textContent();
    await drive({out,page,calls,refused,text,
      show:(id,value)=>until(async()=>await text(id)===value,id+'='+value),
      press:name=>page.getByRole('button',{name,exact:true}).click(),
      call:async n=>{await until(()=>calls.length>n,'connection '+n);return calls[n];}});
    expect(errors).toEqual([]);
  }finally{
    await browser?.close();
    server.stop(true);
    rmSync(root,{recursive:true,force:true});
  }
}

// Each entry makes the page use another way to compare arguments.
const byKey={extra:`source title(id: string) -> string:
  origin serving
  url "/title/{id}"
---  resource names = title(x) for x in ["p", "q"] as shape string`,views:'      text names.join(" ") testId="names"\n'};
const byPage={extra:`type More = { items: string[], next: string? }
source more(after: string) -> More:
  origin serving
  url "/more"
---  resource feed = more(cursor ?? "")
    pages cursor: string
    next p => p.next
    limit 2`,views:'      text feed.length testId="pages"\n'};
const both=(...parts)=>({extra:[0,1].map(i=>parts.map(p=>p.extra.split('---')[i]).join(i?'\n':'')).join('---'),
  views:parts.map(p=>p.views).join('')});
// The rows show a draft that a press leaves alone, so the page can update that text without the row.
const byRow={extra:`---  state draft = "x"
  action edit(value: string):
    draft = value`,views:`      input value=draft input=edit aria-label="Draft"
      for name in ["a", "b"] key=name:
        row:
          text draft
          Counter()
component Counter():
  state seen = 0
  action look:
    seen = seen + 1
  view:
    button seen.toString() press=look
`};
const runtimes={
  'one stream':{},
  'with a read by key':byKey,
  'with a list by page':byPage,
  'with a read by key and a list by page':both(byKey,byPage),
  'with rows that show a draft':byRow,
};
for(const [name,options] of Object.entries(runtimes))for(const dev of [false,true])
test(`a stream follows its room, ${name}, dev=${dev}`,()=>rooms(roomApp(options),async({page,call,calls,text,show,press})=>{
  const first=await call(0);
  expect(first).toMatchObject({room:'a',token:'one'});
  await show('opens','1');
  first.send(frame({text:'a1'}));
  await show('event','a1');
  await show('status','ready');
  await show('current','current');
  if(options.views?.includes('names'))await show('names','title p title q');
  // The reader yields after 32 events, so the rest of this chunk is in its buffer at the press.
  await page.evaluate(()=>{
    const schedule=window.setTimeout.bind(window);
    window.setTimeout=(run,ms,...rest)=>ms===0?(window.resumeReader=run,0):schedule(run,ms,...rest);
  });
  first.send(Array.from({length:40},(_,i)=>frame({text:'n'+i})).join(''));
  await until(()=>page.evaluate(()=>!!window.resumeReader),'a full batch');
  const before=await text('log');
  await press('B');
  // One turn shows the new room without a value, before its server has answered.
  expect([await text('event'),await text('status'),await text('current')]).toEqual(['none','waiting','old']);
  await page.evaluate(()=>window.resumeReader());
  const second=await call(1);
  expect(second.room).toBe('b');
  await until(()=>first.closed,'the first room to close');
  await show('opens','2');
  expect(await text('status')).toBe('waiting');
  second.send(frame({text:'b1'}));
  await show('event','b1');
  await show('status','ready');
  expect(await text('log')).toBe(before+',b1');
  expect(await text('ends')).toBe('0');
  await press('Toggle');
  await until(()=>second.closed,'the gate to close');
  await press('A');
  expect(calls.length).toBe(2);
  await press('Toggle');
  expect([await text('event'),await text('status')]).toEqual(['none','waiting']);
  const third=await call(2);
  expect(third.room).toBe('a');
  third.end();
  await show('ends','1');
  await show('status','ready');
  // A room that ended opens again when the arguments change.
  await press('Renew');
  expect(await call(3)).toMatchObject({room:'a',token:'two'});
  expect(calls.length).toBe(4);
},{dev}),30000);

for(const [args,follows] of [['id, token',true],['"a", "one"',false]])
test('only a stream whose arguments can change has the script for it, follows='+follows,()=>rooms(roomApp({...byKey,args}),async({out,call,show,press})=>{
  const files=[...new Bun.Glob('**/*.{html,js,mjs}').scanSync(out)].map(f=>readFileSync(join(out,f),'utf8'));
  expect(files.some(text=>text.includes('streamsMoved('))).toBe(follows);
  const first=await call(0);
  first.send(frame({text:'a1'}));
  await show('event','a1');
  await show('current','current');
  await show('names','title p title q');
  await press('Toggle');
  await until(()=>first.closed,'the stream to close');
  await show('current','old');
  await press('Toggle');
  const second=await call(1);
  expect(second).toMatchObject({room:'a',token:'one'});
  second.send(frame({text:'a2'}));
  await show('event','a2');
  await show('current','current');
}),30000);

for(const [name,options] of [['on its own',{}],['with rows that show a draft',byRow]])
test('a stream does not start from the event of another one, '+name,()=>rooms(roomApp({...options,
  beside:'  resource other = room("b", token) as shape Event?\n'}),async({page,calls,text,show,press})=>{
  const call=async(room,n)=>{
    await until(()=>calls.filter(c=>c.room===room).length>n,room+' connection '+n);
    return calls.filter(c=>c.room===room)[n];
  };
  (await call('b',0)).send(frame({text:'b1'}));
  (await call('a',0)).send(frame({text:'a1'}));
  await show('event','a1');
  await until(async()=>(await text('log')).includes('noted'),'the event of the other stream');
  await press('B');
  await until(async()=>await text('event')!=='a1','the switch');
  expect([await text('event'),await text('status'),await text('current')]).toEqual(['none','waiting','old']);
  (await call('b',1)).send(frame({text:'b2'}));
  await show('event','b2');
  await show('current','current');
},{streams:{event:{on_event:'record'},other:{on_event:'noted'}}}),30000);

test('a quick switch there and back leaves one connection',()=>rooms(roomApp(),async({page,call,calls,text,show,press})=>{
  const first=await call(0);
  first.send(frame({text:'a1'}));
  await show('event','a1');
  await page.evaluate(()=>{for(const name of ['B','A'])
    [...document.querySelectorAll('button')].find(b=>b.textContent===name).click();});
  await until(()=>first.closed&&calls.at(-1)!==first&&calls.at(-1).room==='a','the last room');
  const last=calls.at(-1);
  await show('status','waiting');
  expect([await text('event'),await text('current')]).toEqual(['none','old']);
  last.send(frame({text:'a2'}));
  await show('log','a1,a2');
  await until(()=>calls.filter(c=>!c.closed).length===1,'one connection');
  expect(last.closed).toBe(false);
  // A turn that ends with the same arguments keeps the connection and the value.
  const count=calls.length;
  await press('Hop');
  last.send(frame({text:'a3'}));
  await show('log','a1,a2,a3');
  expect(calls.length).toBe(count);
  expect(await text('ends')).toBe('0');
}),30000);

test('a change after `with` opens a new connection and keeps the event',()=>rooms(roomApp({context:true}),async({call,text,show,press})=>{
  const first=await call(0);
  first.send(frame({text:'a1'}));
  await show('event','a1');
  await press('Renew');
  expect([await text('event'),await text('status'),await text('current')]).toEqual(['a1','waiting','current']);
  const second=await call(1);
  expect(second).toMatchObject({room:'a',token:'two'});
  await until(()=>first.closed,'the first connection to close');
  second.send(frame({text:'a2'}));
  await show('log','a1,a2');
  await press('B');
  expect(await text('event')).toBe('none');
  expect((await call(2)).room).toBe('b');
}),30000);

for(const context of [false,true])
test('an argument that leaves the request the same still opens a new connection, with='+context,()=>rooms(roomApp({context,source:`  origin serving
  url "/rooms/{id}/events"`}),async({call,calls,text,show,press})=>{
  const first=await call(0);
  first.send(frame({text:'a1'}));
  await show('event','a1');
  await press('Renew');
  expect([await text('event'),await text('status')]).toEqual([context?'a1':'none','waiting']);
  const second=await call(1);
  await until(()=>first.closed,'the first connection to close');
  second.send(frame({text:'a2'}));
  await show('log','a1,a2');
  expect(calls.length).toBe(2);
}),30000);

for(const beside of [null,both(byKey,byPage)])
test('a WebSocket follows its room, and a send goes to the open one, beside='+!!beside,()=>rooms(roomApp({
  source:'  url "ORIGIN/rooms/{id}/socket?token={token}"',
  ...both({extra:`source say(text: string) -> bool:
  socket room
  body json
---  mutation said as shape bool queue
  action speak:
    send said = say(id)`,views:'      button "Speak" press=speak\n'},...beside?[beside]:[]),
}),async({call,calls,text,show,press})=>{
  const first=await call(0);
  first.send('{"text":"a1"}');
  await show('event','a1');
  await press('B');
  expect([await text('event'),await text('status')]).toEqual(['none','waiting']);
  const second=await call(1);
  await until(()=>first.closed===1000,'a clean close');
  first.send('{"text":"late"}');
  await show('opens','2');
  await press('Speak');
  await until(()=>second.heard?.length===1,'a message');
  expect(JSON.parse(second.heard[0])).toEqual({text:'b'});
  expect(first.heard).toBeUndefined();
  second.send('{"text":"b1"}');
  await show('log','a1,b1');
  expect(calls.length).toBe(2);
},{socket:true}),30000);

test('a stream follows a room that another resource names',()=>rooms(roomApp({extra:`source picked() -> string:
  origin serving
  url "/picked"
---  resource chosen = picked() as shape string else empty()`}).replace('room(id, token)','room(chosen, "one")')
.replace('text opens testId','text chosen testId="chosen"\n      text opens testId'),async({call,calls,text,show})=>{
  await show('chosen','b');
  await until(()=>calls.at(-1)?.room==='b','the named room');
  await until(()=>calls.filter(c=>!c.closed).length===1,'one connection');
  (await call(calls.length-1)).send(frame({text:'b1'}));
  await show('event','b1');
  expect(await text('log')).toBe('b1');
}),30000);

for(const context of [false,true])
test('a change that also moves an app.ts read asks both, with='+context,()=>rooms(roomApp({context,
  extra:'---  resource detail = describe(id) as shape string',views:'      text detail testId="detail"\n'}),
async({call,show,press})=>{
  await call(0);
  await show('detail','room a');
  await press('B');
  expect((await call(1)).room).toBe('b');
  await show('detail','room b');
},{script:'export async function describe(id: string) { return "room " + id }'}),30000);

test('`pointer` picks the value out of each event, and an app can wait longer before each retry',()=>rooms(roomApp({
  source:`  origin serving
  url "/rooms/{id}/events"
  header "X-Token" "{token}"
  pointer "/data/message"`,
}).replace('  action closed:\n    ends = ends + 1\n',`  state tries = 0
  state down = false
  action closed:
    ends = ends + 1
    down = true
  action again:
    tries = tries + 1
    down = false
    refresh event
  task retry when down key=tries:
    after(min(30000, 50 * pow(2, tries)), again)
`),async({call,text,show})=>{
  const first=await call(0);
  first.send(frame({data:{message:{text:'a1'}},id:7}));
  await show('event','a1');
  first.send(frame({type:'typing'}));
  await show('status','failed');
  await show('ends','1');
  expect(await text('event')).toBe('a1');
  const second=await call(1);
  expect(second.room).toBe('a');
  second.end();
  const third=await call(2);
  third.send(frame({data:{message:{text:'a2'}}}));
  await show('log','a1,a2');
  await show('status','ready');
}),30000);

// Record each wait of a second or more, except the idle deadline, and let it pass quickly. While
// `heldWait` is set, a wait lasts until the test passes it or the page clears it.
const quickWaits=()=>{
  window.waits=[];
  const schedule=window.setTimeout.bind(window),clear=window.clearTimeout.bind(window);
  window.clearTimeout=id=>{if(window.held&&id===window.held.id)window.held.cleared=true;clear(id);};
  window.setTimeout=(run,ms,...rest)=>{
    if(!(ms>=1000)||ms===60000)return schedule(run,ms,...rest);
    window.waits.push(ms);
    if(!window.heldWait)return schedule(run,20);
    window.held={id:schedule(()=>{},1e8),run};
    return window.held.id;
  };
};
const again={streams:{event:{on_open:'opened',on_event:'record',on_end:'closed',idle_ms:60000,reconnect:true}},init:quickWaits};

for(const socket of [false,true])for(const [name,options] of [['one stream',{}],['with a read by key',byKey]])
test(`a dropped connection opens again after a growing delay, ${name}, socket=${socket}`,()=>rooms(roomApp({...options,
  ...socket&&{source:'  url "ORIGIN/rooms/{id}/socket?token={token}"'}}),async({page,call,calls,text,show,press})=>{
  const send=(c,value)=>c.send(socket?JSON.stringify(value):frame(value));
  const waits=()=>page.evaluate(()=>window.waits);
  const first=await call(0);
  send(first,{text:'a1'});
  await show('event','a1');
  await page.evaluate(()=>window.heldWait=true);
  first.end(1012);
  await show('status','waiting');
  await until(()=>page.evaluate(()=>!!window.held),'the first wait');
  // The value stays, and the request is still the one that the page asked.
  expect([await text('event'),await text('current'),await text('opens')]).toEqual(['a1','current','1']);
  expect(calls.length).toBe(1);
  await page.evaluate(()=>{window.heldWait=false;window.held.run();});
  for(let n=1;n<7;n++)(await call(n)).end(1000);
  const last=await call(7);
  expect(await waits()).toEqual([1000,2000,4000,8000,16000,30000,30000]);
  await show('opens','8');
  send(last,{text:'a2'});
  await show('log','a1,a2');
  await show('status','ready');
  last.end(1000);
  const next=await call(8);
  expect((await waits()).at(-1)).toBe(1000);
  expect(await text('ends')).toBe('0');
  // Another room does not wait, and the earlier one stays closed.
  await page.evaluate(()=>{window.held=null;window.heldWait=true;});
  next.end(1000);
  await until(()=>page.evaluate(()=>!!window.held),'a wait to retire');
  await press('B');
  expect((await call(9)).room).toBe('b');
  expect(await page.evaluate(()=>window.held.cleared)).toBe(true);
  send(calls[9],{text:'b1'});
  await show('log','a1,a2,b1');
  expect(calls.length).toBe(10);
  // A message that the app cannot read ends the stream.
  send(calls[9],{text:1});
  await show('status','failed');
  await show('ends','1');
  await until(()=>calls[9].closed,'the last connection to close');
  expect(calls.length).toBe(10);
},{...again,socket}),30000);

test('each new WebSocket gets the opening message, and a send between two of them fails',()=>rooms(roomApp({
  source:'  url "ORIGIN/rooms/{id}/socket?token={token}"',
  extra:`source say(text: string) -> bool:
  socket room
  body json
---  mutation said as shape bool queue
    on failed(e):
      log = log.concat([e.message])
  action speak:
    send said = say("now")`,views:'      button "Speak" press=speak\n',
}).replace('    opens = opens + 1\n','    opens = opens + 1\n    send said = say("hello")\n'),async({page,call,press,show})=>{
  const heard=async(c,n)=>{await until(()=>c.heard?.length===n,'message '+n);return JSON.parse(c.heard[n-1]).text;};
  const first=await call(0);
  expect(await heard(first,1)).toBe('hello');
  await page.evaluate(()=>window.heldWait=true);
  first.end(1012);
  await until(()=>page.evaluate(()=>!!window.held),'a wait');
  await press('Speak');
  await show('log','InvalidStateError');
  await page.evaluate(()=>window.held.run());
  const second=await call(1);
  expect(await heard(second,1)).toBe('hello');
  await press('Speak');
  expect(await heard(second,2)).toBe('now');
  expect(first.heard.length).toBe(1);
},{...again,socket:true}),30000);

test('a silent connection is replaced, and a closed gate ends the wait',()=>rooms(roomApp(),async({page,call,calls,press,show})=>{
  const first=await call(0);
  await until(()=>first.closed,'the silent connection to close');
  await call(1);
  await page.evaluate(()=>{window.heldWait=true;});
  await until(()=>page.evaluate(()=>!!window.held),'a wait');
  const count=calls.length;
  await press('Toggle');
  await show('status','ready');
  expect(await page.evaluate(()=>window.held.cleared)).toBe(true);
  await press('Toggle');
  await call(count);
  expect(calls.filter(c=>!c.closed).length).toBe(1);
  await show('ends','0');
},{...again,streams:{event:{...again.streams.event,idle_ms:300}}}),30000);

for(const socket of [false,true])
test('a connection that lasted 30 seconds starts the delay again, socket='+socket,()=>{
  let asked=-1,answer;
  const answers=n=>new Promise(resolve=>{asked=n;answer=resolve;});
  return rooms(roomApp(socket?{source:'  url "ORIGIN/rooms/{id}/socket?token={token}"'}:{}),async({page,call,show})=>{
    const pass=ms=>page.evaluate(ms=>{window.now+=ms;},ms);
    const lasts=async(n,ms)=>{
      await until(()=>asked===n,'request '+n);
      // The time that the server takes to answer does not count.
      await pass(30000);
      answer();
      const c=await call(n);
      await show('opens',String(n+1));
      await pass(ms);
      c.end(1012);
    };
    for(const [n,ms] of [0,29999,30000,29999].entries())await lasts(n,ms);
    await until(()=>asked===4,'the last request');
    answer();
    expect(await page.evaluate(()=>window.waits)).toEqual([1000,2000,1000,2000]);
  },{...again,socket,answers,init:`(${quickWaits})();window.now=0;performance.now=()=>window.now;`});
},30000);

for(const socket of [false,true])
test('a development page keeps the last status of a stream and not its reader, socket='+socket,()=>rooms(
  roomApp(socket?{source:'  url "ORIGIN/rooms/{id}/socket?token={token}"'}:{}),async({page,call,show,press})=>{
  const status=n=>page.evaluate(n=>document.body.exact.status(n),n);
  const first=await call(0);
  await show('opens','1');
  expect(await status(0)).toBe('Pending');
  await press('Toggle');
  await until(()=>first.closed,'the gate to close');
  expect(await status(0)).toBe('Cancelled');
  await press('Toggle');
  const second=await call(1);
  await show('opens','2');
  second.end(1000);
  await show('ends','1');
  expect([await status(0),await status(1)]).toEqual(['Cancelled','Consumed']);
},{dev:true,socket}),30000);

for(const socket of [false,true])
test('a server that answers late and refuses is asked less and less often, socket='+socket,()=>rooms(roomApp(
  socket?{source:'  url "ORIGIN/rooms/{id}/socket?token={token}"'}:{}),async({page,call,refused})=>{
  await call(0);
  expect(refused).toEqual([503,503,503]);
  expect(await page.evaluate(()=>window.waits)).toEqual([1000,2000,4000]);
},{...again,socket,status:n=>n<3?503:200,
  // Every reading of the clock is 30 seconds after the one before.
  init:`(${quickWaits})();let now=performance.now();performance.now=()=>now+=30000;`}),30000);

for(const dev of [false,true])
test('a page that refuses to wait ends the stream, dev='+dev,()=>rooms(roomApp({
  extra:'---  derive share = 10 / (pending(event) && current(event) ? 0 : 1)',views:'      text share testId="share"\n',
}),async({page,call,calls,text,show})=>{
  const first=await call(0);
  first.send(frame({text:'a1'}));
  await show('event','a1');
  await page.evaluate(()=>window.heldWait=true);
  first.end();
  await show('status','failed');
  expect([await text('event'),await text('ends')]).toEqual(['a1','1']);
  expect(await page.evaluate(()=>window.held.cleared)).toBe(true);
  expect(calls.length).toBe(1);
},{...again,dev}),30000);

test('a busy server is asked again, and a missing address is not',()=>rooms(roomApp(),async({page,refused,calls,show,text})=>{
  await show('ends','1');
  expect(await text('status')).toBe('failed');
  expect([refused,calls.length]).toEqual([[503,429,404],0]);
  expect(await page.evaluate(()=>window.waits)).toEqual([1000,2000]);
},{...again,status:n=>[503,429,404][n]??200}),30000);

test('only a page whose stream reconnects or reads NDJSON has the script for it',()=>rooms(roomApp(),async({out,call,show,calls})=>{
  const files=[...new Bun.Glob('**/*.{html,js,mjs}').scanSync(out)].map(f=>readFileSync(join(out,f),'utf8'));
  expect(files.some(text=>text.includes('reopen('))).toBe(false);
  expect(files.some(text=>text.includes('ndjson'))).toBe(false);
  (await call(0)).end();
  await show('ends','1');
  expect(calls.length).toBe(1);
}),30000);

// The first record has no number, and a run resumes after the last number that arrived.
const runApp=`type Ev = { type: string, text: string? }
type Line = { n: number?, ev: Ev?, end: string? }
source events(run: string, from: number, token: string) -> Line:
  origin serving
  url "/rooms/{run}/events?from={from}"
  header "X-Token" "{token}"
  header "Accept" "application/x-ndjson"
component App:
  state run = "a"
  state from = 1
  state next = 1
  state open = true
  state down = false
  state tries = 0
  state reply = ""
  resource line = events(run) with from, "one" when open && !down as shape Line?
  action record:
    tries = 0
    match line:
      case some(l):
        reply = reply + (match l.ev { case some(e) => \`[\${e.type}]\${e.text ?? ""}\`, case none => "" })
        next = match l.n { case some(n) => n + 1, case none => next }
        open = l.end == none
      case none:
        reply = "none"
  action closed:
    down = true
  action again:
    tries = tries + 1
    from = next
    down = false
  task retry when down key=tries:
    after(min(1000, 100 * pow(2, tries)), again)
  action choose(id: string):
    run = id
    from = 1
    next = 1
    reply = ""
  view:
    column:
      text reply testId="reply"
      text (open ? "open" : "over") testId="open"
      button "B" press=choose("b")
`;
const lines=(...values)=>values.map(value=>JSON.stringify(value)+'\n').join('');
for(const dev of [false,true])
test('a run in NDJSON loses no record and resumes after the last one, dev='+dev,()=>rooms(runApp,async({call,calls,show,press})=>{
  const first=await call(0);
  expect(first).toMatchObject({room:'a',from:'1',token:'one',accept:'application/x-ndjson'});
  first.send(lines({ev:{type:'meta'}},{n:1,ev:{type:'text',text:'Hel'}},{n:2,ev:{type:'text',text:'lo'}})+'\r\n{"n":3,"ev":{"type":"te');
  await show('reply','[meta][text]Hel[text]lo');
  first.end();
  const second=await call(1);
  expect(second).toMatchObject({room:'a',from:'3'});
  second.send(lines({n:3,ev:{type:'text',text:'!'}}));
  await show('reply','[meta][text]Hel[text]lo[text]!');
  await press('B');
  const other=await call(2);
  await until(()=>second.closed,'the first run to close');
  expect(other).toMatchObject({room:'b',from:'1'});
  other.send(lines({n:1,ev:{type:'text',text:'b'}},{n:2,end:'complete'},{n:3,ev:{type:'text',text:'late'}}));
  await show('open','over');
  await show('reply','[text]b');
  await until(()=>other.closed,'the finished run to close');
  expect(calls.length).toBe(3);
},{dev,media:'application/x-ndjson',streams:{line:{on_event:'record',on_end:'closed'}}}),30000);

test('a cut line fails the stream',()=>rooms(roomApp({source:`  origin serving
  url "/rooms/{id}/events"
  header "Accept" "application/x-ndjson"`}),async({call,show,text})=>{
  const first=await call(0);
  first.send(lines({text:'a1'})+'{"text":"a2"}');
  first.end();
  await show('status','failed');
  expect([await text('log'),await text('ends')]).toEqual(['a1','1']);
},{media:'application/x-ndjson'}),30000);

test('publication refuses a stream that keeps, pages or repeats, and says why',()=>{
  const root=mkdtempSync(join(tmpdir(),'exact-rooms-refused-'));
  const app=resource=>`source room(id: string) -> string:
  origin serving
  url "/rooms/{id}/events"
component App:
  state seen = 0
${resource}
  action record:
    seen = seen + 1
  view:
    text seen
`;
  try{
    for(const [resource,why] of [
      ['  resource event = room("a") keep','Remove `keep` from event'],
      ['  resource event = room(cursor ?? "a")\n    pages cursor: string\n    next p => some(p)\n    limit 2','one reply per page'],
      ['  resource event = room(x) for x in ["a", "b"] as shape string','allows six'],
      ['  resource event = room("a")',null],
    ]){
      write(root,app(resource),{event_streams:{event:{on_event:'record'}}});
      const checked=Bun.spawnSync([cli,'check','web','--json'],{cwd:root});
      const errors=JSON.parse(checked.stdout).findings.filter(f=>f.severity==='error').map(f=>f.message);
      if(why===null)expect(errors).toEqual([]);
      else expect(errors.join('\n')).toContain(why);
    }
  }finally{rmSync(root,{recursive:true,force:true});}
},30000);
