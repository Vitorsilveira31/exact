// Discover entry points separately from the top-level example suite.
// Do not count successful code generation, empty HTML or a failed boot as ready.
import { readFileSync, readdirSync } from 'node:fs';
import { spawnSync } from 'node:child_process';
import { binding } from '../web/props.js';
import { checkWeb } from './contract-reference.mjs';

const corpus=process.argv[2]==='--corpus';
const root=corpus ? '../contract/corpus' : '../apps';
const apps = readdirSync(root, {recursive:true, withFileTypes:true})
  .filter(e => e.isFile() && (corpus ? e.name.endsWith('.contract') : e.name==='app.contract'))
  .map(e => e.parentPath + '/' + e.name)
  .filter(path => corpus || path.slice('../apps/'.length).split('/').length >= 3)
  .sort();
if (!apps.length) throw Error('No Contracts found under '+root);

// Keep reporting known platform refusals. If support is added the case
// must pass the same build and initialization checks as every other app.
const nestedRefusals=new Map([
  ['../apps/notes/fixtures/local/app.contract',/collection notes: Note key id origin/],
  ['../apps/notes/release/app.contract',/unsupported HTTP header/],
  ['../apps/web-fixture/refusals/app.contract',/unresolved action relaunch/],
]);
const reference=corpus && process.env.RUST_EXACT;
const compare=process.argv.includes('--pixels');
if (compare && !reference) throw Error('Web comparisons require --corpus and RUST_EXACT');
const pixels=compare && await (await import('./contract-pixels.mjs')).contractPixels();
let identical=0, different=0;
let ready=0, failed=0, refused=0, accepted=0, missing=0, extra=0, expectedLimit=0;
async function audit(app) {
  const run = spawnSync('make', ['-s','web','APP='+app], {encoding:'utf8'});
  if (run.error) throw run.error;
  if (run.signal) throw Error('Build stopped by '+run.signal);
  const limit=corpus && app.endsWith('/derive-form/call-limit.contract');
  const rust=reference && checkWeb(reference,app,compare && !limit);
  if (reference) {
    const expected=rust.accepted;
    if (expected) ++accepted;
    if (expected!==(run.status===0)) {
      console.log(expected?'MISSING':'C23 ONLY',app);
      if (expected) ++missing;
      else ++extra;
    }
  }
  if (run.status !== 0) {
    const diagnostic=run.stderr.trim().split('\n')[0];
    if (!corpus && !nestedRefusals.get(app)?.test(diagnostic)) ++missing;
    console.log('BUILD FAILED',app,diagnostic);
    ++failed;
    return;
  }
  let html;
  try {
    html = readFileSync('build/web/index.html','utf8');
    if (!html.includes('<body>') || !html.includes('</body>')) throw Error('Incomplete document');
    const {instance:{exports:ex}} = await WebAssembly.instantiate(readFileSync('build/app.wasm'));
    ex.ex_init();
    if (limit) {
      if (ex.ex_ready() || !binding(ex).read(ex.ex_text(0)).includes('CallLimit'))
        throw Error('Expected CallLimit on boot');
      console.log('EXPECTED LIMIT',app);
      ++expectedLimit;
      return;
    }
    if (!ex.ex_ready() || ex.ex_count() <= 0) throw Error('No initial tree');
    console.log('READY',app);
    ++ready;
  } catch (error) {
    console.log('BOOT FAILED',app,error.message);
    ++refused;
    return;
  }
  if (pixels && rust.accepted) {
    const name=app.slice(root.length+1,-'.contract'.length);
    try {
      await pixels.compare(name,rust.html,html);
      console.log('MATCH',name);
      ++identical;
    } catch (error) {
      console.log('COMPARISON FAILED',name,error.message);
      ++different;
    }
  }
}
try {
  for (const app of apps) await audit(app);
} finally {
  if (pixels) await pixels.close();
}
console.log(corpus?'Contract corpus':'Nested Web contracts',apps.length,'ready',ready,'build failures',failed,'boot failures',refused,'expected limits',expectedLimit);
if (reference) console.log('Rust Web check accepted',accepted,'refused',apps.length-accepted,'missing in C23',missing,'C23 only',extra);
if (pixels) console.log('Initial PNG pairs',identical,'identical',different,'failed');
if (!ready || missing || refused || different || (pixels && (!identical || identical+expectedLimit!==accepted))) process.exitCode=1;
