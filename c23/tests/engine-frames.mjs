// Publish every isolated engine fixture accepted by the upstream Web
// compiler, including non-app file names. Keep compiler and pixel totals
// separate, since acceptance alone cannot establish a working build.
import assert from 'node:assert/strict';
import {execFileSync} from 'node:child_process';
import {readFileSync,readdirSync,writeFileSync,mkdirSync,copyFileSync} from 'node:fs';
import {checkWeb} from './contract-reference.mjs';
import {contractPixels} from './contract-pixels.mjs';

const cli=process.env.RUST_EXACT;
if (!cli) throw Error('Set RUST_EXACT to the original CLI');
const root='../engine/', dir='build/engine-input', app=dir+'/app.contract';
const list=process.argv.includes('--list');
const selected=process.argv.slice(2).filter(s=>s!=='--list');
const clicks=new Map([
  ['core-plan/tests/fixtures/grid-lines.contract',['apply']],
  ['core-engine/tests/fixtures/nested-reveal.contract',['jump','nearest']],
  ['core-engine/tests/layout_env_1245/grouped/diary.contract',['next']],
  ['core-products/fixtures/optional-footer.contract',['choose-2','choose-1']],
  ['core-products/fixtures/grouped-button.contract',['toggle','send']],
  ['core-products/fixtures/any-expression.contract',['More','More','More']],
  ['core-plan/tests/fixtures/display-length.contract',['Toggle','Toggle']],
]);
// Unpainted boxes can produce identical PNGs even when a layout command
// was lost. Check the positions used by the upstream engine tests too.
async function geometry(page,id) {
  if (id==='jump' || id==='nearest') {
    for (const [key,want] of [['across',[95,0]],['inner',[0,160]],['outer',[0,220]]]) {
      const got=await page.getByTestId(key).evaluate(el=>[el.scrollLeft,el.scrollTop]);
      assert.deepEqual(got,want,key+' after '+id);
    }
  }
  if (id==='apply') {
    const rects=await page.getByTestId(id).evaluate(button=>{
      const grid=button.previousElementSibling;
      const {x,y}=grid.getBoundingClientRect();
      return Array.from(grid.children,el=>{
        const rect=el.getBoundingClientRect();
        return [rect.left-x,rect.top-y,rect.width,rect.height];
      });
    });
    assert.deepEqual(rects,[[200,0,20,30],[200,30,20,30],[100,30,60,20]]);
  }
}
function interactions(name) {
  if (name==='core-engine/tests/fixtures/interest-copies.contract') return async (page,shot)=>{
    page.setDefaultTimeout(3000);
    for (const id of ['First','Second','Third','Fourth']) {
      await page.getByTestId(id).hover();
      await page.getByTestId('tip'+id).and(page.locator(':popover-open')).waitFor();
      await shot(id);
    }
  };
  if (clicks.has(name)) return async (page,shot)=>{
    page.setDefaultTimeout(3000);
    for (const [index,id] of clicks.get(name).entries()) {
      const target=/^[A-Z]/.test(id) ? page.getByRole('button',{name:id,exact:true}) : page.getByTestId(id);
      await target.click();
      await page.evaluate(()=>new Promise(done=>requestAnimationFrame(()=>requestAnimationFrame(()=>done()))));
      await geometry(page,id);
      await shot(id+'-'+index);
    }
  };
}
const files=readdirSync(root,{recursive:true}).filter(f=>f.endsWith('.contract')).sort();
for (const name of selected) if(!files.includes(name)) throw Error('Unknown file '+name);
const pixels=list?null:await contractPixels();
mkdirSync(dir,{recursive:true});
writeFileSync(dir+'/app.json',JSON.stringify({app:{id:'dev.exact.fixture',name:'Fixture'}}));
execFileSync('make',['-s','build/contract'],{stdio:'inherit'});
let same=0, accepted=0, refused=0, extra=0, actions=0;
try {
  for (const name of selected.length?selected:files) {
    const path=root+name;
    const status=checkWeb(cli,path,false,'build/contract');
    if(status.rust) {
      if (status.c) ++refused;
      else {++extra;console.log('C23 ONLY',name,status.rust);}
      continue;
    }
    ++accepted;
    if(status.c) {console.error('REFUSED',name,status.c);continue;}
    if(list) {console.log('ACCEPTED',name);++same;continue;}
    try {
      const rust=checkWeb(cli,path,true);
      copyFileSync(path,app);
      execFileSync('make',['-s','web','APP='+app],{stdio:'pipe'});
      const body=readFileSync('build/web/index.html');
      const sequence=interactions(name);
      await pixels.compare('engine/'+name,rust.html,body,rust.assets,null,sequence);
      if (sequence) actions+=clicks.get(name)?.length ?? 4;
      ++same;
      console.log('PASS',name);
    } catch(error) {
      const reason=error.stderr?.toString()||error.message;
      console.error('FAILED',name,reason.replace(/\s+/g,' ').slice(0,240));
    }
  }
  // In isolation "corner.card" is unknown. Run the same source again
  // with its real adjacent design in a different directory.
  const alias='core-products/fixtures/length-alias/app.contract';
  if (!list && (!selected.length || selected.includes(alias))) {
    const rust=checkWeb(cli,root+alias,true);
    const design='build/engine-design/';
    mkdirSync(design,{recursive:true});
    for (const file of ['app.contract','app.forma'])
      copyFileSync(root+alias.replace('app.contract',file),design+file);
    copyFileSync(dir+'/app.json',design+'app.json');
    execFileSync('make',['-s','web','APP='+design+'app.contract'],{stdio:'inherit'});
    await pixels.compare('engine/design/length-alias',rust.html,readFileSync('build/web/index.html'),rust.assets);
    console.log('PASS length-alias with its original app.forma (separate from isolated files)');
  }
} finally {await pixels?.close();}
console.log('Rust accepted',accepted,list?'C23 accepted':'identical first frames',same,'additional frames',actions,
            'both refused',refused,'C23 only',extra);
if (same!==accepted || extra || (!selected.length &&
    (files.length!==93 || accepted!==67 || !list && actions!==17))) process.exitCode=1;
