// Run from c23 with the upstream compiler in RUST_EXACT and Chromium in
// CHROMIUM_PATH. Compare the static publishers in the same browser. No
// JavaScript bundles, remote fonts, images or external links are loaded.
import assert from 'node:assert/strict';
import {execFileSync} from 'node:child_process';
import {mkdtempSync,readFileSync,rmSync,writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
import {chromium} from 'playwright-core';
import {checkWeb} from './contract-reference.mjs';

const inputs=JSON.parse(readFileSync('../web/tests/fixtures/markdown-inputs.json'));
const cli=process.env.RUST_EXACT;
assert.ok(cli,'Set RUST_EXACT to the upstream Exact CLI');
const browser=await chromium.launch({executablePath:process.env.CHROMIUM_PATH,args:["--disable-partial-raster"]});
const dir=mkdtempSync(join(tmpdir(),'exact-reader-'));
try {
  const app=join(dir,'app.contract');
  writeFileSync(join(dir,'app.json'),JSON.stringify({app:{id:'dev.exact.fixture',name:'Fixture'}}));
  const page=await browser.newPage({viewport:{width:390,height:810},colorScheme:'light',javaScriptEnabled:false});
  const url='https://markup.invalid/';
  let body;
  await page.route('**/*',request=>request.request().url()===url ?
    request.fulfill({contentType:'text/html',body}) : request.abort());
  async function measure(html) {
    body=html;
    await page.goto(url);
    await page.mouse.move(-1,-1);
    await page.evaluate(()=>document.fonts.ready);
    const png=await page.screenshot({fullPage:true});
    const rows=await page.locator('[data-testid^="doc-"]').evaluateAll(nodes=>nodes.map(el=>({
      id:el.dataset.testid,
      text:el.innerText,
      height:el.getBoundingClientRect().height,
      links:Array.from(el.querySelectorAll('a'),a=>[a.innerText,a.getAttribute('href'),a.target,a.rel])
    })));
    return {png,rows};
  }
  const failures=[], images=[];
  // Keep each generated view within the compiler's node budget.
  const batch=125;
  for (let first=0;first<inputs.length;first+=batch) {
    const rows=inputs.slice(first,first+batch);
    let source='component App:\n  view:\n    column:\n';
    for (const [i,input] of rows.entries()) {
      const value=JSON.stringify(input).replace(/(\\\\)|\\([rf])/g,(all,pair,c)=>
        pair || (c==='r' ? '\\u000d' : '\\u000c'));
      source+='      text '+value+' markup="markdown" testId="doc-'+(first+i)+'"\n';
    }
    writeFileSync(app,source);
    const rust=checkWeb(cli,app,true);
    assert.ok(rust.accepted,'Rust rejected the generated view starting at '+first);
    execFileSync('make',['-s','web','APP='+app],{stdio:'inherit'});
    const {rows:expected,png}=await measure(rust.html);
    const {rows:actual,png:screenshot}=await measure(readFileSync('build/web/index.html'));
    if (!screenshot.equals(png)) images.push(first);
    assert.equal(expected.length,rows.length);
    assert.equal(actual.length,rows.length);
    for (const [i,row] of expected.entries()) {
      if (JSON.stringify(row)!==JSON.stringify(actual[i]))
        failures.push({input:rows[i],index:first+i,expected:row,actual:actual[i]});
    }
  }
  if (failures.length) console.error(failures.slice(0,5));
  assert.equal(failures.length,0,'Markdown mismatches at '+failures.map(f=>f.index).join(', '));
  assert.deepEqual(images,[],'PNG mismatch in batches starting at '+images.join(', '));
  console.log('PASS Web Markdown text, height and links for '+inputs.length+
    ' samples and '+Math.ceil(inputs.length/batch)+' identical full-page PNGs');
} finally {
  rmSync(dir,{recursive:true,force:true});
  await browser.close();
}
