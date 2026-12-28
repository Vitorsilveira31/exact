// Upstream supplies these sources as raw string literals in the Rust
// publication test. Exercise the resulting pages in the same browser.
import assert from 'node:assert/strict';
import {readFileSync,writeFileSync,mkdirSync} from 'node:fs';
import {execFileSync} from 'node:child_process';
import {checkWeb} from './contract-reference.mjs';
import {contractPixels} from './contract-pixels.mjs';

const cli=process.env.RUST_EXACT;
if (!cli) throw Error('Set RUST_EXACT to the original CLI');
const source=readFileSync('../web/tests/multi_window_1212.rs','utf8');
const pixels=await contractPixels();
try {
  for (const name of ['with_window','link_window_app']) {
    const start=source.split('let '+name+' = r#"');
    assert.equal(start.length,2);
    const original=start[1].split('"#;')[0];
    const dir='build/window-input/'+name;
    mkdirSync(dir,{recursive:true});
    const path=dir+'/app.contract';
    writeFileSync(path,original);
    writeFileSync(dir+'/app.json',JSON.stringify({app:{id:'dev.exact.fixture',name:'Fixture'}}));
    const rust=checkWeb(cli,path,true);
    execFileSync('make',['-s','web','APP='+path],{stdio:'inherit'});
    const traces=[];
    await pixels.compare('windows/'+name,rust.html,readFileSync('build/web/index.html'),rust.assets,null,async(page,shot)=>{
      page.setDefaultTimeout(4500);
      await page.evaluate(()=>{
        window.calls=[];
        window.open=(path,key)=>{
          window.calls.push([path,key]);
          const url=new URL(path,location.href);
          return {closed:false,location:url,focus(){window.calls.push('focus')}};
        };
      });
      const links=page.locator('a:visible');
      const attrs=await links.evaluateAll(nodes=>nodes.map(el=>[el.target,el.rel,el.dataset.routeWindow]));
      if (name==='with_window') {
        assert.deepEqual(attrs,[['_blank','noopener noreferrer',undefined]]);
        await page.getByText('Pop Out',{exact:true}).click();
        await page.getByText('Pop Settings',{exact:true}).click();
      } else {
        assert.deepEqual(attrs,[['_blank','noopener',undefined],['_blank','nofollow noopener',undefined],['_blank','noopener','reuse']]);
        await links.last().click();
        await links.last().click();
      }
      const trace=await page.evaluate(()=>window.calls);
      traces.push(trace);
      assert.equal(trace[0][0],'/notes/7');
      assert.match(trace[0][1],/^exact_[0-9a-f]{16}$/);
      if (name==='link_window_app') assert.deepEqual(trace.slice(1),['focus','focus']);
      else assert.equal(trace[2][0],'/settings');
      await page.getByText('Go Note',{exact:true}).click();
      await page.getByText('Note 7',{exact:true}).waitFor();
      await shot('note');
    });
    assert.deepEqual(traces[1],traces[0]);
    console.log('PASS',name,'opening, detail, links, window keys and focus');
  }
} finally {await pixels.close();}
