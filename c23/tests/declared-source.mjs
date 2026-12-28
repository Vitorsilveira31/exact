// Run the same controlled responses against the two published applications.
// The source and its JSON pointer come from the upstream plan fixture.
import assert from 'node:assert/strict';
import {execFileSync} from 'node:child_process';
import {copyFileSync,mkdirSync,readFileSync,writeFileSync} from 'node:fs';
import {checkWeb} from './contract-reference.mjs';
import {contractPixels} from './contract-pixels.mjs';

const cli=process.env.RUST_EXACT;
if (!cli) throw Error('Set RUST_EXACT to the original CLI');
const name='core-plan/tests/fixtures/declared-source.contract';
const source='../engine/'+name, dir='build/declared-source', app=dir+'/app.contract';
mkdirSync(dir,{recursive:true});
writeFileSync(dir+'/app.json',JSON.stringify({app:{id:'dev.exact.fixture',name:'Fixture'}}));
copyFileSync(source,app);
execFileSync('make',['-s','web','APP='+app],{stdio:'inherit'});
const rust=checkWeb(cli,source,true);
const pixels=await contractPixels();
try {
  await pixels.compare('engine/'+name,rust.html,readFileSync('build/web/index.html'),rust.assets,
    null,exercise,page=>page.addInitScript(()=>{
      window.sent=[];
      window.fetch=(url,options={})=>new Promise(resolve=>{
        const request=new Request(url,options);
        sent.push({url:request.url,method:request.method,signal:request.signal,
          body:options.body && JSON.parse(options.body),reply:json=>resolve(Response.json(json))});
      });
    }));
  console.log('PASS declared-source, six matching frames, parallel ordering and capacity');
} finally { await pixels.close(); }

async function exercise(page,snapshot) {
  const shows=(id,value)=>page.waitForFunction(([id,value])=>
    document.querySelector('[data-testid="'+id+'"]')?.textContent===value,[id,value],{timeout:3000});
  const click=id=>page.getByTestId(id).evaluate(button=>button.click());
  const reply=(i,json)=>page.evaluate(([i,json])=>sent[i].reply(json),[i,json]);
  const answer={item:{name:'A'},count:5};
  const success={data:{answer}};
  const failure={data:{answer},errors:[{message:'partial response'}]};
  const query='query($q: String!) { answer(q: $q) { item { name note } count } }';
  const start='start / +', next='next / +';
  async function checkRequests(values) {
    await page.waitForFunction(n=>sent.length>=n,values.length,{timeout:3000});
    const requests=await page.evaluate(()=>sent.map(({url,method,body})=>[url,method,body||null]));
    assert.deepEqual(requests,values.map(q=>q ?
      ['https://source.example/graph','POST',{query,variables:{q}}] :
      ['https://source.example/plain','GET',null]));
  }
  await checkRequests([start,null]);
  await reply(1,answer);
  await shows('second','5 false');
  await reply(0,success);
  await shows('first','A 5 false false');
  await snapshot('read');
  await click('send');
  await shows('saved','true false');
  await click('edit');
  await click('send');
  await checkRequests([start,null,start,next,next]);
  await reply(3,{data:{answer:{item:{name:'B',note:null},count:2}}});
  await shows('first','B 2 false false');
  assert.equal(await page.evaluate(()=>sent[2].signal.aborted),false);
  await snapshot('parallel');
  // A late success must drain the pending count without clearing a newer failure.
  await reply(4,failure);
  await shows('saved','true true');
  await snapshot('failed');
  await reply(2,success);
  await shows('saved','false true');
  await snapshot('drained');
  // Reuse both slots and reverse the arrival order.
  await click('send');
  await click('send');
  await shows('saved','true false');
  await checkRequests([start,null,start,next,next,next,next]);
  await reply(5,failure);
  await shows('saved','true true');
  await reply(6,success);
  await shows('saved','false false');
  await snapshot('recovered');

  // The 65th outstanding write must be refused without disturbing the first 64.
  await page.getByTestId('send').evaluate(button=>{
    for (let i=0;i<65;++i) button.click();
  });
  await checkRequests([start,null,start,next,next,next,next,...Array(64).fill(next)]);
  assert.equal(await page.evaluate(()=>sent.slice(7).some(r=>r.signal.aborted)),false);
  await page.evaluate(json=>{
    for (const request of sent.slice(7)) request.reply(json);
  },success);
  await shows('saved','false false');
}
