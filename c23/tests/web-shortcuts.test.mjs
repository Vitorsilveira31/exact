// Keep the manifest and keyboard journeys in the upstream Web suite.
import {test} from 'bun:test';
import {spawnSync} from 'node:child_process';
import {mkdtempSync,writeFileSync,rmSync} from 'node:fs';
import {join} from 'node:path';
import {chromium} from 'playwright-core';
import {appShortcuts,explicitLink} from '../../web/tests/support/app-shortcuts.mjs';

test('original document keyboard shortcuts, focus, repeat and popovers',async ()=>{
  const dir=mkdtempSync('build/shortcut-');
  const browser=await chromium.launch({executablePath:process.env.CHROMIUM_PATH});
  try {
    function build(_,source,dev,files) {
      const app=join(dir,'app.contract');
      writeFileSync(app,source);
      writeFileSync(join(dir,'app.json'),files['app.json']);
      const result=spawnSync('make',['-s','web','APP='+app]);
      return {result:{...result,exitCode:result.status},out:'build/web'};
    }
    async function visit(body,run) {
      const page=await browser.newPage();
      page.setDefaultTimeout(5000);
      const url=new URL('https://views.invalid/');
      await page.route('**/*',route=>route.request().url()===url.href ?
        route.fulfill({contentType:'text/html',body}) : route.abort());
      await run(page,url);
    }
    await appShortcuts(build,visit,'chromium',false);
    await explicitLink(build,visit);
  } finally {
    await browser.close();
    rmSync(dir,{recursive:true,force:true});
  }
},30000);
