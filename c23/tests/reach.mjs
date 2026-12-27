// The two paging traces in web/tests/reach-browser.test.mjs and
// web/tests/support/reach.rs. Feed the original app local replies only.
import assert from 'node:assert/strict';
import {execFileSync} from 'node:child_process';
import {readFileSync} from 'node:fs';
import {chromium} from 'playwright-core';

execFileSync('make',['-s','web','APP=../apps/web-fixture/reach/app.contract'],{stdio:'inherit'});
const html=readFileSync('build/web/index.html');
const browser=await chromium.launch({executablePath:process.env.CHROMIUM_PATH});
async function trace(failedPage) {
  const page=await browser.newPage({serviceWorkers:'block'});
  const errors=[];
  page.on('pageerror',error=>errors.push(String(error)));
  page.setDefaultTimeout(5000);
  await page.route('**/*',route=>route.request().url()==='https://exact.test/' ?
    route.fulfill({contentType:'text/html',body:html}) : route.abort());
  await page.addInitScript(()=>{
    window.calls=[];
    window.fetch=(url,{headers,method})=>new Promise(resolve=>{
      window.calls.push({url:String(url),accept:new Headers(headers).get('accept'),method,resolve});
    });
  });
  const list=page.getByTestId('pages'), state=page.getByTestId('state');
  let requests=0;
  async function check(expected) {
    await page.evaluate(()=>new Promise(done=>requestAnimationFrame(()=>
      requestAnimationFrame(()=>requestAnimationFrame(done)))));
    assert.equal(await state.textContent(),expected);
  }
  async function reply(count,expected,status=200) {
    const rows=Array.from({length:count},(_,i)=>({id:String(i),title:'Row '+i,final:count===60}));
    await page.waitForFunction(n=>window.calls.length>=n,++requests);
    await page.evaluate(([number,rows,status])=>{
      window.calls[number-1].resolve(Response.json(rows,{status}));
    },[requests,rows,status]);
    await check(expected);
  }
  async function scroll(offset,expected) {
    await list.evaluate((el,y)=>{el.scrollTop=y;el.dispatchEvent(new Event('scroll'));},offset);
    await check(expected);
    assert.equal(await list.evaluate(el=>el.scrollTop),offset);
  }
  await page.goto('https://exact.test/');
  await check('0|true|false|0');
  await reply(20,'20|false|false|0');
  await scroll(460,'20|false|false|0');
  await scroll(461,'20|true|false|1');
  if(failedPage) {
    await scroll(462,'20|true|false|1');
    await reply(0,'20|false|true|1',500);
    await scroll(0,'20|false|true|1');
    await scroll(461,'20|true|false|2');
    await reply(20,'20|false|false|2');
    await scroll(462,'20|false|false|2');
    await scroll(0,'20|false|false|2');
    await scroll(461,'20|true|false|3');
  }
  const n=failedPage ? 3 : 1;
  await reply(40,'40|false|false|'+n);
  await scroll(1261,'40|true|false|'+(n+1));
  await reply(60,'60|false|false|'+(n+1));
  await scroll(2061,'60|false|false|'+(n+2));
  await scroll(2062,'60|false|false|'+(n+2));
  await scroll(0,'60|false|false|'+(n+2));
  await scroll(2061,'60|false|false|'+(n+3));
  assert.equal(await page.getByTestId('row-59').textContent(),'Row 59');
  assert(await list.locator('[data-testid^="row-"]').count()<=10);
  assert.deepEqual(await page.evaluate(()=>window.calls.map(c=>[c.method,c.url,c.accept])),
    Array(failedPage ? 5 : 3).fill(['GET','https://paging.example/rows','application/json']));
  assert.deepEqual(errors,[]);
  await page.close();
}
try {
  await trace(false);
  await trace(true);
  console.log('reach HTTP paging and retry passed');
} finally {
  await browser.close();
}
