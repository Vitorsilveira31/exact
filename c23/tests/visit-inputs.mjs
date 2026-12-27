import assert from 'node:assert/strict';

// Exercise the original read-only screen in web/tests/visit-inputs-browser.test.mjs.
// Serve just the generated document and intercept every source request.
export async function visitInputs(check) {
  await check('fixtures/visit-inputs/results/app',async (get,page,body)=>{
    const terms=[];
    await page.route('https://views.invalid/results**',route=>
      route.fulfill({body,contentType:'text/html'}));
    await page.route('https://requests.example/**',route=>{
      const request=new URL(route.request().url());
      assert.equal(request.pathname,'/hits');
      const term=request.searchParams.get('q');
      terms.push(term);
      return route.fulfill({headers:{'Access-Control-Allow-Origin':'*'},
        contentType:'application/json',body:JSON.stringify(term==='sea' ? 'Sea' : term)});
    });
    async function answer(draft,hits) {
      assert.equal(await get('draft-1').textContent(),draft);
      await get('hits-1').filter({hasText:hits}).waitFor();
      assert.equal(await get('hits-1').textContent(),hits);
    }
    await page.goto('https://views.invalid/results?q=sea');
    await answer('sea','Sea');
    assert.deepEqual(terms,['sea']);
    await page.goto('https://views.invalid/');
    await get('open').click();
    await answer('all','all');
    assert.deepEqual(terms,['sea','all']);
    await page.goto('https://views.invalid/results?q=%20caf%C3%A9+%26%20');
    await answer(' café+& ','café+&');
    assert.deepEqual(terms,['sea','all','café+&']);
  },'web/tests');
}
