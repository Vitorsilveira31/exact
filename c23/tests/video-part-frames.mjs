// Compare actual decoded frames of the original bundled MP4s. A frozen
// animation clock would prevent Chromium from displaying a completed seek.
import assert from 'node:assert/strict';
import {execFileSync} from 'node:child_process';
import {mkdtempSync,readdirSync,rmSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
import {chromium} from 'playwright-core';

const src='../web/tests/fixtures/video-part';
const cli=process.env.RUST_EXACT;
if (!cli) throw Error('Set RUST_EXACT to the original CLI');
const dir=mkdtempSync(join(tmpdir(),'exact-video-pair-'));
const sequence=[['',0],['Middle',47],['Wave',90],['Seconds',1],['Tail',2],['Numbers',60],['Arrive',0]];

async function capture(browser,url) {
  const page=await browser.newPage({viewport:{width:390,height:810},colorScheme:'light',reducedMotion:'reduce'});
  const frames=[],errors=[];
  page.on('pageerror',error=>errors.push(error));
  try {
    await page.goto(url);
    await page.evaluate(()=>document.fonts.ready);
    for (const [button,index] of sequence) {
      if (button) await page.getByRole('button',{name:button,exact:true}).evaluate(el=>el.click());
      // See web/tests/video-part.test.mjs. The eight blocks encode frame+1.
      await page.waitForFunction(frame=>{
        const video=document.querySelector('video');
        if (!video || video.readyState<2 || video.seeking || !video.paused) return false;
        const ctx=new OffscreenCanvas(8,1).getContext('2d',{willReadFrequently:true});
        ctx.drawImage(video,0,0,8,1);
        const {data}=ctx.getImageData(0,0,8,1);
        let n=0;
        for (let i=0;i<8;++i) n=n*2+Number(data[i*4]>127);
        return n===frame+1;
      },index);
      await page.mouse.move(-1,-1);
      frames.push(await page.screenshot({animations:'disabled',caret:'hide'}));
    }
    if (errors.length) throw errors[0];
    return frames;
  } finally { await page.close(); }
}

let server,browser;
try {
  const site=join(dir,'rust');
  execFileSync(cli,['--static-web','build',src,'--out',site]);
  execFileSync('make',['-s','web','APP='+src+'/app.contract']);
  const files=new Map([['/c23',Bun.file('build/web/index.html')],['/rust',Bun.file(join(site,'index.html'))]]);
  for (const name of readdirSync(join(site,'assets')))
    files.set('/assets/'+name,Bun.file(join(site,'assets',name)));
  server=Bun.serve({hostname:'127.0.0.1',port:0,fetch(request) {
    const file=files.get(new URL(request.url).pathname);
    if (!file) return new Response('',{status:404});
    const headers={'content-type':file.type,'accept-ranges':'bytes'};
    const range=/bytes=(\d+)-(\d*)/.exec(request.headers.get('range')||'');
    if (!range) return new Response(file,{headers});
    const from=Number(range[1]),to=range[2]?Number(range[2]):file.size-1;
    headers['content-range']='bytes '+from+'-'+to+'/'+file.size;
    return new Response(file.slice(from,to+1),{status:206,headers});
  }});
  browser=await chromium.launch({executablePath:process.env.CHROMIUM_PATH,args:['--disable-partial-raster']});
  const rust=await capture(browser,server.url.href+'rust');
  const c23=await capture(browser,server.url.href+'c23');
  sequence.forEach(([name],i)=>assert(rust[i].equals(c23[i]),'PNG mismatch at '+(name||'startup')));
  console.log('video-part: '+sequence.length+' identical Chromium frames');
} finally {
  await browser?.close();
  server?.stop(true);
  rmSync(dir,{recursive:true,force:true});
}
