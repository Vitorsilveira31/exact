import assert from 'node:assert/strict';

// A virtual shelf reuses its position in the DOM, but every nested button
// and slotted child must use the current key (viewport-composition-browser).
export async function shelfSlots(check) {
  await check('fixtures/viewport/shared-shelves',async get=>{
    const list=get('shelves');
    const row=n=>list.locator('[aria-posinset="'+(n+1)+'"]');
    const pick=async n=>{
      const kept=await row(n).getByRole('button',{name:'Book '+n+'.2'}).evaluate(button=>{
        button.click();
        return button.isConnected;
      });
      assert.equal(await get('picked').textContent(),n+'.2');
      assert.equal(kept,true);
      assert.equal(await row(n).getByText('Book '+n+'.4').count(),0);
    };
    await pick(0);
    const slots=await list.evaluateHandle(el=>new Set(el.querySelectorAll('[role=listitem]')));
    assert.equal(await row(13).count(),0);
    for (const n of [13,0]) {
      await list.evaluate((el,y)=>new Promise(done=>{
        el.addEventListener('scroll',()=>requestAnimationFrame(done),{once:true});
        requestAnimationFrame(()=>{el.scrollTop=y});
      }),n*100);
      const books=row(n).locator('[data-testid=books] > *');
      assert.deepEqual(await books.allTextContents(),[1,2,3,4].map(book=>'Book '+n+'.'+book));
      assert.equal(await row(n).evaluate((el,slots)=>slots.has(el),slots),true);
      assert.equal(await row(n).evaluate(el=>el.firstElementChild.offsetHeight),100);
      await pick(n);
    }
  },'web/tests');
}
