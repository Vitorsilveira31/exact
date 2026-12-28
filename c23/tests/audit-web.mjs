// Discover entry points separately from the top-level example suite.
// Do not count successful code generation, empty HTML or a failed boot as ready.
import { readFileSync, readdirSync } from 'node:fs';
import { spawnSync } from 'node:child_process';
import { bootWeb } from '../web/boot.mjs';
import { binding } from '../web/props.js';
import { checkWeb } from './contract-reference.mjs';

const corpus=process.argv[2]==='--corpus';
const fixtures=process.argv[2]==='--fixtures';
const root=fixtures ? '../web/tests' : corpus ? '../contract/corpus' : '../apps';
const apps = readdirSync(root, {recursive:true, withFileTypes:true})
  .filter(e => e.isFile() && (corpus || fixtures ? e.name.endsWith('.contract') : e.name==='app.contract'))
  .map(e => e.parentPath + '/' + e.name)
  .filter(path => corpus || fixtures || path.slice('../apps/'.length).split('/').length >= 3)
  .sort();
if (!apps.length) throw Error('No Contracts found under '+root);

if (corpus && process.argv.includes('--check')) {
  // checkWeb compares both checks on the same isolated source and manifest.
  // Header generation can additionally succeed for experimental features.
  const cli=process.env.RUST_EXACT;
  if (!cli) throw Error('Set RUST_EXACT to the original Exact CLI');
  let accepted=0, extra=0;
  for (const app of apps) {
    const {rust,c}=checkWeb(cli,app,false,'build/contract');
    if (!rust && c) throw Error(app+' accepted by both checks, C23 emission failed: '+c);
    if (!rust) ++accepted;
    else if (!c) ++extra;
  }
  console.log('Web checks agreed on',apps.length,'Contracts,',accepted,'accepted,',apps.length-accepted,
    'refused. Extra experimental C23 headers:',extra);
  process.exit(0);
}

if (fixtures) {
  const cli=process.env.RUST_EXACT;
  if (!cli) throw Error('Set RUST_EXACT to the original Exact CLI');
  const launch=process.argv.includes('--boot');
  let ready=0;
  function verify(path,source) {
    const result=spawnSync('make',['-s','web','APP='+path],{encoding:'utf8'});
    if (result.error) throw result.error;
    if (result.signal) throw Error('Build stopped by '+result.signal);
    if (result.status!==0) {
      const message=result.stderr.trim().split('\n').slice(0,3).join(' ').replaceAll(path,'app.contract');
      console.log('BUILD FAILED',source,message.slice(0,280));
      return;
    }
    try {
      const html=readFileSync('build/web/index.html','utf8');
      if (!html.includes('<body>') || !html.includes('</body>')) throw Error('Incomplete document');
      const ex=bootWeb(readFileSync('build/app.wasm'));
      ex.ex_init();
      if (!ex.ex_ready() || ex.ex_count()<=0)
        throw Error(ex.ex_count()>0 ? binding(ex).read(ex.ex_text(0)) : 'Empty tree');
      console.log('READY',source);
      ++ready;
    } catch (error) {
      console.log('BOOT FAILED',source,error.message);
    }
  }
  const rows=apps.map(path=>({path,...checkWeb(cli,path,false,'build/contract',launch ? verify : null)}));
  const accepted=rows.filter(r=>!r.rust);
  const gaps=accepted.filter(r=>r.c);
  const extra=rows.filter(r=>r.rust && !r.c);
  const refused=rows.filter(r=>r.rust && r.c);
  const both=accepted.length-gaps.length;
  if (launch) {
    console.log('Rust accepted',accepted.length,'C23 headers',both,'Wasm ready',ready,
      'missing headers',gaps.length,'failed builds or boots',both-ready);
    // A rejected source must not silently disappear from the boot audit.
    // Keep the refusal set aligned as well as checking every shared tree.
    for (const row of gaps) console.log('C23 REFUSED',row.path,row.c);
    for (const row of extra) console.log('RUST REFUSED',row.path,row.rust);
    process.exit(ready && ready===both && !gaps.length && !extra.length ? 0 : 1);
  }
  console.log('# Standalone Web fixtures\n');
  console.log('Rust accepted **'+accepted.length+' of '+rows.length+'** files. C23 emitted headers for **'+both+
    ' of those '+accepted.length+'** and refused **'+gaps.length+'**.\n');
  console.log('Each [Web test source](../web/tests) runs as `app.contract` with the same minimal `app.json` in a fresh directory. '+
    'This excludes sibling imports, assets and custom providers. Some files are fragments or deliberate refusal cases. '+
    'C23 `--check web` agreed with `exact check web` on all inputs. The table compares those decisions with C23 header generation. It does not measure working apps, Wasm builds or UI matches. '+
    'See [runtime and visual checks](COVERAGE.md).\n');
  console.log('| Rust check | C23 header | Files |\n| --- | --- | ---: |');
  console.log('| Pass | Yes | '+both+' |\n| Pass | No | '+gaps.length+' |\n| Fail | Yes | '+extra.length+' |\n| Fail | No | '+refused.length+' |\n');
  console.log('Reproduce from the repository root with `make -s -C c23 survey-web RUST_EXACT=/absolute/path/to/exact`. '+
    'The tables show the first diagnostic from each compiler that refused the file.\n');
  const code=s=>s ? '<code>'+s.replaceAll('&','&amp;').replaceAll('<','&lt;').replaceAll('>','&gt;').replaceAll('|','&#124;').replaceAll('`','&#96;')+'</code>' : '';
  for (const [label,files] of [['Accepted by Rust only',gaps],['Generated by C23 only',extra],['Refused by both',refused]]) {
    if (!files.length) continue;
    console.log('## '+label+' ('+files.length+')\n');
    const columns=files===gaps ? ['c'] : files===extra ? ['rust'] : ['rust','c'];
    console.log('| Source | '+columns.map(k=>k==='c'?'C23 diagnostic':'Rust error code').join(' | ')+' |');
    console.log('| --- |'+' --- |'.repeat(columns.length));
    for (const {path,...row} of files) {
      const url=path.split('/').map(encodeURIComponent).join('/');
      console.log('| ['+path.slice(root.length+1)+']('+url+') | '+columns.map(k=>code(row[k])).join(' | ')+' |');
    }
    if (files!==refused) console.log('');
  }
  process.exit(0);
}

// Keep reporting known platform refusals. If support is added the case
// must pass the same build and initialization checks as every other app.
const nestedRefusals=new Map([
  ['../apps/notes/fixtures/local/app.contract',/device collections require the Linux host/],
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
    const ex=bootWeb(readFileSync('build/app.wasm'));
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
