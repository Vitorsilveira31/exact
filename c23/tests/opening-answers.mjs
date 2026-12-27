import assert from 'node:assert/strict';
import {execFileSync} from 'node:child_process';
import {mkdtempSync,readFileSync,rmSync,writeFileSync} from 'node:fs';
import {createServer} from 'node:http';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
import {openingAnswers,openingRequests} from '../../web/serve/opening-answers.mjs';

async function listen(server) {
  await new Promise((resolve,reject)=>server.once('error',reject).listen(0,'127.0.0.1',resolve));
  return 'http://127.0.0.1:'+server.address().port;
}
const opening=body=>body.toString().match(/<script data-exact-route-requests>([^]*?)<\/script>/)[1];
const addresses=(script,url)=>openingRequests(script,new URL(url)).map(r=>r.url).sort();

async function exercise(get,page,body) {
  const api='https://answers.example';
  assert.deepEqual(addresses(opening(body),page.url()),[api+'/greeting']);
  assert.deepEqual(addresses(opening(body),page.url()+'items/7'),[api+'/greeting',api+'/item/7']);

  // As in web/tests/opening-answers-browser.test.mjs, compile a copy
  // pointing at the local reply server. No external requests are made.
  const fixture='../web/tests/opening-answers/app.contract';
  const dir=mkdtempSync(join(tmpdir(),'exact-opening-'));
  const reads=[];
  let version=1;
  const backend=createServer((request,response)=>{
    reads.push((request.headers['sec-fetch-mode']?'browser':'server')+request.url);
    response.writeHead(200,{'content-type':'application/json','access-control-allow-origin':'*'});
    response.end(JSON.stringify({value:decodeURIComponent(request.url.slice(1))+'#'+version}));
  });
  const site=createServer();
  try {
    const service=await listen(backend);
    const entry=join(dir,'app.contract');
    writeFileSync(entry,readFileSync(fixture,'utf8').replaceAll(api,service));
    execFileSync('make',['-s','web','APP='+entry],{stdio:'inherit'});
    const html=readFileSync('build/web/index.html');
    assert.deepEqual(addresses(opening(html),'https://public.invalid/items/7'),[]);
    const origin=await listen(site),answers=openingAnswers(origin);
    site.on('request',async(request,response)=>{
      const result=await answers(request,{body:html});
      response.writeHead(200,{'content-type':'text/html','cache-control':'no-store'});
      response.end(result?.body??html);
    });
    for (const local of [origin,service])
      await page.route(local+'/**',route=>route.continue());
    const read=(id,value)=>page.waitForFunction(([id,value])=>
      document.querySelector('[data-testid="'+id+'"]')?.textContent===value,[id,value]);
    await page.goto(origin+'/items/7');
    await read('greeting','greeting#1');
    await read('item','item/7#1');
    assert.deepEqual(reads.sort(),['server/greeting','server/item/7']);
    assert.equal(await page.evaluate(()=>document.documentElement.childNodes.length),2);
    version++;
    await get('home').click();
    await page.waitForURL(origin+'/');
    await get('open').click();
    await read('item','item/7#2');
    assert.deepEqual(reads.slice(2),['browser/item/7']);
    await get('count').click();
    await read('count','1');
    const id='--><script>"&\u2028';
    await page.goto(origin+'/items/'+encodeURIComponent(id));
    await read('item','item/'+id+'#2');
    assert.deepEqual(reads.slice(3).sort(),['server/greeting','server/item/'+encodeURIComponent(id)]);
    await page.goto(origin+'/');
    await read('greeting','greeting#2');
    version++;
    await page.reload();
    await read('greeting','greeting#3');
    assert.deepEqual(reads.slice(-3),['server/greeting','server/greeting','browser/greeting']);
  } finally {
    for (const server of [site,backend]) {server.closeAllConnections(); server.close();}
    rmSync(dir,{recursive:true,force:true});
    execFileSync('make',['-s','web','APP='+fixture],{stdio:'inherit'});
  }
}

export async function openingViews(check) {
  await check('opening-answers/app',exercise,'web/tests',null,null,async(page,snapshot)=>{
    for (const name of ['count','open','home']) {
      await page.getByTestId(name).click();
      await page.mouse.move(-1,-1);
      await snapshot(name);
    }
  });
}
