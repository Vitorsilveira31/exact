import assert from 'node:assert/strict';

// Exercise the original document from turn-reply-browser.test.mjs, with
// both shared readers and the detail-specific reader present together.
export async function replyVisits(check) {
  await check('fixtures/reply-visits',async (get,page,body)=>{
    let size,deliver;
    const requests=[];
    const origin='http://127.0.0.1';
    await page.route(origin+'/**',route=>{
      const {pathname}=new URL(route.request().url());
      if (pathname==='/') return route.fulfill({body,contentType:'text/html'});
      requests.push(pathname);
      if (pathname==='/answers/catalogue')
        return route.fulfill({json:{rows:Array.from({length:size},(_,i)=>i)}});
      if (pathname==='/answers/detail') { deliver=route; return; }
      return route.abort();
    });
    const labels=['First','Second'];
    const shared=id=>get('shared-'+id).getByTestId('shared-answer').allTextContents();
    for (size of [8,64,512]) {
      requests.length=0;
      deliver=null;
      await page.goto(origin+'/');
      const note=get('note-0');
      await note.fill('Kept');
      assert.equal(await page.locator('[data-testid^="note-"]').count(),size);
      assert.deepEqual(await shared('home'),['Old']);
      await note.evaluate(el=>{el.acceptedBeforeReply=true});
      const asked=page.waitForRequest(origin+'/answers/detail');
      await get('open').click();
      await asked;
      await page.waitForURL(origin+'/detail');
      assert.equal(await get('status').textContent(),'Waiting');
      assert.equal(await note.evaluate(el=>!!el.closest('[inert]')),true);
      assert.deepEqual(await shared('homeDetail'),['Old']);
      await deliver.fulfill({json:{labels}});
      await get('status').filter({hasText:'Ready'}).waitFor();
      assert.deepEqual(await get('answer').allTextContents(),labels);
      assert.deepEqual(await shared('homeDetail'),labels);
      await page.goBack();
      await page.waitForURL(origin+'/');
      assert.equal(await note.inputValue(),'Kept');
      assert.equal(await note.evaluate(el=>!!el.closest('[inert]')),false);
      assert.equal(await note.evaluate(el=>el.acceptedBeforeReply),true);
      assert.deepEqual(await shared('home'),labels);
      assert.deepEqual(requests,['/answers/catalogue','/answers/detail']);
    }
  },'web/tests');
}
