import assert from 'node:assert/strict';

// A write survives its editor. A new mount observes only its own responses.
// This is the save/reopen sequence from routed-input-mutation-browser.test.mjs.
export async function conditionalEditor(check) {
  await check('routes/conditional-editor',async (get,page)=>{
    const title=page.getByRole('textbox',{name:'Title'});
    const click=name=>page.getByRole('button',{name,exact:true}).click();
    const status=async value=>{
      await get('status').filter({hasText:value}).waitFor();
      assert.equal(await get('status').textContent(),value);
    };
    const save=async text=>{
      await title.fill(text);
      await click('Save');
      await status('true|false|empty');
      assert.equal(await page.getByRole('button',{name:'Save'}).isDisabled(),true);
    };
    const reopen=async ()=>{
      await click('Edit');
      assert.equal(await title.count(),0);
      await click('Edit');
      assert.equal(await title.inputValue(),'');
      await status('false|false|empty');
    };
    const answer=(i,status,ok)=>page.evaluate(async ([i,status,ok])=>{
      saves[i].reply(Response.json({ok},{status}));
      await new Promise(done=>requestAnimationFrame(()=>requestAnimationFrame(done)));
    },[i,status,ok]);
    for (const success of [true,false]) {
      if (!success) await page.reload();
      await save('A');
      await reopen();
      await save('B');
      assert.deepEqual(await page.evaluate(()=>saves.map(s=>[s.title,s.signal.aborted])),
        [['A',false],['B',false]]);
      await answer(0,success?200:500,true);
      assert.equal(await title.inputValue(),'B');
      await status('true|false|empty');
      await answer(1,success?500:200,true);
      if (success) {
        await status('false|true|empty');
        assert.equal(await title.inputValue(),'retry');
        await reopen();
      } else {
        await title.waitFor({state:'detached'});
        await click('Edit');
      }
      await save('C');
      await answer(2,200,false);
      await status('false|false|false');
      await reopen();
      await save('D');
      await click('Clear');
      await status('false|false|empty');
      assert.equal(await page.evaluate(()=>saves[3].signal.aborted),true);
    }
  },'web/tests',page=>page.addInitScript(()=>{
    window.saves=[];
    window.fetch=(url,{signal,body,method})=>new Promise((reply,reject)=>{
      if (String(url)!=='https://example.invalid/notes' || method!=='POST')
        return reject(Error('Unexpected save destination'));
      saves.push({signal,title:JSON.parse(body).title,reply});
    });
  }));
}
