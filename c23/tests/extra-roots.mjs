// Extra App and Root components next to the sample entry points. Test
// each as an isolated document, with a minimal manifest in both engines.
import assert from 'node:assert/strict';
import {execFileSync,spawnSync} from 'node:child_process';
import {readdirSync,readFileSync,mkdirSync,writeFileSync,copyFileSync} from 'node:fs';
import {checkWeb} from './contract-reference.mjs';
import {contractPixels} from './contract-pixels.mjs';

async function scalars(page,snapshot) {
  const get=id=>page.getByTestId(id);
  const edge='a'.repeat(499)+'𠮷';
  let saved='';
  for(const [i,text] of ['𠮷','か\u3099','が',edge,edge+'x',''].entries()) {
    await get('draft').fill(text);
    const count=Array.from(text).length;
    assert.equal(await get('count').textContent(),String(count));
    assert.equal(await get('units').textContent(),String(text.length));
    assert.equal(await get('save').isDisabled(),count>500);
    if(count<=500) {
      await get('save').click();
      saved=text;
    }
    assert.equal(await get('saved').textContent(),saved);
    await page.mouse.move(-1,-1);
    await snapshot('edit-'+i);
  }
}
async function languages(page,snapshot) {
  const get=id=>page.getByTestId(id);
  const cases=readFileSync('../engine/stdlib/src/language_tags.tsv','utf8').trimEnd().split('\n');
  for (const line of cases) {
    const [input,expected='']=line.split('\t');
    await get('word').fill(input);
    assert.equal(await get('tag').textContent(),expected,JSON.stringify(input));
  }
  await get('word').fill('EN-us');
  let step=0;
  async function ask(id,expected) {
    // An open modal makes the outside button inert to physical input.
    // Dispatch its action as in the original engine's scripted test.
    await get('ask-'+id).evaluate(el=>el.click());
    assert.equal(await get('seen').textContent(),expected,id);
    await snapshot('seen-'+step++);
  }
  for (const [id,value] of Object.entries({quote:'JA-jp',deep:'fr',own:'de',title:'en',
      hidden:'es',missing:'en',still:'it',noted:'es'})) await ask(id,value);
  await get('clear').click();
  await ask('quote','');
  await ask('deep','fr');
  await get('open').click();
  await page.locator('dialog:modal').waitFor();
  assert.equal(await get('ask-noted').evaluate(el=>{
    const box=el.getBoundingClientRect();
    return el.contains(document.elementFromPoint(box.x+box.width/2,box.y+box.height/2));
  }),false,'physical input must stay inside the modal');
  await ask('noted','es');
}
const selected=process.argv.slice(2);
const root='../apps/',dir='build/extra-roots',app=dir+'/app.contract';
const files=readdirSync(root,{recursive:true}).filter(file=>file.endsWith('.contract') &&
  !file.endsWith('/app.contract') && /^component (App|Root)(:|\()/m.test(readFileSync(root+file,'utf8'))).sort();
if (!selected.length) assert.equal(files.length,12);
const sequences={'web-fixture/expr/scalars.contract':scalars,'web-fixture/expr/languages.contract':languages};
if(!process.env.RUST_EXACT) throw Error('Set RUST_EXACT to the original Exact CLI');
execFileSync('make',['-s','build/contract']);
mkdirSync(dir,{recursive:true});
writeFileSync(dir+'/app.json',JSON.stringify({app:{id:'dev.exact.fixture',name:'Fixture'}}));
const pixels=await contractPixels();
try {
  for (const file of selected.length ? selected : files) {
    assert.ok(files.includes(file),file);
    const source=root+file;
    copyFileSync(source,app);
    const rust=checkWeb(process.env.RUST_EXACT,source,true);
    if (file==='apple-fields/focus.contract') {
      assert.equal(rust.accepted,false);
      const result=spawnSync('build/contract',['--web',app],{encoding:'utf8'});
      assert.equal(result.status,1);
      assert.match(result.stderr,/unresolved action setSelectionRange/);
      console.log('SHARED REFUSAL '+file);
      continue;
    }
    assert.ok(rust.accepted,file);
    execFileSync('make',['-s','web','APP='+app],{stdio:'inherit'});
    await pixels.compare('extra/'+file,rust.html,readFileSync('build/web/index.html'),rust.assets,
      null,sequences[file]);
    console.log('PASS '+file);
  }
} finally {await pixels.close();}
