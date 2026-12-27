import assert from 'node:assert/strict';
import {shelfSlots} from './shelf-slots.mjs';

// These ordinary rows remain in document order with their siblings.
// Every row shares the same compiled projection but its own text and style.
export async function rangeViews(check) {
  await shelfSlots(check);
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
  const mailReplies=page=>page.route('https://workload.example/note?*',r=>r.fulfill({
    json:{term:new URL(r.request().url()).searchParams.get('q')},
    headers:{'access-control-allow-origin':'*'}
  }));
  async function mailFrames(page,snapshot) {
    await mailReplies(page);
    for (const step of ['pick-173','expand-4','deliver','filter','pick-198','clear']) {
      if (step==='filter' || step==='clear') {
        await page.getByTestId('search').fill(step==='filter' ? '19' : '');
        if (step==='filter') await page.waitForFunction(()=>document.querySelector('[data-testid=remote]').textContent==='19');
      } else {
        // Select offscreen rows without moving the scroll window.
        await page.getByTestId(step).evaluate(el=>el.click());
      }
      await page.evaluate(()=>new Promise(resolve=>requestAnimationFrame(()=>requestAnimationFrame(resolve))));
      await snapshot(step);
    }
  }
  await check('workloads/pressure',async (get,page)=>{
    const ids=()=>get('rows').locator('[data-testid^=row-]').evaluateAll(nodes=>nodes.map(n=>n.dataset.testid));
    const initial=rows(200,i=>'row-'+i), delivered=rows(200,i=>'row-'+(i-1));
    assert.deepEqual(await ids(),initial);
    assert.equal(await get('unread').textContent(),'100');
    await get('start').press('j');
    assert.equal(await get('current').textContent(),'1');
    await get('start').press('k');
    assert.equal(await get('current').textContent(),'0');
    const pick=await get('pick-173').elementHandle();
    await pick.evaluate(el=>el.click());
    await get('expand-4').click();
    assert.equal(await get('row-4').evaluate(el=>el.offsetHeight),64);
    await get('deliver').click();
    assert.deepEqual(await ids(),delivered);
    assert.equal(await get('current').textContent(),'173');
    assert.equal(await get('unread').textContent(),'101');
    assert.equal(await get('pick-173').evaluate((el,old)=>el===old,pick),true);
    await mailReplies(page);
    await get('search').fill('19');
    await page.waitForFunction(()=>document.querySelector('[data-testid=remote]').textContent==='19');
    assert.deepEqual(await ids(),delivered.filter(id=>id.includes('19')));
    await get('pick-198').click();
    assert.equal(await get('current').textContent(),'198');
    await get('search').fill('');
    assert.deepEqual(await ids(),delivered);
    assert.equal(await get('row-4').evaluate(el=>el.offsetHeight),64);
  },'web/tests',undefined,undefined,mailFrames);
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
