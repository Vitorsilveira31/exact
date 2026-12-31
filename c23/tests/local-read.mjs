// Same guard, latest-read and refresh sequence as web/tests/local-read-browser.test.mjs.
import assert from 'node:assert/strict';
import {execFileSync,spawnSync} from 'node:child_process';
import {cpSync,mkdirSync,mkdtempSync,readFileSync,rmSync,writeFileSync} from 'node:fs';
import {join,resolve} from 'node:path';
import {tmpdir} from 'node:os';
import {chromium} from 'playwright-core';
import {publishedWeb} from './contract-reference.mjs';

const original='../web/tests/fixtures/local-read';
const compare=process.argv.includes('--compare');
const tmp=mkdtempSync(join(tmpdir(),'exact-local-'));
const browser=await chromium.launch({executablePath:process.env.CHROMIUM_PATH,args:['--disable-partial-raster']});
const publish=dir=>{
  execFileSync('make',['-s','web','APP='+dir+'/app.contract'],{stdio:'inherit'});
  return readFileSync('build/web/index.html');
};
async function run(body,path,test,assets=new Map()) {
  const url='https://views.invalid'+path;
  const page=await browser.newPage({viewport:{width:390,height:810},reducedMotion:'reduce'});
  page.setDefaultTimeout(6000);
  const errors=[];
  page.on('pageerror',e=>errors.push(e.message));
  await page.route('**/*',route=>{
    if (route.request().url()===url) return route.fulfill({contentType:'text/html',body});
    const target=new URL(route.request().url());
    const asset=target.origin==='https://views.invalid' && assets.get(target.pathname);
    if (asset) return route.fulfill(asset);
    errors.push(route.request().url());
    return route.abort();
  });
  try {
    await page.goto(url);
    await test(page);
    assert.deepEqual(errors,[]);
  } finally { await page.close(); }
}

try {
  cpSync(original,tmp,{recursive:true});
  const app=join(tmp,'app.contract');
  const manifest=join(tmp,'app.json');
  const api=join(tmp,'modules/cards/module.contract');
  const code=join(tmp,'modules/cards/web/index.mjs');
  writeFileSync(api,'module:\n  read label(key: string, price: number, active: boolean) -> string\n');
  writeFileSync(code,'export const label=({key,price,active})=>JSON.stringify([key,price+1,!active]);\n');
  writeFileSync(app,'use label as formatLabel from "local/cards"\n'+
    'component App:\n  resource title = formatLabel(key="x+y&=é", price=4, active=false) as shape string\n'+
    '  view:\n    text title testId="title"\n');
  await run(publish(tmp),'/',async page=>{
    await page.getByText('["x+y&=é",5,true]',{exact:true}).waitFor();
  });
  function refuse() {
    const r=spawnSync('build/contract',['--web',app],{encoding:'utf8'});
    assert.equal(r.status,1,r.stderr);
    assert.match(r.stderr,/app\.contract:\d+:/);
  }
  writeFileSync(api,'module:\n  read missing() -> boolean\n');
  refuse();
  writeFileSync(api,'module:\n  read label(key: string, price: number, active: boolean) -> number\n');
  refuse();
  writeFileSync(api,'module:\n  read label(key: string, price: number, active: boolean) -> string\n');
  writeFileSync(manifest,'{}');
  refuse();
  console.log('PASS local read package, alias, types and escape handling');

  const desk=mkdtempSync(join(tmp,'desk-'));
  writeFileSync(join(desk,'app.json'),JSON.stringify({
    packages:['local/diagnostics','local/labels','local/item-entry'],
  }));
  writeFileSync(join(desk,'app.contract'),`use item-label from "local/labels"
use item-entry from "local/item-entry"
component Desk:
  resource host = readHost() as shape string
  state label = ""
  action submit(value: string):
    label = value
  view:
    column:
      if !pending(host) && !failed(host):
        text host
      item-label(code="BOOK", width=118, height=118)
      item-entry(prompt="Reference", entered=submit, height=48)
      text label
`);
  function localModule(name,body) {
    const dir=join(desk,'modules',name,'web');
    mkdirSync(dir,{recursive:true});
    writeFileSync(join(dir,'index.mjs'),body);
  }
  localModule('diagnostics','export async function processIdentity() {return "Custom host"}');
  for (const [name,tag] of [['labels','item-label'],['item-entry','item-entry']]) {
    localModule(name,`export const roster={'${tag}':{view:class {
      constructor({element}) {element.textContent='Custom ${tag}'}
      setProps() {}
      destroy() {}
    }}};`);
  }
  await run(publish(desk),'/',async page=>{
    for (const name of ['host','item-label','item-entry'])
      await page.getByText('Custom '+name,{exact:true}).waitFor();
  });

  const c=publish(original);
  const frames=new Map();
  if (compare) {
    const dir=join(tmp,'cards');
    cpSync(original,dir,{recursive:true});
    const out=join(tmp,'site');
    execFileSync(process.env.RUST_EXACT || 'exact',['--static-web','build',resolve(dir),'--out',out],
      {stdio:'inherit'});
    const ref=publishedWeb(out);
    ref.cards=readFileSync(join(out,'cards/index.html'));
    await exercise(ref);
  }
  await exercise();
  if (compare) assert.equal(frames.size,16);
  async function exercise(ref) {
    for (const path of ['/','/cards']) for (const allowed of [false,true])
      await run(ref ? (path==='/'?ref.html:ref.cards) : c,path,async page=>{
        const frame=async label=>{
          if (!compare) return;
          const key=[path,allowed,label].join(' ');
          const image=await page.screenshot({animations:'disabled',caret:'hide'});
          if (ref) frames.set(key,image);
          else assert.ok(frames.get(key)?.equals(image),'Different image at '+key);
        };
        const asks=names=>page.waitForFunction(wanted=>
          JSON.stringify(window.replies?.map(([name])=>name))===JSON.stringify(wanted),names);
        const answer=(i,value)=>page.evaluate(async ([i,v])=>{
          window.replies[i][1](v);
          await new Promise(done=>requestAnimationFrame(()=>requestAnimationFrame(done)));
        },[i,value]);
        const shows=(id,value)=>page.getByTestId(id).and(page.getByText(value,{exact:true})).waitFor();
        await asks(['signedIn','red']);
        await shows('screen',path==='/'?'Home':'Waiting');
        await frame('initial');
        if (path==='/') {
          await page.getByRole('link',{name:'Cards'}).click();
          await shows('screen','Waiting');
          await frame('click');
        }
        await answer(0,allowed);
        await shows('screen',allowed?'Cards':'Home');
        assert.equal(new URL(page.url()).pathname,allowed?'/cards':'/');
        await frame('answer');
        if (!allowed) {
          await page.waitForFunction(()=>document.activeElement===document.body);
          return;
        }
        await page.getByText('Blue',{exact:true}).click();
        await page.getByText('Green',{exact:true}).click();
        await asks(['signedIn','red','blue','green']);
        await answer(3,'green card');
        await shows('page','green card');
        await answer(2,'blue card');
        await answer(1,'red card');
        await shows('page','green card');
        await frame('late');
        await page.getByText('Refresh',{exact:true}).click();
        await asks(['signedIn','red','blue','green','green']);
        await answer(4,'new green card');
        await shows('page','new green card');
        await shows('screen','Cards');
        await frame('refresh');
        if (path!=='/') return;
        const visit=()=>page.evaluate(()=>navigation.currentEntry.getState().router.stack.at(-1)[0]);
        const focused=(role,name)=>page.getByRole(role,{name,exact:true}).and(page.locator(':focus')).waitFor();
        const cards=await visit();
        assert.ok(Number.isInteger(cards));
        await page.goBack();
        await shows('screen','Home');
        await focused('link','Cards');
        assert.equal(new URL(page.url()).pathname,'/');
        assert.notEqual(await visit(),cards);
        await frame('back');
        await page.goForward();
        await shows('screen','Cards');
        await focused('button','Refresh');
        assert.equal(new URL(page.url()).pathname,'/cards');
        assert.equal(await visit(),cards);
        await shows('page','new green card');
        await asks(['signedIn','red','blue','green','green']);
        await frame('forward');
      },ref?.assets);
  }
  if (compare) console.log('PASS local read PNGs',frames.size);
  console.log('PASS local read guard, out-of-order answers, refresh and history focus');
} finally {
  await browser.close();
  rmSync(tmp,{recursive:true,force:true});
}
