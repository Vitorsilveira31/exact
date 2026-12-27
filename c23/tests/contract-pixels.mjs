// Compare the first frame without letting wall time choose a different
// timer tick on either side. No providers or external assets are supplied.
import {mkdirSync} from 'node:fs';
import {join} from 'node:path';
import {chromium} from 'playwright-core';

export async function contractPixels() {
  const browser=await chromium.launch({
    executablePath:process.env.CHROMIUM_PATH,args:['--disable-partial-raster']
  });
  async function capture(body,path) {
    const page=await browser.newPage({
      viewport:{width:390,height:810},colorScheme:'light',reducedMotion:'reduce'
    });
    const errors=[];
    page.on('pageerror',error=>errors.push(error));
    try {
      const url='https://views.invalid/';
      await page.route('**/*',route=>route.request().url()===url ?
        route.fulfill({contentType:'text/html',body}) : route.abort());
      await page.clock.install({time:new Date('2026-01-01T00:00:00Z')});
      await page.clock.pauseAt(new Date('2026-01-01T00:05:00Z'));
      await page.goto(url);
      await page.waitForSelector('body > :not(script,style)',{state:'attached'});
      await page.mouse.move(-1,-1);
      await page.evaluate(()=>document.fonts.ready);
      const png=await page.screenshot({path,animations:'disabled',caret:'hide'});
      if (errors.length) throw errors[0];
      return png;
    } finally {
      await page.close();
    }
  }
  return {
    browser,
    async compare(name,rust,c23) {
      const dir=join('build/contract-screens',name);
      mkdirSync(dir,{recursive:true});
      const expected=await capture(rust,join(dir,'rust.png'));
      const actual=await capture(c23,join(dir,'c23.png'));
      if (!actual.equals(expected)) throw Error('PNG mismatch in '+dir);
    },
    close:()=>browser.close()
  };
}
