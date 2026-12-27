import assert from 'node:assert/strict';

// Exercise the actual virtualized list and command catalogue, as in
// web/tests/workloads/inbox.mjs. The keyboard owns selection and focus.
export async function inbox(check) {
  async function exercise(page,snapshot) {
    const get=id=>page.getByTestId(id);
    const keys=async (...list)=>{for (const k of list) await page.keyboard.press(k);};
    const expect=async (cursor,count,mode,focus='home')=>{
      assert.deepEqual(await page.evaluate(()=>{
        const text=id=>document.querySelector('[data-testid="'+id+'"]').textContent;
        return [text('cursor'),text('count'),text('mode'),document.activeElement.dataset.testid];
      }),[String(cursor),String(count),mode,focus]);
    };
    await get('thread-0').waitFor();
    await expect(0,200,'Inbox');
    await get('switch').click();
    await keys('End','j','x','j','x','e');
    await expect(99800,198,'Updates');
    await get('thread-99803').waitFor();
    assert.equal(await get('thread-99801').count(),0);
    if (snapshot) await snapshot('archived');
    await keys('z','a');
    assert.equal(await get('checked').textContent(),'200');
    await keys('e');
    await expect(-1,0,'Updates');
    if (snapshot) await snapshot('empty');
    await keys('z','Home','/');
    await page.keyboard.insertText('invoice');
    await expect(50000,40,'Search','query');
    assert.equal(await get('thread-50013').getAttribute('aria-label'),'Invoice #50013');
    if (snapshot) await snapshot('search');
    await get('thread-50013').click();
    await expect(50013,200,'Updates');
    await keys('p');
    await page.keyboard.insertText('Apply label 126');
    assert.equal(await get('winner').textContent(),'Apply label 126');
    await keys('Enter');
    await expect(50013,200,'Updates');
    assert.equal(await get('label').textContent(),'Apply label 126');
    assert.equal(await get('runs').textContent(),'1');
    if (snapshot) await snapshot('command');
    await get('switch').click();
    const rows=get('rows');
    await get('thread-0').waitFor();
    assert.equal(await rows.evaluate(el=>el.scrollHeight),200*36);
    await rows.evaluate(el=>{
      window.initialSlots=new Set(el.querySelectorAll('[aria-posinset]'));
      window.sizes=0;
      const obs=new MutationObserver(entries=>sizes+=entries.length);
      for (const slot of initialSlots) obs.observe(slot,{attributes:true,attributeFilter:['aria-setsize']});
      window.first=el.querySelector('[data-testid=thread-0]');
      first.focus();
      el.scrollTop=3600;
    });
    await get('thread-101').waitFor();
    assert.deepEqual(await get('thread-101').evaluate(el=>[
      document.activeElement===first,first.dataset.testid,initialSlots.has(el.parentElement),sizes
    ]),[true,'thread-0',true,0]);
    assert.ok(await rows.locator('button').count()<24);
    await get('thread-101').click();
    await expect(101,200,'Inbox');
    await get('archive').click();
    await expect(0,199,'Inbox');
    await rows.evaluate(el=>el.scrollTop=1800);
    assert.equal(await get('thread-51').evaluate(el=>el.parentElement.getAttribute('aria-setsize')),'199');
  }
  await check('workloads/inbox',(_,page)=>exercise(page),'web/tests',null,null,exercise,
    {context:{viewport:{width:800,height:720}}});
}
