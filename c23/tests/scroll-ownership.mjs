import assert from 'node:assert/strict';

// Mirror web/tests/routes/scroll-ownership.mjs. Use DOM activation so that
// the browser does not reveal the button before the navigation commits.
export async function savedAddress(check) {
  await check('routes/scroll-ownership/saved-same-address',async (get,page)=>{
    async function click(id,path) {
      const [address,route,y]=await page.evaluate(async id=>{
        document.querySelector('[data-testid="'+id+'"]').click();
        await new Promise(done=>requestAnimationFrame(()=>requestAnimationFrame(done)));
        return [location.pathname,document.querySelector('[data-testid="route"]').textContent,scrollY];
      },id);
      assert.deepEqual([address,route,y],[path,path,0]);
    }
    const visit=()=>page.evaluate(()=>{
      const entry=navigation.currentEntry;
      return [entry.key,entry.getState().router.stack.at(-1)[0]];
    });
    await click('save','/');
    await click('push','/a');
    const first=await visit();
    await page.evaluate(()=>window.scrollTo({top:600,behavior:'instant'}));
    assert.equal(await page.evaluate(()=>scrollY),600);
    await click('other','/other');
    await click('push','/a');
    const second=await visit();
    assert.notEqual(second[0],first[0]);
    assert.notEqual(second[1],first[1]);
  },'web/tests');
}

export async function splitAddress(check) {
  await check('routes/scroll-ownership/fallback-back',async (get,page)=>{
    const root=page.url();
    await page.addInitScript(()=>history.replaceState(null,'','/first'));
    for (const [width,action,offset,path] of [[900,'back',500,'/'],[500,'back',0,'/'],
      [900,'replace-after-back',0,'/?q=next']]) {
      await page.setViewportSize({width:900,height:850});
      await page.goto(root);
      await page.waitForFunction(()=>document.querySelector('[data-testid="route"]')?.textContent==='/first');
      await page.setViewportSize({width,height:850});
      const result=await page.evaluate(async action=>{
        const node=id=>document.querySelector('[data-testid="'+id+'"]:not([inert] *)');
        const settle=()=>new Promise(done=>requestAnimationFrame(()=>requestAnimationFrame(done)));
        await settle();
        const list=document.querySelector('[data-testid="list-scroll"]');
        const shown=getComputedStyle(list).visibility==='visible';
        list.scrollTop=500;
        node('shared-scroll').scrollTop=320;
        node('detail-scroll').scrollTop=420;
        scrollTo(0,600);
        const y=scrollY;
        node(action).click();
        await settle();
        return [shown,list.isConnected,y,scrollY,list.scrollTop,node('shared-scroll').scrollTop,
          location.pathname+location.search,node('route').textContent];
      },action);
      assert.deepEqual(result,[width>=900,true,600,0,offset,0,path,path]);
    }
  },'web/tests');
}
