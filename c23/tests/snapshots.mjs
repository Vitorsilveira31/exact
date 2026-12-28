// The Web fixture's offline release and its live counterpart have different
// sources. Keep the URL and row checks independent of any external server.
import assert from 'node:assert/strict';
import {execFileSync} from 'node:child_process';
import {copyFileSync,mkdtempSync,readFileSync,rmSync,writeFileSync} from 'node:fs';
import {join} from 'node:path';
import {tmpdir} from 'node:os';
import {chromium} from 'playwright-core';

const dir='../apps/web-fixture/products/';
const app=JSON.parse(readFileSync(dir+'app.json'));
const rows=JSON.parse(readFileSync(dir+'products.json'));
const paths=['/',...app.web.url_states];
const build=source=>execFileSync('make',['-s','web','APP='+source+'app.contract'],{stdio:'pipe'});
build(dir);
const routes=JSON.parse(readFileSync('build/web/routes.json'));
assert.deepEqual(Object.keys(routes).sort(),[...paths].sort());
if (process.argv[2]) for (const file of ['routes.json',...Object.values(routes)]) {
  assert.equal(readFileSync('build/web/'+file,'utf8'),readFileSync(join(process.argv[2],file),'utf8'),file);
}
const browser=await chromium.launch({executablePath:process.env.CHROMIUM_PATH});
try {
  const page=await browser.newPage({javaScriptEnabled:false});
  const origin='https://views.invalid',requests=[];
  await page.route('**/*',route=>{
    const url=new URL(route.request().url()),file=routes[url.pathname+url.search];
    if (url.origin!==origin || !file) {
      requests.push(url.href);
      return route.abort();
    }
    const body=readFileSync('build/web/'+file);
    assert.doesNotMatch(body.toString(),/<script\b/);
    return route.fulfill({body,contentType:'text/html'});
  });
  async function check(path) {
    assert.equal(page.url(),origin+path);
    const category=new URL(page.url()).searchParams.get('category');
    const expected=rows.filter(row=>!category || row.category===category);
    const list=page.getByTestId('product-list');
    assert.deepEqual(await list.locator(':scope > *').allTextContents(),expected.map(row=>row.name+row.price+' tokens'));
  }
  for (const path of paths) {
    await page.goto(origin+path);
    await check(path);
  }
  for (const [id,path] of [['all',paths[1]],['storage',paths[2]],['light',paths[3]]]) {
    await page.getByTestId('filter-'+id).click();
    await check(path);
  }
  await page.goBack();
  await check(paths[2]);
  assert.deepEqual(requests,[]);
} finally { await browser.close(); }

const tmp=mkdtempSync(join(tmpdir(),'exact-snapshots-'))+'/';
try {
  copyFileSync(dir+'app.contract',tmp+'app.contract');
  copyFileSync(dir+'products.json',tmp+'products.json');
  const uri=Object.keys(app.web.snapshots)[0];
  // Literal build routes are always published, independently of the
  // manifest's extra URL states.
  app.web.url_states=app.web.url_states.filter(path=>path.includes('?'));
  writeFileSync(tmp+'app.json',JSON.stringify(app));
  build(tmp);
  assert.deepEqual(JSON.parse(readFileSync('build/web/routes.json')),routes);
  writeFileSync(tmp+'invalid.json','{}');
  for (const file of ['../products.json','/products.json','missing.json','invalid.json']) {
    app.web.snapshots[uri]=file;
    writeFileSync(tmp+'app.json',JSON.stringify(app));
    assert.throws(()=>build(tmp),e=>/Error: [^\n]*snapshot/i.test(e.stderr.toString()));
  }
} finally { rmSync(tmp,{recursive:true,force:true}); }
console.log('PASS local snapshots, URL states and offline history');
