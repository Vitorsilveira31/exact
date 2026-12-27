import assert from 'node:assert/strict';

// These ordinary rows remain in document order with their siblings.
// Every row shares the same compiled projection but its own text and style.
export async function rangeViews(check) {
  const rows=(n,format)=>Array.from({length:n},(_,i)=>format(i));
  await check('workloads/reflow',async (get,page)=>{
    const cells=get('content').locator(':scope > *');
    assert.equal(await cells.count(),48);
    const end=cells.last();
    const height=async ()=>(await end.boundingBox()).height;
    const narrow=await height();
    await page.setViewportSize({width:780,height:810});
    await page.waitForFunction(()=>document.querySelector('[data-testid=layout]').textContent==='Wide');
    assert.ok(await height()<narrow);
    await get('draft').fill('larger font');
    assert.equal(await get('preview').textContent(),'larger font');
    assert.equal(await end.evaluate(el=>getComputedStyle(el).fontSize),'24px');
    assert.match(await end.textContent(),/東京/);
  },'web/tests');
  await check('route-loading/search/app',async get=>{
    const expected=rows(64,i=>'Row '+i);
    assert.deepEqual(await get('result').allTextContents(),expected);
    await get('search').fill('Blue');
    await get('pick').click();
    assert.equal(await get('log').textContent(),'Blue/');
    assert.deepEqual(await get('result').allTextContents(),expected);
  },'web/tests');
  await check('routes/history-restore',async get=>{
    const expected=rows(24,String);
    assert.deepEqual(await get('extent-row').allTextContents(),expected);
    await get('rows').click();
    assert.equal(await get('extent-row').count(),0);
    await get('rows').click();
    assert.deepEqual(await get('extent-row').allTextContents(),expected);
    assert.equal((await get('extent-row').last().boundingBox()).height,70);
  },'web/tests');
  await check('routes/history-commits',async get=>{
    const retained=n=>rows(24,i=>i+':'+n);
    assert.deepEqual(await get('retained').allTextContents(),retained(0));
    await get('bump').click();
    assert.deepEqual(await get('retained').allTextContents(),retained(1));
    await get('push').click();
    assert.equal(await get('route').textContent(),'/detail');
    await get('back').click();
    assert.equal(await get('route').textContent(),'/');
    assert.deepEqual(await get('retained').allTextContents(),retained(2));
  },'web/tests');
  await check('workloads/routes',async get=>{
    for (const n of [1,2]) {
      await get('open').click();
      assert.equal(await get('depth').textContent(),String(n+1));
      assert.equal(await get('route').textContent(),'/items/'+n);
      assert.match(await get('detail').textContent(),new RegExp('Item '+n+', row 31$'));
    }
    await get('close').click();
    assert.match(await get('detail').textContent(),/Item 1, row 31$/);
  },'web/tests');
  await check('routes/history',async get=>{
    const scroller=get('list-scroller').filter({visible:true}).locator(':scope > *');
    assert.deepEqual(await scroller.allTextContents(),rows(32,String));
    await get('tab-search').click();
    assert.deepEqual(await scroller.allTextContents(),rows(32,String));
  },'web/tests');
}
