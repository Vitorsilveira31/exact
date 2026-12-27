// Discover entry points separately from the top-level example suite.
// Do not count successful code generation, empty HTML or a failed boot as ready.
import { readFileSync, readdirSync } from 'node:fs';
import { spawnSync } from 'node:child_process';

const corpus=process.argv[2]==='--corpus';
const root=corpus ? '../contract/corpus' : '../apps';
const apps = readdirSync(root, {recursive:true, withFileTypes:true})
  .filter(e => e.isFile() && (corpus ? e.name.endsWith('.contract') : e.name==='app.contract'))
  .map(e => e.parentPath + '/' + e.name)
  .filter(path => corpus || path.slice('../apps/'.length).split('/').length >= 3)
  .sort();
if (!apps.length) throw Error('No Contracts found under '+root);

let ready=0, failed=0, refused=0;
for (const app of apps) {
  const run = spawnSync('make', ['-s','web','APP='+app], {encoding:'utf8'});
  if (run.error) throw run.error;
  if (run.signal) throw Error('Build stopped by '+run.signal);
  if (run.status !== 0) {
    console.log('BUILD FAILED',app,run.stderr.trim().split('\n')[0]);
    ++failed;
    continue;
  }
  try {
    const html = readFileSync('build/web/index.html','utf8');
    if (!html.includes('<body>') || !html.includes('</body>')) throw Error('Incomplete document');
    const {instance:{exports:ex}} = await WebAssembly.instantiate(readFileSync('build/app.wasm'));
    ex.ex_init();
    if (!ex.ex_ready() || ex.ex_count() <= 0) throw Error('No initial tree');
    console.log('READY',app);
    ++ready;
  } catch (error) {
    console.log('BOOT FAILED',app,error.message);
    ++refused;
  }
}
console.log(corpus?'Contract corpus':'Nested Web contracts',apps.length,'ready',ready,'build failures',failed,'boot failures',refused);
if (!ready) process.exitCode=1;
