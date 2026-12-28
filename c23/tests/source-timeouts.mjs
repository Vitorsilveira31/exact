// Replay engine/core-engine/src/timeout_tests.rs and the same two phases
// as web/tests/timeouts-browser.test.mjs. Keep the original HTTPS endpoints.
// Only the browser's fetch is replaced. No request reaches the network.
import assert from 'node:assert/strict';
import {execFileSync} from 'node:child_process';
import {readFileSync,copyFileSync,mkdirSync,writeFileSync} from 'node:fs';
import {chromium} from 'playwright-core';
import {checkWeb} from './contract-reference.mjs';

const source='../engine/core-engine/tests/timeouts/';
const {cases}=JSON.parse(readFileSync(source+'cases.json'));
const dir='build/source-limits',app=dir+'/app.contract';
mkdirSync(dir,{recursive:true});
writeFileSync(dir+'/app.json',JSON.stringify({app:{name:'Fixture',id:'dev.exact.fixture'}}));
const browser=await chromium.launch({executablePath:process.env.CHROMIUM_PATH});
const flags=new Set(process.argv.slice(2));
const url='https://views.invalid/';

function transport(begun) {
  const original=window.fetch.bind(window);
  window.asked=[];
  window.fetch=(input,init)=>{
    const dest=new URL(input.url || input,location);
    if (dest.hostname!=='items.example') return original(input,init);
    const signal=init?.signal ?? input.signal;
    let start,fail,stream;
    const answer=new Promise((resolve,reject)=>{start=resolve;fail=reject});
    if (begun) start(new Response(new ReadableStream({start(controller) {
      stream=controller;
      controller.enqueue(new Uint8Array([32]));
    }})));
    function stop(reason) {
      if (stream) stream.error(reason);
      else fail(reason);
    }
    const call={path:dest.pathname+dest.search,ended:false,reply(kind,body) {
      if (call.ended) return;
      call.ended=true;
      if (kind==='offline') stop(new TypeError('Failed to fetch'));
      else if (stream) {
        stream.enqueue(new TextEncoder().encode(JSON.stringify(body)));
        stream.close();
      } else start(Response.json(body));
    }};
    signal.addEventListener('abort',()=>{
      if (!call.ended) {call.ended=true;stop(signal.reason)}
    },{once:true});
    window.asked.push(call);
    return answer;
  };
}
async function replay({html,assets},steps,begun) {
  const page=await browser.newPage(), errors=[];
  page.on('pageerror',error=>errors.push(error.message));
  page.setDefaultTimeout(2200);
  let read=0;
  async function settle() {
    await page.evaluate(async()=>{
      for(let i=0;i<3;i++) await new Promise(done=>{
        const {port1,port2}=new MessageChannel();
        port1.onmessage=()=>{port1.close();port2.close();done()};
        port2.postMessage(0);
      });
    });
    assert.deepEqual(errors,[]);
  }
  try {
    await page.clock.install({time:0});
    // Leave the browser time to finish installing the clock on a busy
    // machine. The fixture only starts after we have frozen this origin.
    await page.clock.pauseAt(300000);
    await page.addInitScript(transport,begun);
    await page.route('**/*',route=>{
      const target=new URL(route.request().url());
      if(target.href===url) return route.fulfill({contentType:'text/html',body:html});
      const asset=target.origin===new URL(url).origin && assets?.get(target.pathname);
      return asset ? route.fulfill(asset) : route.abort();
    });
    await page.goto(url);
    await settle();
    for (const [step,[verb,...args]] of steps.entries()) {
      const [a,b]=args;
      try {
        if (verb==='press') await page.getByTestId(a).click();
        else if (verb==='wait') await page.clock.runFor(a);
        else if (verb==='wake') await page.clock.fastForward(a);
        else if (verb==='asks') {
          const got=await page.evaluate(first=>window.asked.slice(first).map(call=>call.path),read);
          assert.deepEqual(got,args);
          read+=got.length;
        } else if (verb==='sees') {
          for (const [id,text] of Object.entries(a)) assert.equal(await page.getByTestId(id).textContent(),text,id);
        } else if (['late','answer','offline'].includes(verb)) {
          const before=verb==='late' && await page.locator('body').innerText();
          await page.evaluate(([kind,index,value])=>window.asked[index].reply(kind,value),[verb,a,b]);
          await settle();
          if (verb==='late') assert.equal(await page.locator('body').innerText(),before);
        } else throw Error('Unknown step '+verb);
        await settle();
      } catch (error) {
        throw Error([step,verb,JSON.stringify(args),error.message,error.actual,error.expected].join(' '));
      }
    }
  } finally {await page.close();}
}
let ok=0,failed=0;
try {
  for(const file of ['routed.contract','app.contract']) {
    const routed=file==='routed.contract';
    if (flags.has('--routed')&&!routed || flags.has('--app')&&routed) continue;
    const targets=[];
    if (process.env.RUST_EXACT) targets.push(['Rust',checkWeb(process.env.RUST_EXACT,source+file,true)]);
    if (!flags.has('--rust-only')) {
      copyFileSync(source+file,app);
      execFileSync('make',['-s','web','APP='+app],{stdio:'inherit'});
      targets.push(['C23',{html:readFileSync('build/web/index.html')}]);
    }
    for(const [name,steps] of Object.entries(cases)) {
      if (routed&&!name.includes('`with`')) continue;
      for (const [target,pub] of targets) for(const body of [false,true]) {
        try {
          await replay(pub,steps,body);
          ++ok;
        } catch(error) {
          console.error('Failed',file,target,body?'body':'headers',name,error.message);
          ++failed;
        }
      }
    }
    console.log(file,ok,'passed so far,',failed,'failed');
  }
} finally {await browser.close();}
if (!ok || failed) process.exitCode=1;
