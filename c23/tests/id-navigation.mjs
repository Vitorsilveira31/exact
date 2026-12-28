// Publish the same ID examples as id_types.py. A static Web route also
// needs the upstream navigation handler to read its opening URL.
import assert from 'node:assert/strict';
import {execFileSync} from 'node:child_process';
import {mkdirSync,readFileSync,writeFileSync} from 'node:fs';
import {contractPixels} from './contract-pixels.mjs';
import {checkWeb} from './contract-reference.mjs';

const cli=process.env.RUST_EXACT;
if (!cli) throw Error('Set RUST_EXACT to the original CLI');
const fixtures=JSON.parse(execFileSync('python3',['-B','-c',`
import json
from id_types import route_cases, select_cases
print(json.dumps({name: source for name, source, rule in [*route_cases(), *select_cases()] if not rule}))
`],{cwd:'tests',encoding:'utf8'}));
const navigation=readFileSync('../web/tests/routes/tab-outlet.contract','utf8')
  .match(/component App:\n([\s\S]*?navigate=follow:\n)/)[1];
const dir='build/id-navigation', app=dir+'/app.contract';
mkdirSync(dir,{recursive:true});
writeFileSync(dir+'/app.json',JSON.stringify({app:{id:'dev.exact.fixture',name:'Fixture'}}));

const pixels=await contractPixels();
async function compare(name,source,url,check,exercise) {
  writeFileSync(app,source);
  const rust=checkWeb(cli,app,true);
  assert.ok(rust.accepted,name);
  execFileSync('make',['-s','web','APP='+app],{stdio:'inherit'});
  const open=page=>page.addInitScript(path=>history.replaceState(null,'',path),url);
  await pixels.compare('id-navigation/'+name,rust.html,readFileSync('build/web/index.html'),
    rust.assets,check,exercise,open);
  console.log('PASS',name,url);
}
function routed(name) {
  return fixtures[name].replace('  view:\n    main:\n',navigation);
}

try {
  for (const kind of ['ID','shelf']) {
    await compare('late-'+kind,fixtures['late '+kind],'/',null,async (page,snapshot)=>{
      const menu=page.getByRole('combobox',{name:'Deck'});
      assert.equal(await menu.count(),0);
      await page.getByRole('button',{name:'Go'}).click({timeout:3000});
      assert.equal(await menu.inputValue({timeout:3000}),'a');
      await snapshot('chosen');
    });
  }
  await compare('leading-zeroes',routed('route IDs with leading zeroes'),'/item/001',async page=>{
    assert.equal(await page.getByTestId('ids').textContent({timeout:3000}),'001/007');
  });
  for (const [kind,number,source] of [
    ['int',-3,routed('route link int = -3')],
    ['uint',7,routed('route link uint = 3').replace('uint = 3','uint = 7')],
  ]) {
    await compare(kind,source,'/item',async page=>{
      const link=page.getByRole('link',{name:'Open'});
      assert.equal(await link.getAttribute('href',{timeout:3000}),'/other/'+number);
    });
  }
  await compare('picker',fixtures['Picker original'],'/',null,async (page,snapshot)=>{
    const choice=page.getByRole('combobox',{name:'Deck'});
    // The initial ID is "a" but the only option is "b".
    assert.equal(await choice.inputValue({timeout:3000}),'');
    assert.deepEqual(await choice.selectOption('b',{timeout:3000}),['b']);
    assert.equal(await choice.inputValue(),'b');
    await snapshot('travel');
  });
} finally { await pixels.close(); }
