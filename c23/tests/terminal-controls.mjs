// From c23/, with the original static Web publication in
// $EXACT_REFERENCE/surface-terminal/ (including worlds/):
// EXACT_REFERENCE=/path/to/rust CHROMIUM_PATH=/usr/bin/chromium bun tests/terminal-controls.mjs
// Append --require-panels to also require Rust to start its workers' line sources.
// The PNG comparison covers the controls after closing every pane. Startup
// screenshots record both outcomes separately and never count as matched pairs.
import assert from 'node:assert/strict';
import {execFileSync} from 'node:child_process';
import {existsSync,mkdirSync} from 'node:fs';
import {resolve,sep} from 'node:path';
import {chromium} from 'playwright-core';

const reference=process.env.EXACT_REFERENCE;
assert(reference,'Set EXACT_REFERENCE to the directory of original Rust Web builds');
const strict=process.argv.includes('--require-panels');
assert.equal(process.argv.length,strict ? 3 : 2,'Expected only the optional --require-panels');
const rust=resolve(reference,'surface-terminal');
assert(existsSync(resolve(rust,'index.html')),'Missing Rust publication at '+rust);
execFileSync('make',['-s','web','APP=../apps/surface-terminal/app.contract'],{stdio:'inherit'});
const browser=await chromium.launch({executablePath:process.env.CHROMIUM_PATH,args:[
  '--disable-partial-raster','--enable-unsafe-webgpu','--use-webgpu-adapter=swiftshader',
  '--use-angle=swiftshader','--enable-features=Vulkan','--use-vulkan=swiftshader',
  '--disable-vulkan-surface','--enable-gpu-rasterization',
]});
const failures=[];
const modes=['lines','rest','measure'];
async function exercise(host,root,width,colorScheme) {
  const page=await browser.newPage({viewport:{width,height:810},colorScheme,reducedMotion:'reduce'});
  page.setDefaultTimeout(15000);
  const errors=[];
  page.on('pageerror',e=>errors.push(e));
  const origin='https://exact.test';
  const dir=resolve('build/contract-screens/terminal-controls',width+'-'+colorScheme);
  mkdirSync(dir,{recursive:true});
  try {
    await page.route('**/*',route=>{
      const url=new URL(route.request().url());
      const path=resolve(root,url.pathname==='/' ? 'index.html' : '.'+url.pathname);
      if (url.origin!==origin || !path.startsWith(root+sep) || !existsSync(path)) return route.abort();
      return route.fulfill({path,headers:{
        'Cross-Origin-Opener-Policy':'same-origin',
        'Cross-Origin-Embedder-Policy':'require-corp',
      }});
    });
    await page.goto(origin+'/');
    assert(await page.evaluate(()=>crossOriginIsolated && typeof SharedArrayBuffer==='function'),
      'The terminal probe requires a cross-origin isolated page');
    const id=name=>page.getByTestId(name);
    const shot=async label=>{
      await page.mouse.move(-1,-1);
      await page.evaluate(()=>document.fonts.ready);
      return page.screenshot({path:resolve(dir,host+'-'+label+'.png'),animations:'disabled',caret:'hide'});
    };
    for (const n of [1,2]) {
      if (n===2) await id('open').click();
      await id('terminal-'+n).waitFor();
      const title=id('title-'+n).filter({hasText:/\S/});
      const status=await title.innerText();
      const tag=host+' '+width+' pane '+n;
      if (host==='rust' && /failed to spawn thread: .*Unsupported.*operation not supported/.test(status)) {
        // Source::new uses std::thread::spawn on wasm32-unknown-unknown.
        failures.push(tag);
        console.warn('BLOCKED',tag,status);
      } else {
        const lines=status.match(new RegExp('^shell '+n+': (\\d+) lines$'));
        assert(lines && Number(lines[1])>=10000,tag+' unexpected startup result: '+status);
        console.log('STARTED',tag,status);
      }
      await shot('startup-'+n);
    }
    for (const n of [2,1]) {
      await id('close-'+n).click();
      await id('terminal-'+n).waitFor({state:'hidden'});
    }
    const frames=new Map();
    for (const mode of modes) {
      if (mode!=='lines') await id(mode).click();
      assert.equal(await page.locator('canvas:visible').count(),0);
      for (const button of ['open','newest',...modes])
        assert.equal(await id(button).isDisabled(),button===mode,host+' '+mode+' '+button);
      frames.set(mode,await shot(mode));
    }
    assert.deepEqual(errors,[]);
    return frames;
  } finally { await page.close(); }
}

try {
  let matched=0;
  for (const [width,scheme] of [[390,'light'],[1024,'dark']]) {
    const expected=await exercise('rust',rust,width,scheme);
    const actual=await exercise('c23',resolve('build/web'),width,scheme);
    for (const mode of modes) {
      assert(actual.get(mode).equals(expected.get(mode)),width+' empty controls differ for '+mode);
      ++matched;
    }
  }
  console.log('Identical empty terminal controls PNG pairs:',matched);
  if (failures.length) console.warn('Rust panel startup blocked in',failures.length,'cases');
  if (strict) assert.equal(failures.length,0,'Rust panel startup failed for '+failures.join(', '));
} finally { await browser.close(); }
