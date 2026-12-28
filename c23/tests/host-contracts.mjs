// Project the original host test inputs into Web. Each test exercises the
// browser publisher, not the native host that contributed the input.
import assert from 'node:assert/strict';
import {execFileSync} from 'node:child_process';
import {readFileSync,writeFileSync,mkdirSync,copyFileSync,readdirSync} from 'node:fs';
import {checkWeb} from './contract-reference.mjs';
import {contractPixels} from './contract-pixels.mjs';
import {controls} from './control-sequence.mjs';
import {hold} from './hold-sequence.mjs';

const cli=process.env.RUST_EXACT;
if (!cli) throw Error('Set RUST_EXACT to the original CLI');
const dir='build/host-input',app=dir+'/app.contract';
async function windows(page,shot) {
  // Record the browser's arguments and focus attempts without leaving the
  // test origin. A second reuse must focus the first named window.
  await page.evaluate(()=>{
    window.calls=[];
    window.open=(...args)=>{
      window.calls.push(args);
      return {closed:false,focus(){window.calls.push('focus')},location:{pathname:'/note',search:''}};
    };
  });
  const guarded=await page.getByTestId('fresh').isVisible();
  await page.getByTestId('edit').click();
  await page.getByTestId('count').filter({hasText:'Edits 1'}).waitFor();
  await shot('edited');
  for (const id of [guarded?'fresh':'new','reuse','reuse']) await page.getByTestId(id).click();
  const expected=[['/note','_blank','noopener'],['/note','exact_830db108321a39f6'],'focus','focus'];
  assert.deepEqual(await page.evaluate(()=>window.calls),expected);
  if (guarded) {
    await page.getByTestId('leave').click();
    await page.getByText('Signed out',{exact:true}).waitFor();
    assert.equal(new URL(page.url()).pathname,'/login');
    assert.deepEqual(await page.evaluate(()=>window.calls),expected);
    await shot('signed-out');
  }
}
const cases={
  'host/linux/tests/desktop/workspace.contract':null,
  'host/linux/tests/split-live.contract':null,
  'host/linux/trials/gtk/drawer.contract':null,
  'host/linux/trials/gtk/form.contract':null,
  'host/linux/trials/gtk/grid.contract':null,
  'host/linux/trials/gtk/message.contract':null,
  'host/linux/trials/gtk/sheet.contract':null,
  'host/linux/trials/gtk/swipe.contract':null,
  'android/hybrid/tests/fixtures/list-placement/app.contract':null,
  'android/session/tests/fixtures/static-text.contract':null,
  'host/linux/trials/gtk/scroll.contract':async (page,shot)=>{
    const select=async (id,value)=>{
      await page.getByTestId(id).click();
      assert.equal(await page.getByTestId('status').innerText(),'Selected: '+value);
      await shot(id);
    };
    await select('volume-1',1);
    await page.getByTestId('port').evaluate(el=>el.scrollTop=160);
    await page.getByText('Scrolled',{exact:true}).waitFor();
    await shot('scrolled');
    await page.getByTestId('jump').click();
    // The fixture sets testId on the row but supplies no DOM id.
    // The selection changes and the failed lookup leaves the port still.
    assert.equal(await page.getByTestId('status').innerText(),'Selected: 1');
    await shot('jump');
    assert.equal(await page.getByTestId('port').evaluate(el=>el.scrollTop),160);
    await page.getByTestId('port').evaluate(el=>el.scrollTop=0);
    await page.getByText('At top',{exact:true}).waitFor();
    await shot('top');
  },
  'android/hybrid/tests/fixtures/dynamic-colours-demo/app.contract':async (page,shot)=>{
    await page.getByTestId('brand-cta').click();
    await page.getByText('High-Contrast Ink').waitFor();
    await shot('alternate');
    await page.getByLabel('Search').fill('Exact');
    await page.emulateMedia({colorScheme:'dark'});
    await shot('dark');
  },
  'host/linux/trials/gtk/controls.contract':controls,
  'host/linux/trials/gtk/hold.contract':hold,
  'host/linux/tests/desktop/windows.contract':windows,
  'host/linux/tests/desktop/guarded.contract':windows,
  'android/hybrid/tests/fixtures/multi-window/app.contract':async (page,shot)=>{
    await page.getByTestId('sign-out').click();
    await page.getByText('Please Sign In',{exact:true}).waitFor();
    assert.equal(new URL(page.url()).pathname,'/login');
    await shot('login');
  },
  'host/linux/tests/split.contract':async (page,shot)=>{
    for (const [id,path] of [['list','/item'],['close','/']]) {
      await page.getByTestId(id).click();
      assert.equal(new URL(page.url()).pathname,path);
      await shot(id);
    }
  },
  'host/linux/tests/desktop/disclosure.contract':async (page,shot)=>{
    const summary=label=>page.locator('summary').filter({hasText:label});
    const button=name=>page.getByRole('button',{name,exact:true});
    const note=page.getByLabel('Note',{exact:true});
    const turns=n=>page.getByText(n+' turns',{exact:true}).waitFor();
    await summary('Add note').click();
    await turns(1);
    await note.fill('Draft');
    await shot('note');
    await button('Flip').click();
    await note.waitFor({state:'hidden'});
    await turns(1);
    await summary('Add note').click();
    await turns(2);
    assert.equal(await note.inputValue(),'Draft');
    await page.getByLabel('Agree',{exact:true}).check();
    assert.equal(await page.getByText('Content',{exact:true}).isVisible(),false);
    await shot('checkbox');
    await summary('Terms').click();
    await page.getByLabel('Deep').fill('Nested');
    await shot('nested');
    await summary('Inner').click();
    await page.getByText('Content',{exact:true}).waitFor({state:'hidden'});
    await summary('Shut').click();
    await turns(12);
    assert.equal(await page.getByText('Never').isVisible(),false);
    await shot('refused');
    await button('Stow').click();
    await page.getByLabel('Tip',{exact:true}).waitFor();
    await turns(12);
    await summary('Tips').focus();
    await page.keyboard.press('Enter');
    await turns(112);
    await shot('keyboard');
    await summary('Tips').evaluate(el=>el.parentElement.open=true);
    await turns(212);
    await shot('browser');
  },
  'host/linux/tests/desktop/anchors.contract':async (page,shot)=>{
    for (const id of ['A','B','late','inside']) {
      await page.getByTestId('open-'+id).click();
      await page.getByTestId('item-'+id).waitFor();
      await shot('open-'+id);
      await page.keyboard.press('Escape');
    }
  },
  'android/hybrid/tests/line_height/app.contract':async (page,shot)=>{
    await page.getByLabel('Natural draft').fill('Short');
    assert.equal(await page.getByLabel('Fixed draft').inputValue(),'Short');
    await shot('edited');
  }
};
const list=process.argv.includes('--list');
const selected=process.argv.slice(2).filter(s=>s!=='--list');
const files=['host/linux','android'].flatMap(root=>readdirSync('../'+root,{recursive:true})
  .filter(file=>file.endsWith('.contract') && !file.endsWith('.test.contract') && !file.endsWith('module.contract'))
  .map(file=>root+'/'+file)).sort();
for (const key of [...selected,...Object.keys(cases)]) assert(files.includes(key),'Unknown file '+key);
assert.equal(files.length,34);
mkdirSync(dir,{recursive:true});
writeFileSync(dir+'/app.json',JSON.stringify({app:{id:'dev.exact.fixture',name:'Fixture'}}));
execFileSync('make',['-s','build/contract'],{stdio:'inherit'});
const pixels=list?null:await contractPixels();
let passed=0,frames=0,refused=0;
try {
  for (const name of selected.length?selected:files) {
    try {
      const path='../'+name;
      const status=checkWeb(cli,path,false,'build/contract');
      assert.equal(!status.rust,name in cases,'Rust acceptance changed: '+status.rust);
      assert.equal(!status.c,!status.rust,'Different acceptance: '+JSON.stringify(status));
      if (status.rust) {++refused;continue;}
      if (list) {++passed;continue;}
      copyFileSync(path,app);
      execFileSync('make',['-s','web','APP='+app],{stdio:'pipe'});
      const rust=checkWeb(cli,path,true);
      assert.equal(rust.accepted,true);
      let extra=0;
      const sequence=cases[name] && (async (page,shot)=>{
        page.setDefaultTimeout(3500);
        await cases[name](page,async label=>{
          // The gesture test advances the wall clock explicitly.
          if (cases[name]!==hold)
            await page.evaluate(()=>new Promise(done=>requestAnimationFrame(()=>requestAnimationFrame(()=>done()))));
          await shot(label);
          ++extra;
        });
      });
      await pixels.compare(name,rust.html,readFileSync('build/web/index.html'),rust.assets,null,sequence);
      console.log('PASS',name,1+extra/2);
      frames+=1+extra/2;
      ++passed;
    } catch(error) {
      console.error('FAILED',name,(error.stderr?.toString()||error.message).slice(0,480));
      process.exitCode=1;
    }
  }
} finally {await pixels?.close();}
console.log(passed,'host Contracts matched,',refused,'both refused,',frames,'identical frames');
