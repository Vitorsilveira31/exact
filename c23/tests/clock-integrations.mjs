import assert from 'node:assert/strict';
import {execFileSync} from 'node:child_process';
import {copyFileSync,mkdtempSync,readFileSync,rmSync,writeFileSync} from 'node:fs';
import {join} from 'node:path';
import {tmpdir} from 'node:os';
import {chromium} from 'playwright-core';
import {bootWeb} from '../web/boot.mjs';
import {binding} from '../web/props.js';
import {mockReports} from '../web/test-sentry.mjs';

const source='../apps/sentry';
const dir=mkdtempSync(join(tmpdir(),'exact-clock-'));
function build(contract) {
  const app=join(dir,'app.contract');
  writeFileSync(app,contract);
  execFileSync('make',['-s','web','APP='+app],{stdio:'inherit'});
  const bytes=readFileSync('build/app.wasm');
  const html=readFileSync('build/web/index.html','utf8');
  const imports=WebAssembly.Module.imports(new WebAssembly.Module(bytes));
  const ex=bootWeb(bytes);
  const {read}=binding(ex);
  ex.ex_init();
  const ids=Array.from({length:ex.ex_count()},(_,i)=>read(ex.ex_id(i)));
  return {html,imports,ex,text:id=>read(ex.ex_text(ids.indexOf(id)))};
}

const browser=await chromium.launch({executablePath:process.env.CHROMIUM_PATH});
async function check(html,test) {
  const page=await browser.newPage({timezoneId:'America/New_York'});
  const errors=[];
  page.on('pageerror',error=>errors.push(error));
  page.setDefaultTimeout(6000);
  const mock=await mockReports(page,'c23');
  const app='http://127.0.0.1:48761/';
  await page.route('**/*',route=>{
    const href=route.request().url();
    if (href===app) return route.fulfill({contentType:'text/html',body:html});
    if (mock.matches(new URL(href))) return mock.request(route);
    return route.abort();
  });
  try {
    await page.goto(app);
    await test(page,id=>page.getByTestId(id),mock);
    assert.deepEqual(errors,[]);
  } finally {await page.close();}
}

async function boot() {
  const none=build('component App:\n  view:\n    text "Hello"\n');
  assert.deepEqual(none.imports,[]);
  assert.doesNotMatch(none.html,/\$utcOffsetAt|watchWallTime/);
}

async function literal() {
  const lookup=`component App:
  state n = 0
  action advance:
    n = n + 1
  view:
    column:
      text \`\${utcOffsetAt(n, "+05:00") ?? 1}\` testId="offset"
      button "Advance" press=advance
`;
  const app=build(lookup);
  assert.equal(app.text('offset'),'1');
  assert.deepEqual(app.imports,[]);
  assert.doesNotMatch(app.html,/\$utcOffsetAt/);
  const valid=build(lookup.replace('+05:00','america/new_york'));
  assert.equal(valid.text('offset'),'-300');
  assert.deepEqual(valid.imports.map(i=>i.name),['utcOffsetAt']);
  // Load the trusted helper from the module location, independent of cwd.
  execFileSync(process.execPath,['-e',`
    const {bootWeb}=await import('./c23/web/boot.mjs');
    const {readFileSync}=await import('node:fs');
    bootWeb(readFileSync('c23/build/app.wasm')).ex_init();
  `],{cwd:'..'});
}

async function dynamic() {
  const app=build(`component App:
  state flip = false
  action change:
    flip = !flip
  view:
    column:
      text \`\${utcOffsetAt(0, flip ? "america/new_york" : "+05:00") ?? 1} \${utcOffsetAt(0, flip ? "UTC" : "SystemV/EST5") ?? 1}\` testId="offset"
      button "Flip" press=change
`);
  assert.deepEqual(app.imports.map(i=>i.name),['utcOffsetAt']);
  assert.equal(app.text('offset'),'1 1');
  await check(app.html,async(page,get)=>{
    assert.equal(await get('offset').textContent(),'1 1');
    await page.getByRole('button').click();
    assert.equal(await get('offset').textContent(),'-300 0');
  });
}

async function reports() {
  copyFileSync(source+'/app.json',join(dir,'app.json'));
  const contract=readFileSync(source+'/app.contract','utf8');
  assert.equal(build(contract).ex.ex_wall,undefined);
  const app=build(contract.replace('epochAtZero: number,','epochAtZero: number,\n  timeZone: string,')
    .replace('      text "Sentry Local"', '      text clock.timeZone testId="zone"\n      text `\${clock.epochAtZero}` testId="epoch"\n      text "Sentry Local"'));
  assert.deepEqual(app.imports,[]);
  await check(app.html,async(page,get,mock)=>{
    await mock.received(0);
    assert.equal(await get('zone').textContent(),'America/New_York');
    assert.equal(await get('epoch').textContent(),String(await page.evaluate(()=>Math.floor(performance.timeOrigin))));
  });
}

try {
  for (const test of [boot,literal,dynamic,reports]) {
    await test();
    console.log('PASS clock',test.name);
  }
} finally {
  await browser.close();
  rmSync(dir,{recursive:true,force:true});
}
