// Boot the actual Web compiler output. Add observations to a temporary copy
// so the engine's any-expression fixture and its actions stay unchanged.
import assert from 'node:assert/strict';
import {execFileSync,spawnSync} from 'node:child_process';
import {copyFileSync,mkdirSync,mkdtempSync,readFileSync,rmSync,writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
import {bootWeb} from '../web/boot.mjs';
import {binding} from '../web/props.js';

// contract/cli/tests/it/format.rs, a_length_of_time_is_shown_in_whole_units
// and a_time_from_now_is_shown_in_the_unit_that_fits.
const durations=[
  ['0, "short"','0 min'],
  ['0, "long", "hours-minutes-seconds"','0 seconds'],
  ['999, "short"','0 min'],
  ['-999, "short"','0 min'],
  ['42000, "short"','42 sec'],
  ['42000, "long", "minutes"','42 seconds'],
  ['60000, "long"','1 minute'],
  ['119999, "short"','1 min'],
  ['3600000, "short"','1 hr'],
  ['3660000, "short"','1 hr 1 min'],
  ['3660000, "long"','1 hour, 1 minute'],
  ['3660000, "short", "minutes"','61 min'],
  ['3661000, "long", "hours-minutes-seconds"','1 hour, 1 minute, 1 second'],
  ['3601000, "short", "hours-minutes-seconds"','1 hr 1 sec'],
  ['90000000, "short"','25 hr'],
  ['90000000, "long"','25 hours'],
  ['-3660000, "short"','-1 hr 1 min'],
  ['3600000000, "long"','1,000 hours'],
];
const relative=[
  ['1700000300000 - 1700000000000','in 5 minutes'],
  ['1700000300000 - 1700000300000','now'],
  ['1700000300000 - 1700000600000','5 minutes ago'],
  ['499','now'],['-499','now'],['500','in 1 second'],
  ['59499','in 59 seconds'],['59500','in 1 minute'],
  ['5399999','in 1 hour'],['5400000','in 2 hours'],
  ['-86400000','1 day ago'],
  ['2548799999','in 29 days'],['2548800000','in 1 month'],
  ['31556952000','in 1 year'],
  ['5400000, "minutes"','in 90 minutes'],
  ['29999, "minutes"','in 30 seconds'],
  ['-10800000, "days"','3 hours ago'],
  ['0, "days"','now'],
  ['-106617600000, "days"','1,234 days ago'],
  ['1 / 0',''],['0 / 0',''],
];

// Match the local clock probes from web/src/expr_day_tests.rs on both sides
// of DST transitions. A skipped or repeated wall time has no unique instant.
const stamps=[
  ['1970-01-01','00:00','UTC','1970-01-01T00:00Z'],
  ['2026-09-03','09:30','UTC','2026-09-03T09:30Z'],
  ['2026-09-03','09:30','Europe/Berlin','2026-09-03T07:30Z'],
  ['2026-01-01','09:30','Europe/Berlin','2026-01-01T08:30Z'],
  ['2026-03-29','01:59','Europe/Berlin','2026-03-29T00:59Z'],
  ['2026-03-29','02:30','Europe/Berlin',null],
  ['2026-03-29','03:00','Europe/Berlin','2026-03-29T01:00Z'],
  ['2026-10-25','01:59','Europe/Berlin','2026-10-24T23:59Z'],
  ['2026-10-25','02:30','Europe/Berlin',null],
  ['2026-10-25','03:00','Europe/Berlin','2026-10-25T02:00Z'],
  ['2026-03-07','05:00','America/New_York','2026-03-07T10:00Z'],
  ['2026-03-08','05:00','america/new_york','2026-03-08T09:00Z'],
  ['2026-10-31','05:00','America/New_York','2026-10-31T09:00Z'],
  ['2026-11-01','05:00','America/New_York','2026-11-01T10:00Z'],
  ['2026-03-08','02:30','America/New_York',null],
  ['2026-11-01','01:30','America/New_York',null],
  ['2026-03-08','01:59','America/New_York','2026-03-08T06:59Z'],
  ['2026-03-08','03:00','America/New_York','2026-03-08T07:00Z'],
  ['2026-11-01','00:59','America/New_York','2026-11-01T04:59Z'],
  ['2026-11-01','02:00','America/New_York','2026-11-01T07:00Z'],
  ['1800-01-01','00:00','America/New_York','1800-01-01T04:56:02Z'],
  ['2011-12-30','12:00','Pacific/Apia',null],
  ['2011-12-31','12:00','Pacific/Apia','2011-12-30T22:00Z'],
  ['0001-01-01','00:00','UTC','0001-01-01T00:00Z'],
  ['9999-12-31','23:59','UTC','9999-12-31T23:59Z'],
  ['2026-02-29','05:00','UTC',null],
  ['2026-03-07','24:00','UTC',null],
  ['2026-03-07','05:60','UTC',null],
  ['2026-03-07','5:00','UTC',null],
  ['2026-03-07','05:00','Mars/Olympus',null],
];
const rows=[
  ...durations.map(([args,expected])=>['formatDuration('+args+')',expected]),
  ...relative.map(([args,expected])=>['relativeTime('+args+')',expected]),
];
for (const [day,time,zone,instant] of stamps) {
  const literal=JSON.stringify(zone);
  for (const z of [literal,'count == 1 ? '+literal+' : "UTC"']) {
    const call='timestampAt("'+day+'", "'+time+'", '+z+') ?? 1';
    rows.push(['`${'+call+'}`',String(instant===null?1:Date.parse(instant))]);
  }
}

const dir=mkdtempSync(join(tmpdir(),'exact-elapsed-'));
const app=join(dir,'app.contract');
const compiler=process.argv[2]||'build/contract';
function compile(source,expressions) {
  writeFileSync(app,source+'\n'+expressions.map((expr,i)=>'      text '+expr+' testId="probe-'+i+'"\n').join(''));
  writeFileSync(join(dir,'app.h'),execFileSync(compiler,['--web',app],{maxBuffer:4*1024*1024}));
  const wasm=join(dir,'app.wasm');
  execFileSync(process.env.WASMCC||'clang',['--target=wasm32','-std=c23','-Oz','-nostdlib','-ffreestanding',
    '-Wl,--no-entry,--strip-all,-z,stack-size=1048576','-I'+dir,'exact.c','-o',wasm],{stdio:'inherit'});
  return bootWeb(readFileSync(wasm));
}
function labels(ex,language) {
  const {read,write}=binding(ex);
  if (language) {
    assert.equal(ex.ex_language(write(language)),1,language);
    assert.equal(read(ex.ex_language_tag()),language);
  }
  ex.ex_init();
  assert.equal(ex.ex_ready(),1);
  const values=new Map();
  for (let i=0;i<ex.ex_count();i++) if (ex.ex_visible(i)) values.set(read(ex.ex_id(i)),read(ex.ex_text(i)));
  return values;
}

function checkLocales() {
  // The same ICU oracle that the original Rust evaluator and Web publisher read.
  const oracle=JSON.parse(readFileSync('../engine/core-eval/tests/format_locales.json','utf8'));
  const fixture='../semantics/corpus/localized-formats/';
  const source=readFileSync(fixture+'formats.contract','utf8').split(/^test /m)[0];
  copyFileSync(fixture+'app.json',join(dir,'app.json'));
  mkdirSync(join(dir,'strings'));
  const expressions=new Map(), tables=new Map();
  let numbers=0,elapsed=0;
  for (const [tag,fn,[value,...args],expected] of oracle.rows) {
    if (fn==='formatNumber') ++numbers;
    else if (fn==='formatDuration' || fn==='relativeTime') ++elapsed;
    else continue;
    // The oracle represents negative zero as "-0" and an absent argument
    // as "". Explicit zero fraction digits are distinct from the default.
    const call=fn+'('+['k * '+value,...args.filter(x=>x!=='').map(s=>JSON.stringify(s))].join(', ')+')';
    if (!expressions.has(call)) expressions.set(call,'probe-'+expressions.size);
    if (!tables.has(tag)) {
      tables.set(tag,[]);
      const file=tag+'.json';
      if (tag==='de' || tag==='fr') copyFileSync(fixture+'strings/'+file,join(dir,'strings',file));
      else writeFileSync(join(dir,'strings',file),'{}');
    }
    tables.get(tag).push([call,expected]);
  }
  assert.equal(tables.size,30);
  assert.equal(expressions.size,370);
  assert.equal(elapsed,3330);
  assert.equal(numbers,7786);
  const ex=compile(source,[...expressions.keys()]);
  const native=join(dir,'elapsed');
  execFileSync(process.env.HOSTCC||'cc',['-std=c23','-I.','-I'+dir,'exact.c','tests/elapsed.c','-lm','-o',native],
    {stdio:'inherit'});
  const actual=new Map(execFileSync(native,[...tables.keys()],{encoding:'utf8'}).trimEnd().split('\n').map(row=>{
    const [tag,id,text]=row.split('\t');
    return [tag+' '+id,text];
  }));
  for (const [tag,expected] of tables) {
    const web=labels(ex,tag);
    for (const [call,text] of expected) {
      const id=expressions.get(call);
      assert.equal(web.get(id),text,tag+' Web '+call);
      assert.equal(actual.get(tag+' '+id),text,tag+' native '+call);
    }
  }
  console.log('PASS '+elapsed+' elapsed and '+numbers+' number rows in '+tables.size+' locales on Web and native');
}

try {
  if (!process.argv[2]) execFileSync('make',['-s',compiler],{stdio:'inherit'});
  const source=readFileSync('../engine/core-products/fixtures/any-expression.contract','utf8');
  const invalid=['formatDuration(1, "clock")','formatDuration(1, "short", "days")','relativeTime(1, "weeks")'];
  for (const call of invalid) {
    writeFileSync(app,source+'\n      text '+call+'\n');
    const result=spawnSync(compiler,['--web',app],{encoding:'utf8'});
    assert.equal(result.status,1,call);
    assert.match(result.stderr,/expected|expects/);
  }
  const values=labels(compile(source,rows.map(([expr])=>expr)));
  for (const [i,[expr,expected]] of rows.entries()) assert.equal(values.get('probe-'+i),expected,expr);
  console.log('PASS '+rows.length+' Web time labels and '+invalid.length+' invalid calls');
  checkLocales();
} finally {
  rmSync(dir,{recursive:true,force:true});
}
