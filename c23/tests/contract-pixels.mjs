// Compare the first frame without letting wall time choose a different
// timer tick on either side. No providers or external assets are supplied.
import {mkdirSync} from 'node:fs';
import {join} from 'node:path';
import {chromium} from 'playwright-core';

export async function contractPixels() {
  const browser=await chromium.launch({
    executablePath:process.env.CHROMIUM_PATH,args:['--disable-partial-raster']
  });
  async function capture(body,path,assets,settle,sequence,beforeCapture) {
    const page=await browser.newPage({
      viewport:{width:390,height:810},colorScheme:'light',reducedMotion:'reduce'
    });
    const errors=[];
    page.on('pageerror',error=>errors.push(error));
    try {
      const url='https://views.invalid/';
      await page.route('**/*',route=>{
        if (route.request().url()===url) return route.fulfill({contentType:'text/html',body});
        const target=new URL(route.request().url());
        const asset=target.origin==='https://views.invalid' && assets?.get(target.pathname);
        if (asset) return route.fulfill(asset);
        // Hold fetches through the first frame. Aborting here would fire
        // a network error while the clock for the next paint is paused.
        // Each functional test supplies its own replies in a fresh page.
        if (route.request().resourceType()!=='fetch') return route.abort();
      });
      await page.clock.install({time:new Date('2026-01-01T00:00:00Z')});
      await page.clock.pauseAt(new Date('2026-01-01T00:05:00Z'));
      if (beforeCapture) await beforeCapture(page);
      await page.goto(url);
      await page.waitForSelector('body > :not(script,style)',{state:'attached'});
      await page.mouse.move(-1,-1);
      await page.evaluate(()=>document.fonts.ready);
      if (settle) await settle(page);
      const frames=new Map();
      async function snapshot(label) {
        const file=label ? path.replace(/\.png$/,'-'+label+'.png') : path;
        frames.set(label,await page.screenshot({path:file,animations:'disabled',caret:'hide'}));
      }
      await snapshot('');
      if (sequence) {
        await page.clock.resume();
        await sequence(page,snapshot);
      }
      if (errors.length) throw errors[0];
      return frames;
    } finally {
      await page.close();
    }
  }
  return {
    browser,
    async compare(name,rust,c23,assets,settle,sequence,beforeCapture,cAssets) {
      const dir=join('build/contract-screens',name);
      mkdirSync(dir,{recursive:true});
      const expected=await capture(rust,join(dir,'rust.png'),assets,settle,sequence,beforeCapture);
      const actual=await capture(c23,join(dir,'c23.png'),cAssets,settle,sequence,beforeCapture);
      if (actual.size!==expected.size) throw Error('Frame count mismatch in '+dir);
      for (const [label,png] of expected) {
        if (!actual.get(label)?.equals(png)) throw Error('PNG mismatch in '+dir+' at '+(label || 'startup'));
      }
    },
    close:()=>browser.close()
  };
}
