// Read both examples from the publisher's parameterized test. Mixed
// windows catch a wrong app key, reset generation or refresh schedule.
import assert from 'node:assert/strict';
import {execFileSync} from 'node:child_process';
import {readFileSync,writeFileSync,mkdirSync} from 'node:fs';
import {checkWeb} from './contract-reference.mjs';
import {contractPixels} from './contract-pixels.mjs';

const source=readFileSync('../web/tests/sign-out-windows-browser.test.mjs','utf8');
const template=source.split('name, `')[1].split("`, '/', async page")[0];
const local=source.split("'reset-refused', '', '")[1].split("', ''")[0];
const [,types,remote,out]=source.match(/'reset-session', `([^`]+)`, `([^`]+)`, '([^']+)'/);
function contract(server) {
  return template.replace('${types}',server?types:'')
    .replace('${declarations}',server?remote:local).replace('${signOut}',server?out:'')
    .replaceAll('\\n','\n').replaceAll('\\`','`').replaceAll('\\${','${');
}
function publish(server) {
  const dir='build/window-input/'+(server?'reset-session':'reset-refused');
  mkdirSync(dir,{recursive:true});
  const path=dir+'/app.contract';
  writeFileSync(path,contract(server));
  function build(id) {
    writeFileSync(dir+'/app.json',JSON.stringify({app:{id,name:'Fixture'}}));
    execFileSync('make',['-s','web','APP='+path],{stdio:'inherit'});
    return readFileSync('build/web/index.html');
  }
  const c=build('dev.exact.fixture');
  const other=!server && build('dev.exact.unrelated');
  const rust=checkWeb(process.env.RUST_EXACT,path,true);
  assert(rust.accepted);
  return {c,other,rust};
}

function trace(page) {
  return page.evaluate(()=>{
    const {router,authGen}=navigation.currentEntry.getState();
    return {path:location.pathname,router,authGen,length:history.length,sent:window.sent};
  });
}

async function compare(peers,label) {
  const [a,b]=await Promise.all(peers.map(trace));
  assert.deepEqual(a,b);
  assert.equal(a.sent.length,0);
  const [expected,actual]=await Promise.all(peers.map(p=>p.screenshot({animations:'disabled'})));
  assert(actual.equals(expected),'peer pixels at '+label);
  return a;
}

async function run(ctx,{c,other,rust},sender,server,held) {
  ctx.setDefaultTimeout(6000);
  const errors=[];
  ctx.on('page',page=>page.on('pageerror',error=>errors.push(error)));
  await ctx.addInitScript(()=>{
    const {postMessage}=BroadcastChannel.prototype;
    window.sent=[];
    BroadcastChannel.prototype.postMessage=function (message) {
      if (this.name.startsWith('exact:af:')) window.sent.push([this.name,message]);
      return postMessage.call(this,message);
    };
  });
  const pages=[],requests=[];
  const account=server && sender===c;
  let signedIn=true;
  for (const body of [sender,rust.html,c,other].filter(Boolean)) {
    const page=await ctx.newPage();
    const index=pages.length;
    pages.push(page);
    await page.route('**/*',async route=>{
      const request=route.request(),url=new URL(request.url());
      if (server && url.origin==='https://session.invalid') {
        requests.push([index,request.method(),url.pathname]);
        if (url.pathname==='/out') {
          await held.promise;
          signedIn=false;
        }
        return route.fulfill({json:{signedIn},headers:{'access-control-allow-origin':'*'}});
      }
      if (url.origin!=='https://views.invalid') return route.abort();
      if (url.pathname==='/' || url.pathname==='/account')
        return route.fulfill({contentType:'text/html',body});
      const asset=rust.assets.get(url.pathname);
      return asset ? route.fulfill(asset) : route.abort();
    });
    const detail=account && index>0;
    await page.goto('https://views.invalid/'+(detail?'account':''));
    await page.getByRole('heading',{name:detail?'account':'home'}).waitFor();
    await page.getByText('Allowed '+server,{exact:true}).waitFor();
    await page.evaluate(()=>document.fonts.ready);
    await page.mouse.move(-1,-1);
  }
  const first=pages[0], peers=pages.slice(1,3);
  const initial=await compare(peers,'startup');
  const isolated=other && await trace(pages[3]);
  // Refused history writes must retire the attempted reset before a POST
  // or a signal to another window can escape the rejected turn.
  const before=await trace(first);
  await first.evaluate(()=>{
    const {pushState,replaceState}=history;
    history.pushState=history.replaceState=()=>{throw new DOMException('refused','SecurityError');};
    window.restore=()=>Object.assign(history,{pushState,replaceState});
  });
  await first.getByRole('button',{name:'Sign out'}).press('Enter');
  await first.evaluate(()=>window.restore());
  assert.deepEqual(await trace(first),before);
  await first.getByRole('heading',{name:'home'}).waitFor();
  assert.equal(requests.length,server?3:0);
  for (let i=1;i<=(server?1:2);++i) {
    const prior=await trace(first);
    await first.getByRole('button',{name:'Sign out'}).click();
    await first.waitForFunction(n=>window.sent.length>=n,i);
    const sent=await trace(first);
    assert.equal(sent.sent.length,i);
    assert.equal(sent.length,prior.length);
    assert.equal(sent.path,'/login');
    assert.equal(sent.sent.at(-1)[1].u,'/login');
    assert.equal(sent.sent.at(-1)[1].g,sent.authGen);
    assert(Number(sent.authGen)>Number(prior.authGen));
    for (const page of peers) {
      await page.getByRole('heading',{name:'login'}).waitFor();
      await page.waitForFunction(g=>navigation.currentEntry.getState()?.authGen===g,sent.authGen);
      if (!account) await page.waitForFunction(()=>document.activeElement.matches('body>div[tabindex="-1"]'));
      else assert.equal(await page.evaluate(()=>document.activeElement.localName),'body');
    }
    const after=await compare(peers,'reset '+i);
    assert.deepEqual(after.router,sent.router);
    assert.equal(after.length,initial.length+Number(account));
    assert.equal(after.path,'/login');
    assert(after.router.tabs.every(([,stack])=>stack.every(([id])=>id>=prior.router.next)));
    if (other) assert.deepEqual(await trace(pages[3]),isolated);
    if (server) {
      assert.equal(sent.sent[0][1].w,true);
      const reads=pages.map((_,index)=>[index,'GET','/now']);
      assert.deepEqual(requests,[...reads,[0,'POST','/out']]);
      for (const page of pages) await page.getByText('Allowed true').waitFor();
      held.resolve();
      for (const page of pages) await page.getByText('Allowed false').waitFor();
      assert.deepEqual(requests.slice(4).sort(),reads);
      assert.deepEqual(await compare(peers,'revalidated'),after);
      const done=(await trace(first)).sent.at(-1)[1];
      assert.equal(done.done,sent.authGen);
      assert.equal(done.w,false);
    }
  }
  if (errors.length) throw errors[0];
  console.log('PASS',sender===c?'C23':'Rust','sender, both peers, history,',
    server?'POST before revalidation':'repeated reset and isolated app');
}

const pixels=await contractPixels();
try {
  for (const server of [false,true]) {
    const sites=publish(server);
    for (const sender of [sites.rust.html,sites.c]) {
      const ctx=await pixels.browser.newContext({viewport:{width:390,height:810},reducedMotion:'reduce'});
      const held=Promise.withResolvers();
      try {await run(ctx,sites,sender,server,held);}
      finally {held.resolve();await ctx.close();}
    }
  }
} finally {await pixels.close();}
