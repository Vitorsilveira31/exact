// Adapt the upstream persisted array toggle to nominal IDs. The keyed
// loop comes from LLP 1259, with the row test ID used in apps/notes.
import assert from 'node:assert/strict';
import {execFileSync} from 'node:child_process';
import {mkdirSync,readFileSync,writeFileSync} from 'node:fs';
import {contractPixels} from './contract-pixels.mjs';
import {checkWeb} from './contract-reference.mjs';

const cli=process.env.RUST_EXACT;
if (!cli) throw Error('Set RUST_EXACT to the original CLI');
const toggle=readFileSync('../web/tests/static_data_pages.rs','utf8')
  .match(/r#"(component App:\n  state darkMode = false persist\n  state tags:[\s\S]*?)"#,/)[1];
const keyed=readFileSync('../contract/cli/tests/it/llp1259.rs','utf8')
  .match(/      for id in \["A", "B"\] key=id:/)[0].replace('["A", "B"]','tags');
function fixture(kind,values) {
  const type=kind==='number'?'Deck, number':'Deck';
  const literals=values.map(value=>'parseId<'+type+'>('+JSON.stringify(value)+')');
  const source=toggle.replace('tags: string[]','tags: Id<'+type+'>[]')
    .replace('["night"]','['+literals.join(', ')+']');
  return 'type Deck = { id: Id<'+type+'> }\n'+source+keyed+'\n'+
    '        text formatId(id) testId=`row-${formatId(id)}`\n';
}

const dir='build/id-list-web', app=dir+'/app.contract';
mkdirSync(dir,{recursive:true});
writeFileSync(dir+'/app.json',JSON.stringify({app:{id:'dev.exact.fixture',name:'Fixture'}}));
const key='exact:persist:v1:dev.exact.fixture:tags';
const rows=async (page,values)=>{
  assert.deepEqual(await page.locator('[data-testid^="row-"]').evaluateAll(items=>
    items.map(node=>[node.dataset.testid,node.textContent])),values.map(id=>['row-'+id,String(id)]));
};
const pixels=await contractPixels();
try {
  for (const [kind,values,other,wrong] of [
    ['string',['007','7'],['08','008','9'],7],
    ['number',[-3,7],[8,0,-2],'7'],
  ]) {
    writeFileSync(app,fixture(kind,values));
    const rust=checkWeb(cli,app,true);
    assert.ok(rust.accepted,kind);
    execFileSync('make',['-s','web','APP='+app],{stdio:'inherit'});
    await pixels.compare('id-list-web/'+kind,rust.html,readFileSync('build/web/index.html'),rust.assets,
      page=>rows(page,[]),async (page,snapshot)=>{
        const stored=()=>page.evaluate(key=>JSON.parse(localStorage.getItem(key)),key);
        const seed=value=>page.evaluate(([key,value])=>localStorage.setItem(key,JSON.stringify(value)),[key,value]);
        const toggle=()=>page.getByRole('button',{name:'Toggle'}).click({timeout:15000});
        await toggle();
        await rows(page,values);
        assert.deepEqual(await stored(),values);
        await snapshot('selected');
        await page.reload();
        await rows(page,values);
        await snapshot('restored');
        await toggle();
        await rows(page,[]);
        assert.deepEqual(await stored(),[]);
        await snapshot('cleared');
        // A single wrong carrier invalidates the whole persisted array.
        await seed([values[0],wrong]);
        await page.reload();
        await rows(page,[]);
        await snapshot('invalid');
        await seed(other);
        await page.reload();
        await rows(page,other);
        await snapshot('replaced');
      });
    console.log('PASS ID list',kind);
  }
  // Hold both GETs through the empty frame. No external service is used.
  writeFileSync(app,readFileSync('tests/id-list-requests.contract'));
  const rust=checkWeb(cli,app,true);
  assert.ok(rust.accepted);
  execFileSync('make',['-s','web','APP='+app],{stdio:'inherit'});
  let release,posts;
  await pixels.compare('id-list-web/requests',rust.html,readFileSync('build/web/index.html'),rust.assets,
    null,async (page,snapshot)=>{
      release();
      const visible=text=>page.getByText(text,{exact:true}).waitFor({timeout:15000});
      await visible('71,-2,0');
      await visible('42,0');
      await visible('042,42');
      await snapshot('loaded');
      await page.getByRole('button',{name:'Save'}).click({timeout:15000});
      await visible('43,-7');
      assert.deepEqual(posts,[{ids:[71,-2,0],labels:['042']}]);
      await snapshot('saved');
    },async page=>{
      const ready=new Promise(resolve=>{release=resolve});
      posts=[];
      await page.route('https://requests.example/**',async route=>{
        await ready;
        const path=new URL(route.request().url()).pathname;
        if (path==='/ids') return route.fulfill({json:[71,-2,0]});
        if (path==='/shelf') return route.fulfill({json:{ids:[42,0],labels:['042','42']}});
        if (path!=='/write') return route.abort();
        posts.push(route.request().postDataJSON());
        return route.fulfill({json:[43,-7]});
      });
    });
  console.log('PASS ID list requests');
} finally { await pixels.close(); }
