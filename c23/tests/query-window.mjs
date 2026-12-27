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

// Query edits retain the current reading position. A fresh visit starts
// from the authored offset, and Back restores its own three scroll ports.
export async function queryList(check) {
  await check('fixtures/list-window/query',async (get,page,body)=>{
    const start='https://views.invalid/', results='/results/a', origin=[0,0,40,0];
    const frames=()=>page.evaluate(()=>new Promise(done=>requestAnimationFrame(()=>requestAnimationFrame(done))));
    const position=async move=>{
      if (move) await page.evaluate(([y,x,top,list])=>{
        scrollTo(0,y);
        document.querySelector('[data-testid=pane]').scrollTo(x,top);
        document.querySelector('[data-testid=list]').scrollTop=list;
      },move);
      await frames();
      const current=await page.evaluate(()=>{
        const pane=document.querySelector('[data-testid=pane]');
        return [scrollY,pane.scrollLeft,pane.scrollTop,document.querySelector('[data-testid=list]').scrollTop];
      });
      if (move) assert.deepEqual(current,move);
      return current;
    };
    const go=async (action,url)=>{
      if (action==='back') await page.goBack();
      else if (action==='forward') await page.goForward();
      else await get(action).evaluate(el=>el.click());
      const offsets=await position();
      assert.equal(await get('route').textContent(),url);
      assert.equal(page.url(),new URL(url,start).href);
      return offsets;
    };
    for (const edit of ['more','few','guard','push','other','open','rev','bound','reveal','focus','link']) {
      await page.goto(start);
      const home=await position([160,90,130,80]);
      if (edit==='guard') assert.deepEqual(await go('guard','/'),home);
      assert.deepEqual(await go('start',results),origin);
      const before=await position([1200,110,740,['more','few'].includes(edit)?1680:840]);
      if (edit==='guard') {
        assert.deepEqual(await go('guard','/?next=%2Fprivate'),origin);
        assert.deepEqual(await go('back','/'),home);
        continue;
      }
      if (edit==='push') assert.deepEqual(await go('refuse',results),before);
      if (['other','push','open','rev'].includes(edit)) {
        const target=edit==='other'?'/results/b':results;
        const query=edit==='rev'?'?rev=new':'?show=more';
        assert.deepEqual(await go(edit,target+query),origin);
        if (edit==='push') {
          const visits=()=>page.evaluate(()=>navigation.currentEntry.getState().router.stack.map(v=>v[0]));
          const original=await visits();
          assert.equal(new Set(original).size,3);
          const after=await position([900,70,810,920]);
          assert.deepEqual(await go('back',results),before);
          assert.deepEqual(await go('back','/'),home);
          assert.deepEqual(await go('forward',results),before);
          assert.deepEqual(await go('forward',target+query),after);
          assert.deepEqual(await visits(),original);
          assert.deepEqual(await go('back',results),before);
        }
        continue;
      }
      const after=await go(edit,results+'?show='+edit);
      if (edit==='bound') assert.deepEqual(after,[1200,110,120,840]);
      else if (edit==='focus' || edit==='reveal') {
        assert.equal(after[3],840);
        if (edit==='focus') {
          assert.equal(await page.evaluate(()=>document.activeElement.id),'target');
          assert.ok(after[2]>200 && after[2]<=320);
        } else assert.equal(after[2],320);
      } else if (edit==='few') {
        const limits=await page.evaluate(()=>[document.scrollingElement,document.querySelector('[data-testid=pane]'),
          document.querySelector('[data-testid=list]')].map(el=>el.scrollHeight-el.clientHeight));
        assert.deepEqual(after,[limits[0],110,limits[1],limits[2]]);
      } else assert.deepEqual(after,before);
      if (edit==='few' || edit==='more') assert.deepEqual(await go('back','/'),home);
    }
    for (const [filter,row,index] of [['few',3,3],['skip',8,4],['skip',2,2]]) {
      await page.goto(start);
      await go('start',results);
      await position([0,0,40,row*40+12]);
      const after=await go(filter,results+'?show='+filter);
      assert.equal(after[3],index*40+12);
    }
    // Neither a cold URL nor Forward is an authored link activation.
    await page.route(start+'results/**',r=>r.fulfill({contentType:'text/html',body}));
    await page.goto(start+'results/b?show=more');
    assert.equal(await get('route').textContent(),'/results/b?show=more');
  },'web/tests');
  await check('commit-windows/leaving-split/app',async (get,page)=>{
    const source=await import('node:fs');
    const contract=source.readFileSync('../web/tests/commit-windows/leaving-split/app.contract','utf8');
    const content=contract.match(/text "(.{1024,})"/)[1];
    assert.equal(await page.getByText(content,{exact:true}).textContent(),content);
    await get('link').click();
    await get('tip2').evaluate(el=>el.showPopover());
    await get('leave').evaluate(el=>el.click());
    assert.equal(await get('count').textContent(),'1');
    assert.equal(await get('tip2').count(),0);
    await get('enter').click();
    assert.equal(await get('tip2').count(),1);
    await page.goBack();
    assert.equal(await page.getByText(content,{exact:true}).textContent(),content);
  },'web/tests');
}
