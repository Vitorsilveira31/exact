import assert from 'node:assert/strict';

// The server supplies only the JSON that the original sources declare.
// Keep the collection mounted behind a different tab while editing it.
export async function coveredRows(check) {
  for (const variant of ['members','routed','shared']) {
    const feed=Array.from({length:8},(_,i)=>i);
    let reply=feed;
    await check('fixtures/covered-'+variant,async (get,page)=>{
      const loaded=n=>page.waitForFunction(n=>
        document.querySelector('[data-testid=loaded]')?.textContent===String(n),n);
      await loaded(8);
      if (variant==='members') {
        await get('row-7').click();
        assert.equal(await get('presses').textContent(),'1');
        await get('search').click();
        await get('query').fill('hint');
        await get('remove').click();
        await get('home').click();
        assert.equal(await get('row-0').isVisible(),false);
        await get('row-1').click();
        assert.equal(await get('presses').textContent(),'2');
        await get('search').click();
        await get('restore').click();
        await get('refuse').click();
        await get('home').click();
        assert.equal(await get('row-0').isVisible(),true);
        await get('search').click();
      } else {
        await get('collection').click();
        await get('draft-0').fill('first');
        await get('draft-7').fill('last');
        await get('home').click();
        await get('remove').click();
        await get('collection').click();
        assert.equal(await get('draft-0').isVisible(),false);
        assert.equal(await get('draft-7').inputValue(),'last');
        await get('remove').click();
        assert.equal(await get('draft-0').inputValue(),'');
        await get('detail').click();
        assert.equal(await get('detail-row').isVisible(),true);
        await get('toggle').click();
        assert.equal(await get('detail-row').isVisible(),false);
      }
      reply=feed.slice(0,7);
      await get('reload').click();
      await loaded(7);
      reply=feed;
      await get('reload').click();
      await loaded(8);
      await get(variant==='members'?'home':'collection').click();
      assert.equal(await get('row-7').isVisible(),true);
      if (variant!=='members') assert.equal(await get('draft-7').inputValue(),'');
      reply=Array.from({length:64},(_,i)=>i);
      if (variant==='members') await get('search').click();
      await get('reload').click();
      await loaded(64);
      if (variant==='members') await get('home').click();
      assert.ok(await get('row-63').isVisible());
      if (variant!=='members') {
        await get('draft-63').fill('sixty-three');
        await get('home').click();
        await get('remove').click();
        await get('collection').click();
        assert.equal(await get('draft-63').inputValue(),'sixty-three');
        // Malformed and oversized replies must not create partial rows.
        for (reply of [[0,'1'],[false],{numbers:[0]},Array(65).fill(1)]) {
          const received=page.waitForResponse('https://covered.example/rows/*');
          await get('reload').click();
          await received;
          await page.waitForFunction(()=>document.querySelector('[data-testid=status]')?.textContent==='ready');
          assert.equal(await get('loaded').textContent(),'0');
        }
      }
    },'web/tests',page=>page.route('https://covered.example/rows/*',route=>
      route.fulfill({json:reply,headers:{'Access-Control-Allow-Origin':'*'}})));
  }
}
