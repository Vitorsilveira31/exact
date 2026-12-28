// Project the original host test inputs into Web. Each test exercises the
// browser publisher, not the native host that contributed the input.
import assert from 'node:assert/strict';
import {execFileSync} from 'node:child_process';
import {readFileSync,writeFileSync,mkdirSync,copyFileSync} from 'node:fs';
import {checkWeb} from './contract-reference.mjs';
import {contractPixels} from './contract-pixels.mjs';

const cli=process.env.RUST_EXACT;
if (!cli) throw Error('Set RUST_EXACT to the original CLI');
const dir='build/host-input',app=dir+'/app.contract';
const cases={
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
const selected=process.argv.slice(2);
for (const key of selected) if (!(key in cases)) throw Error('Unknown file '+key);
mkdirSync(dir,{recursive:true});
writeFileSync(dir+'/app.json',JSON.stringify({app:{id:'dev.exact.fixture',name:'Fixture'}}));
const pixels=await contractPixels();
let passed=0,frames=0;
try {
  for (const name of selected.length?selected:Object.keys(cases)) {
    try {
      const path='../'+name;
      copyFileSync(path,app);
      execFileSync('make',['-s','web','APP='+app],{stdio:'pipe'});
      const rust=checkWeb(cli,path,true);
      assert.equal(rust.accepted,true);
      let extra=0;
      const sequence=cases[name] && (async (page,shot)=>{
        page.setDefaultTimeout(3500);
        await cases[name](page,async label=>{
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
} finally {await pixels.close();}
console.log(passed,'host Contracts in Chromium,',frames,'identical frames');
