// Use the original nested app directory with its imports. Supply a
// minimal identity for an entry point that has no sibling app.json.
import {cpSync,existsSync,mkdtempSync,readFileSync,readdirSync,rmSync,writeFileSync} from 'node:fs';
import {basename,join,resolve} from 'node:path';
import {tmpdir} from 'node:os';
import {execFileSync,spawnSync} from 'node:child_process';
import {contractPixels} from './contract-pixels.mjs';
import {publishedWeb} from './contract-reference.mjs';

const cli=process.env.RUST_EXACT;
if (!cli) throw Error('Set RUST_EXACT to the original CLI');
const names=readdirSync('../apps',{recursive:true,withFileTypes:true})
  .filter(e=>e.isFile() && e.name==='app.contract')
  .map(e=>e.parentPath.slice('../apps/'.length)).filter(n=>n.includes('/')).sort();
const selected=process.argv.slice(2);
for (const name of selected) if (!names.includes(name)) throw Error('Unknown nested app '+name);
const refusals=new Map([
  ['apple-navigation/sheet-editor',/-exact-return-presses/],
  ['notes/fixtures/local',/origin collection/],
  ['notes/release',/origin collection/],
  ['web-fixture/refusals',/browser Command focus needs one element id/],
]);

function publish(name,source) {
  const root=mkdtempSync(join(tmpdir(),'exact-nested-'));
  try {
    const dir=join(root,'source'),output=join(root,'public');
    cpSync(source,dir,{recursive:true,filter:path=>basename(path)!=='.exact'});
    const manifest=join(dir,'app.json');
    if (!existsSync(manifest)) writeFileSync(manifest,JSON.stringify({app:{id:'dev.exact.fixture',name:'Fixture'}}));
    const result=spawnSync(cli.includes('/')?resolve(cli):cli,['build','web','--release','--out',output],
      {cwd:dir,encoding:'utf8'});
    if (result.error) throw result.error;
    if (result.status===0) return publishedWeb(output);
    const reason=result.stderr+result.stdout;
    if (result.status===1 && refusals.get(name)?.test(reason)) return null;
    throw Error('Unexpected Rust build result '+reason.slice(0,280));
  } finally { rmSync(root,{recursive:true,force:true}); }
}

const pixels=await contractPixels();
let matched=0,refused=0,failed=0;
try {
  for (const name of selected.length ? selected : names) {
    try {
      const source=join('../apps',name);
      const rust=publish(name,source);
      if (!rust) {
        ++refused;
        console.log('NO REFERENCE',name);
        continue;
      }
      execFileSync('make',['-s','web','APP='+join(source,'app.contract')],{stdio:'inherit'});
      const files=new Map();
      for (const file of readdirSync(source)) {
        if (!/^[\w.-]+\.svg$/.test(file)) continue;
        const asset={contentType:'image/svg+xml',body:readFileSync(join(source,file))};
        files.set('/'+file,asset);
        rust.assets.set('/'+file,asset);
      }
      const body=readFileSync('build/web/index.html');
      const shadow=name==='web-fixture/shadow';
      const change=shadow ? async (page,capture)=>{
        await page.getByTestId('shadow').click();
        await page.mouse.move(-1,-1);
        await capture('changed');
      } : undefined;
      await pixels.compare('apps/'+name,rust.html,body,rust.assets,undefined,change,undefined,files);
      if (shadow) await pixels.compare('apps/'+name+'/dark',rust.html,body,rust.assets,undefined,change,
        page=>page.emulateMedia({colorScheme:'dark'}),files);
      ++matched;
      console.log('PASS apps/'+name);
    } catch (error) {
      ++failed;
      console.error('FAILED',name,error.message.replace(/\s+/g,' ').slice(0,300));
    }
  }
} finally { await pixels.close(); }
console.log('Nested Web frames',matched,'identical',failed,'failed',refused,'without reference');
if (failed || (!matched && !refused)) process.exitCode=1;
