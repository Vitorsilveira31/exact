// The two responsive root cases from web/src/styles_tests.rs. Exercise
// their published fallback at the default width, then the same markup
// through activation and two real viewport changes.
import assert from 'node:assert/strict';
import {execFileSync} from 'node:child_process';
import {mkdtempSync,readFileSync,rmSync,writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';

export async function pageGround(browser) {
  const tests=readFileSync('../web/src/styles_tests.rs','utf8');
  const suite=tests.split('fn the_canvas_follows_the_roots_responsive_color_and_scheme()')[1].split('#[test]')[0];
  const source=suite.match(/r#"(type Window[^]*?)"#/)[1].replaceAll('{{','{').replaceAll('}}','}');
  const props=[...suite.matchAll(/r#"(background-color=.*?)"#,/g)].map(m=>m[1]);
  assert.equal(props.length,2);
  const dir=mkdtempSync(join(tmpdir(),'exact-root-'));
  const app=join(dir,'app.contract');
  try {
    for (const prop of props) {
      const byScheme=prop.includes('color-scheme=');
      const narrow=byScheme?'rgb(255, 255, 255)':'rgb(0, 0, 255)';
      const wide=byScheme?'rgb(0, 0, 0)':'rgb(255, 0, 0)';
      writeFileSync(app,source.replace('{property}',prop));
      execFileSync('make',['-s','web','APP='+app],{stdio:'inherit'});
      const body=readFileSync('build/web/index.html');
      for (const javaScriptEnabled of [false,true]) {
        const page=await browser.newPage({javaScriptEnabled,viewport:{width:390,height:810}});
        try {
          page.setDefaultTimeout(5000);
          await page.route('**/*',r=>r.fulfill({body,contentType:'text/html'}));
          await page.goto('https://ground.invalid/');
          const canvas=()=>page.evaluate(()=>getComputedStyle(document.body).backgroundColor);
          assert.equal(await canvas(),narrow);
          assert.equal(await page.locator('body').innerText(),'390');
          if (!javaScriptEnabled) continue;
          for (const [width,color] of [[900,wide],[390,narrow]]) {
            await page.setViewportSize({width,height:810});
            await page.getByText(String(width),{exact:true}).waitFor();
            const root=page.locator('body > div').first();
            assert.equal(await root.evaluate(e=>getComputedStyle(e).backgroundColor),color);
            assert.equal(await canvas(),color);
          }
          // A site can override the canvas without changing the root.
          await page.addStyleTag({content:'body{background-color:#102a43}'});
          assert.equal(await canvas(),'rgb(16, 42, 67)');
        } finally {await page.close();}
      }
    }
    const layouts=tests.split('fn root_media_preserves_the_canvas_only_when_every_layout_covers_it()')[1];
    const layout=layouts.match(/r##"(type Window[^]*?)"##/)[1];
    for (const display of ['grid','none']) {
      writeFileSync(app,layout.replace('grid',display));
      execFileSync('make',['-s','web','APP='+app],{stdio:'inherit'});
      const body=readFileSync('build/web/index.html');
      const page=await browser.newPage({viewport:{width:390,height:810}});
      try {
        page.setDefaultTimeout(5000);
        await page.route('**/*',r=>r.fulfill({body,contentType:'text/html'}));
        await page.goto('https://ground.invalid/');
        const expected=display==='grid'?'rgb(18, 52, 86)':'rgba(0, 0, 0, 0)';
        for (const width of [390,900,390]) {
          await page.setViewportSize({width,height:810});
          const show=width<768 || display==='grid';
          if (show) await page.getByText(String(width),{exact:true}).waitFor();
          else await page.locator('body > div').first().waitFor({state:'hidden'});
          assert.equal(await page.evaluate(()=>getComputedStyle(document.body).backgroundColor),expected);
        }
      } finally {await page.close();}
    }
  } finally {rmSync(dir,{recursive:true,force:true});}
  console.log('PASS responsive page color and scheme');
}
