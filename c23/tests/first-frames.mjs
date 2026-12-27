// Compare original Web sources that have no dedicated interaction test.
// Use the same minimal directory and app identity on both sides.
import {copyFileSync, readdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync} from 'node:fs';
import {join} from 'node:path';
import {tmpdir} from 'node:os';
import {execFileSync} from 'node:child_process';
import {checkWeb} from './contract-reference.mjs';
import {contractPixels} from './contract-pixels.mjs';

const cli=process.env.RUST_EXACT;
if (!cli) throw Error('Set RUST_EXACT to the original CLI');
const listOnly=process.argv.includes('--list');
const sources=process.argv.slice(2).filter(x=>x!=='--list');
if (!sources.length) {
  // Exclude interactions with their own comparison setup, such as
  // shared clock inputs, a specific color preference or a sibling design.
  const registered=new Set(execFileSync(process.execPath,
    ['tests/contract-views.mjs','--list-controls'],{encoding:'utf8'}).trim().split('\n'));
  execFileSync('make',['-s','build/contract'],{stdio:'inherit'});
  for (const file of readdirSync('../web/tests',{recursive:true}).sort()) {
    if (!file.endsWith('.contract')) continue;
    const name=file.slice(0,-'.contract'.length);
    if (registered.has(name)) continue;
    const {rust,c}=checkWeb(cli,'../web/tests/'+file,false,'build/contract');
    if (Boolean(rust)!==Boolean(c)) throw Error('Compiler disagreement on '+file);
    if (!rust) sources.push(name);
  }
}
if (listOnly) {
  for (const name of sources) console.log(name);
  process.exit(0);
}
if (!sources.length) throw Error('No standalone targets found');
const pixels=await contractPixels();
let matches=0;
try {
  for (const name of sources) {
    if (!/^[\w-]+(?:\/[\w-]+)*$/.test(name)) throw Error('Invalid Web test path');
    const dir=mkdtempSync(join(tmpdir(),'exact-frame-'));
    try {
      const path=join(dir,'app.contract');
      copyFileSync('../web/tests/'+name+'.contract',path);
      writeFileSync(join(dir,'app.json'),JSON.stringify({app:{id:'dev.exact.fixture',name:'Fixture'}}));
      const rust=checkWeb(cli,path,true);
      if (!rust.accepted) throw Error('Rust refused the isolated source');
      execFileSync('make',['-s','web','APP='+path],{stdio:'inherit'});
      const page=readFileSync('build/web/index.html');
      await pixels.compare(name,rust.html,page,rust.assets);
      ++matches;
      console.log('PASS web/tests/'+name);
    } catch (error) {
      console.error('FAILED',name,error.message.replace(/\s+/g,' ').slice(0,300));
    } finally {
      rmSync(dir,{recursive:true,force:true});
    }
  }
} finally { await pixels.close(); }
console.log('Identical Web first frames',matches,'of',sources.length);
if (matches!==sources.length) process.exitCode=1;
