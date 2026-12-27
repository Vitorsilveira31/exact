import assert from 'node:assert/strict';

export async function atomPress(check) {
  async function exercise(page,snapshot) {
    const ann=page.getByRole('button',{name:'Ann',exact:true});
    assert.deepEqual(await ann.evaluate(n=>[n.dataset.exactAtom,n.tabIndex,n.parentElement.textContent,
      JSON.parse(n.dataset.exactAtomPress)]),['person',0,'Ask Ann.',['person','[Ann](ref:1)','ref:1',4,16]]);
    const address=page.url();
    for (const key of ['click','Space','Enter']) {
      if (key!=='click') await page.reload();
      await ann.evaluate(el=>{
        window.bubbled=[];
        for (const type of ['click','keydown'])
          el.parentElement.parentElement.addEventListener(type,e=>bubbled.push(e.type));
      });
      if (key==='click') await ann.click({modifiers:['Shift']});
      else await ann.press(key);
      assert.equal(await page.getByText('ref:1',{exact:true}).count(),1);
      assert.equal(page.url(),address);
      assert.deepEqual(await page.evaluate(()=>bubbled),[]);
      if (snapshot) await snapshot(key);
    }
  }
  await check('fixtures/atom-press',(_,page)=>exercise(page),'web/tests',null,null,exercise);
}
