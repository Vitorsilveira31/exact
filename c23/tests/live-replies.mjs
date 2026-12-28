// Run the original event-stream example over an actual chunked HTTP reply.
import assert from 'node:assert/strict';
import {execFileSync} from 'node:child_process';
import {mkdtempSync,rmSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join,resolve} from 'node:path';
import {chromium} from 'playwright-core';
import {publishedWeb} from './contract-reference.mjs';
import {streamEnd} from './stream-end.mjs';

const original=resolve('../web/tests/fixtures/live-replies');
const tmp=mkdtempSync(join(tmpdir(),'exact-stream-'));
const compare=process.argv.includes('--compare');
const browser=await chromium.launch({executablePath:process.env.CHROMIUM_PATH,args:['--disable-partial-raster']});
const expected=new Map();
const frame=(text,snapshot=false)=>'data: '+JSON.stringify({text,snapshot})+'\r\n\r\n';
async function run(output,reference) {
  const {html,assets}=publishedWeb(output);
  const calls=[],errors=[];
  const server=Bun.serve({hostname:'127.0.0.1',port:0,fetch(req){
    const path=new URL(req.url).pathname;
    if (path==='/') return new Response(html,{headers:{'Content-Type':'text/html; charset=utf-8'}});
    if (assets.has(path)) {
      const asset=assets.get(path);
      return new Response(asset.body,{headers:{'Content-Type':asset.contentType}});
    }
    if (path!=='/changes') return new Response(null,{status:404});
    let channel;
    const body=new ReadableStream({start(c){ channel=c; }});
    const call={signal:req.signal,accept:req.headers.get('accept'),close:()=>channel.close(),
      bytes:value=>channel.enqueue(value),
      send:value=>channel.enqueue(new TextEncoder().encode(value))};
    call.send(': heartbeat\n\n');
    calls.push(call);
    return new Response(body,{headers:{'Content-Type':'text/event-stream; charset=utf-8'}});
  }});
  const page=await browser.newPage({viewport:{width:390,height:810}});
  page.setDefaultTimeout(8500);
  page.on('pageerror',e=>errors.push(e.message));
  const show=(id,value)=>page.waitForFunction(([id,v])=>
    document.querySelector('[data-testid="'+id+'"]')?.textContent===v,[id,value]);
  const click=name=>page.getByRole('button',{name,exact:true}).click();
  const check=async name=>{
    if (!compare) return;
    // The history can shrink while the mouse remains over a moving control.
    // Compare a stationary pointer outside the document or on the same button.
    if (name==='hover') await page.getByRole('button',{name:'Reconnect'}).hover();
    else await page.mouse.move(-1,-1);
    const png=await page.screenshot({animations:'disabled',caret:'hide'});
    if (reference) expected.set(name,png);
    else assert.ok(expected.get(name)?.equals(png),name+' image differs');
  };
  try {
    await page.goto(server.url.href,{waitUntil:'domcontentloaded'});
    await show('opens','1');
    await show('status','waiting');
    assert.equal(calls[0].accept,'text/event-stream');
    await check('waiting');
    calls[0].send(frame('first',true)+frame('**second**'));
    await show('history','first, **second**');
    await show('selected','second');
    await show('status','ready');
    await check('second');
    calls[0].send(frame('pause')+frame('late'));
    await show('history','first, **second**, pause');
    await click('Follow');
    await show('opens','2');
    assert.ok(calls[0].signal.aborted);
    calls[1].send(frame('new',true)+'data: {}\n\n'+frame('late'));
    await show('status','failed');
    await show('history','new');
    await show('ends','1');
    await check('invalid');
    await click('Reconnect');
    await show('opens','3');
    calls[2].send(frame('[link](https://example.org)'));
    await show('selected','[link](https://example.org)');
    calls[2].send(frame('**formatted again**'));
    await show('selected','formatted again');
    calls[2].send(frame('![inert](image.png)')+'data: partial');
    calls[2].close();
    await show('ends','2');
    await show('selected','![inert](image.png)');
    assert.equal(await page.locator('a,img').count(),0);
    await check('closed');
    await click('Reconnect');
    await show('opens','4');
    calls[3].send(':'+'x'.repeat(65536));
    await show('status','failed');
    await show('ends','3');
    await click('Reconnect');
    await show('opens','5');
    await click('Reconnect');
    await show('opens','6');
    assert.ok(calls[4].signal.aborted);
    calls[5].send(Array.from({length:40},(_,i)=>frame(String(i))).join(''));
    await show('history','32, 33, 34, 35, 36, 37, 38, 39');
    await show('status','ready');
    await check('batch');
    await check('hover');
    // The fixture declares a three-second deadline between chunks.
    await show('status','failed');
    await show('ends','4');
    assert.equal(calls.length,6);
    await click('Reconnect');
    await show('opens','7');
    const split='\uFEFF: beat\revent: change\r\ndata: {"snapshot":true,\ndata: "text":"old"}\r\r'+
      'data:{"snapshot":false,"text":"**café ☕**"}\r\n\r\n';
    for (const byte of new TextEncoder().encode(split)) calls[6].bytes(Uint8Array.of(byte));
    await show('history','old, **café ☕**');
    await show('selected','café ☕');
    await check('split');
    // Overlong single lines, links and raw tags retain the literal text.
    for (const [value,shown=value] of [['**'+'é'.repeat(8200)+'**'],['**x** '.repeat(514),'x '.repeat(514)],
                                      ['**literal** [x](https://example.org)'],['<i>inert</i>']]) {
      calls[6].send(frame(value,true));
      await show('history',value);
      await show('selected',shown);
    }
    assert.equal(await page.locator('i,a,img').count(),0);
    calls[6].bytes(Uint8Array.of(100,97,116,97,58,255,10,10));
    await show('status','failed');
    await show('selected','<i>inert</i>');
    await check('utf8');
    assert.deepEqual(errors,[]);
    console.log('PASS',reference?'Rust':'C23','live replies, refresh, errors, inert Markdown and burst');
  } catch (e) {
    console.error({errors,calls:calls.length,text:(await page.locator('body').innerText()).slice(0,240)});
    throw e;
  } finally {
    await page.close();
    server.stop(true);
  }
}
try {
  if (compare) {
    const out=join(tmp,'site');
    execFileSync(process.env.RUST_EXACT||'exact',['--static-web','build',original,'--out',out],{stdio:'inherit'});
    await run(out,true);
  }
  execFileSync('make',['-s','web','APP='+original+'/app.contract'],{stdio:'inherit'});
  await run('build/web',false);
  if (compare) console.log('PASS live reply PNGs',expected.size);
  await streamEnd(browser,tmp);
} finally {
  await browser.close();
  rmSync(tmp,{recursive:true,force:true});
}
