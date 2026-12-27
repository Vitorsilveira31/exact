import assert from 'node:assert/strict';

// These ordinary rows remain in document order with their siblings.
// Every row shares the same compiled projection but its own text and style.
export async function rangeViews(check) {
  const rows=(n,format)=>Array.from({length:n},(_,i)=>format(i));
  await check('fixtures/list-window/nested',async get=>{
    const lane=get('list-b-todo');
    assert.equal(await lane.getByTestId('row-0').textContent(),'Row 0');
    assert.equal(await get('list-a-done').getByTestId('row-0').textContent(),'Row 0');
    // Scroll using the measured prefix and the estimate for unmounted
    // rows. The twentieth position corresponds to key 20, skipping 19.
    await lane.evaluate(el=>{
      const mounted=el.querySelectorAll('[role=listitem]');
      const last=mounted[mounted.length-1];
      el.scrollTop=last.offsetTop+last.offsetHeight+(19-mounted.length)*64;
    });
    await lane.getByTestId('row-20').waitFor();
    assert.equal(await lane.getByTestId('row-20').getAttribute('aria-posinset'),'20');
    assert.equal(await lane.getByTestId('row-19').count(),0);
    assert.equal(await get('list-b-done').evaluate(el=>el.scrollTop),0);
    await lane.evaluate(el=>el.scrollTop=el.scrollHeight);
    await lane.getByTestId('row-42').waitFor();
    await get('close-second').click();
    assert.equal(await lane.isVisible(),false);
    const first=get('list-a-todo');
    await first.evaluate(el=>el.scrollTop=el.scrollHeight);
    await first.getByTestId('row-83').waitFor();
    assert.equal(await get('list-a-done').evaluate(el=>el.scrollTop),0);
  },'web/tests');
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
    await get('load-8').click();
    assert.equal(await get('ordinary-7').textContent(),'7:false');
    const first=await get('ordinary-0').elementHandle();
    await get('load-64').click();
    assert.equal(await get('ordinary-63').textContent(),'63:false');
    await get('update-list').click();
    assert.equal(await get('ordinary-63').textContent(),'63:true');
    assert.equal(await get('ordinary-0').evaluate((el,original)=>el===original,first),true);
    assert.equal(await get('ordinary-63').evaluate(el=>el.nextElementSibling.dataset.testid),'replace');
    await get('load-8').click();
    assert.equal(await get('ordinary-8').count(),0);
    await get('load').click();
    await get('tab-cart').click();
    assert.equal(await get('retained').count(),1024);
    assert.equal(await get('retained').last().textContent(),'1023');
    await get('tab-search').click();
    assert.deepEqual(await scroller.allTextContents(),rows(32,String));
    await get('push-product').filter({visible:true}).click();
    assert.equal(await get('retained').count(),1024);
  },'web/tests');
  await check('fixtures/turn-focus',async get=>{
    await get('load-64').click();
    assert.deepEqual(await get('retained').allTextContents(),rows(64,String));
    await get('load-8').click();
    assert.deepEqual(await get('retained').allTextContents(),rows(8,String));
  },'web/tests');
  await check('fixtures/turn-refusal',async get=>{
    await get('refuse').filter({visible:true}).click();
    assert.equal(await get('count').filter({visible:true}).textContent(),'0');
    await get('accept').filter({visible:true}).click();
    assert.equal(await get('count').filter({visible:true}).textContent(),'2');
  },'web/tests');
  await check('workloads/board',async get=>{
    await get('load').click();
    assert.equal(await get('tile-4095').textContent(),'4095');
    await get('tile-4095').click();
    assert.equal(await get('selected').textContent(),'4095');
    await get('shrink').click();
    assert.equal(await get('tile-64').count(),0);
    await get('tile-63').click();
    assert.equal(await get('selected').textContent(),'63');
  },'web/tests');
}
