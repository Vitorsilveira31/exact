import assert from 'node:assert/strict';

export async function queryWindow(check) {
  await check('route-requests/literal-encoder',async (get,page)=>{
    assert.equal(await get('encoded').textContent(),'x');
    // The fragment retains percent escapes. Encoding the segment a second
    // time must escape the percent sign too. Recreate each cold visit.
    for (const [hash,value] of [['abc','xabc'],['a%20b','xa%2520b'],['a+b','xa%2Bb'],
        ['%E6%BC%A2','x%25E6%25BC%25A2'],['a/b','x'],['a\\b','x']]) {
      await page.goto('https://views.invalid/#'+hash);
      await page.reload();
      assert.equal(await get('encoded').textContent(),value);
    }
  },'web/tests');
  // Same five journeys as web/tests/support/list-window-route-readings.mjs.
  // Use DOM activation so that Playwright does not scroll a button into view.
  await check('fixtures/list-window/query-window',async (get,page)=>{
    const click=async id=>{
      await get(id).evaluate(el=>el.click());
      await page.evaluate(()=>new Promise(done=>requestAnimationFrame(()=>requestAnimationFrame(done))));
    };
    for (const mode of ['filter','keep','drop','jump','link']) {
      if (mode!=='filter') await page.goto('https://views.invalid/');
      const original=await get('page').elementHandle();
      if (mode==='keep' || mode==='drop') {
        await click('anchor');
        assert.equal(await get('fragment').textContent(),'first');
      }
      await page.evaluate(()=>scrollTo(0,410));
      assert.equal(await page.evaluate(()=>scrollY),410);
      const anchored=mode==='jump' || mode==='keep';
      await click(anchored ? 'anchored' : mode==='link' ? 'link' : 'filter');
      assert.equal(new URL(page.url()).search,'?show=new');
      assert.equal(new URL(page.url()).hash,anchored ? '#first' : '');
      assert.equal(await get('filter-value').textContent(),'new');
      assert.equal(await page.evaluate(()=>scrollY),mode==='jump' ? 0 : 410);
      if (mode==='jump') assert.equal(await page.evaluate(()=>document.activeElement.id),'first');
      assert.ok(await original.evaluate(node=>node.isConnected));
      if (mode==='link') {
        await click('revision');
        assert.equal(new URL(page.url()).search,'?rev=new');
        assert.equal(await original.evaluate(node=>node.isConnected),false);
        assert.equal(await page.evaluate(()=>scrollY),0);
      }
      if (mode==='filter') {
        await click('clear');
        assert.equal(new URL(page.url()).search,'');
        assert.equal(await page.evaluate(()=>scrollY),0);
      }
    }
  },'web/tests');
}
