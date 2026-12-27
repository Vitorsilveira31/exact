// Replay the opening-item and replacement sequences from
// web/tests/commit-windows/dialog-staging.mjs with the C23 Web host.
import assert from 'node:assert/strict';

export async function boundDialogs(check) {
  for (const name of ['mounted','next']) {
    await check('commit-windows/dialog-'+name+'/app',async (get,page)=>{
      const press=id=>get(id).evaluate(el=>el.click());
      const state=()=>page.evaluate(()=>[
        document.querySelector('[data-testid=remove]').matches(':modal'),
        document.querySelector('[data-testid=result]').textContent,
        document.activeElement.dataset.testid,
      ]);
      const cancel=async asked=>{
        await press('cancel');
        await page.waitForFunction(n=>document.querySelector('[data-testid=result]').textContent.split(' ')[1].length===n,asked);
        return state();
      };
      await press('ask');
      assert.deepEqual(await state(),[true,'A ','cancel']);
      assert.equal(await get('remove').getAttribute('closedby'),'any');
      assert.deepEqual(await cancel(1),[true,'B A','cancel']);
      assert.deepEqual((await cancel(2)).slice(0,2),[false,'- AB']);
      await press('ask');
      await get('confirm').focus();
      await press('replace');
      assert.deepEqual(await state(),[true,'C AB','cancel']);
      assert.deepEqual((await cancel(3)).slice(0,2),[false,'- ABC']);
      await press('ask');
      await page.evaluate(()=>{
        const by=id=>document.querySelector('[data-testid='+id+']');
        by('confirm').focus();
        by('dismiss').click();
        if (!by('remove').hasAttribute('data-exact-closing')) throw Error('No exit');
        by('replace').click();
      });
      assert.deepEqual(await state(),[true,'C ABC','cancel']);
      assert.equal(await get('remove').getAttribute('data-exact-closing'),null);
      assert.deepEqual((await cancel(4)).slice(0,2),[false,'- ABCC']);
    },'web/tests');
  }
  await check('commit-windows/dialog-rows/app',async (get,page)=>{
    const press=id=>get(id).first().evaluate(el=>el.click());
    const read=()=>get('result').textContent();
    const ask=async ()=>{
      await press('ask');
      assert.ok(await get('remove').evaluate(el=>el.matches(':modal')));
    };
    const close=async id=>{
      await get('remove').evaluate(el=>{
        window.closedDialog=false;
        el.addEventListener('close',()=>{ window.closedDialog=true; },{once:true});
      });
      if (id==='escape') await page.keyboard.press('Escape');
      else await press(id);
      await page.waitForFunction(()=>window.closedDialog);
      return read();
    };
    await ask();
    await press('select');
    assert.equal(await get('title').textContent(),'Delete A?');
    assert.equal(await get('remove').getAttribute('closedby'),'closerequest');
    assert.equal(await get('remove').getAttribute('aria-label'),null);
    assert.equal(await close('confirm'),'B - B 1');
    await page.reload();
    await ask();
    await press('select');
    await press('external');
    assert.equal(await close('confirm'),'B - B 1');
    await page.reload();
    await ask();
    assert.equal(await close('cancel'),'A - AB 1');
    await ask();
    await press('block');
    await get('remove').evaluate(el=>el.requestClose());
    assert.equal(await read(),'A A AB 1');
    assert.equal(await close('escape'),'A - AB 2');
    for (const count of [2,3]) {
      await ask();
      await page.evaluate(confirmed=>{
        const by=id=>document.querySelector('[data-testid='+id+']');
        window.closedItems=[];
        const capture=()=>{
          window.closedItems.push(by('result').textContent);
          if (window.closedItems.length===2) by('remove').removeEventListener('close',capture);
        };
        by('remove').addEventListener('close',capture);
        if (confirmed) by('confirm').click();
        by('replace').click();
        if (!by('remove').matches(':modal') || by('title').textContent!=='Delete B?') throw Error('No replacement');
        by('cancel').click();
      },count===3);
      await page.waitForFunction(()=>window.closedItems.length===2);
      const events=await page.evaluate(()=>window.closedItems);
      assert.deepEqual(events,['A B AB '+count,'A - AB '+(count+1)]);
    }
    await ask();
    assert.equal(await close('dismiss'),'A - AB 4');
  },'web/tests');
}
