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

  // Hold deliveries so a newer request can complete first. Only the
  // generated page and the upstream source URL are available.
  async function screen(name,run) {
    const requests=[];
    let answered=0;
    const next=async term=>{
      const index=answered++;
      const deadline=Date.now()+4000;
      while (!requests[index] && Date.now()<deadline) await Bun.sleep(5);
      const route=requests[index];
      assert.ok(route,'missing request for '+term);
      const url=new URL(route.request().url());
      assert.equal(url.pathname,'/hits');
      assert.equal(url.searchParams.get('q'),term);
      return async text=>{
        await route.fulfill({json:text,headers:{'Access-Control-Allow-Origin':'*'}});
        const response=await route.request().response();
        if (response) await response.finished();
        else assert.ok(route.request().failure());
      };
    };
    await check('fixtures/visit-inputs/'+name+'/app',async (get,page,body)=>{
      await run({get,page,body,next,terms:()=>requests.map(r=>new URL(r.request().url()).searchParams.get('q')),
        text:async (id,value)=>{
          await page.waitForFunction(([id,value])=>document.querySelector('[data-testid="'+id+'"]')?.textContent===value,[id,value]);
        }});
    },'web/tests',page=>page.route('https://requests.example/**',r=>{requests.push(r);}));
  }

  await screen('search',async ({get,page,body,next,text,terms})=>{
    await page.route('https://views.invalid/search**',r=>r.fulfill({body,contentType:'text/html'}));
    await page.goto('https://views.invalid/search?q=plans');
    await (await next('plans'))('Plans');
    await text('hits-1','Plans');
    await page.goto('https://views.invalid/');
    await get('open').click();
    await text('draft-1','');
    await get('input-1').fill('old');
    const old=await next('old');
    await get('input-1').fill('first');
    await (await next('first'))('Notes');
    await text('hits-1','Notes');
    await old('Older');
    await text('hits-1','Notes');
    await get('push-1').click();
    const second=await next('second');
    await get('toggle-2').click();
    await second('Gated');
    await get('input-2').fill('last');
    await text('hits-2','');
    assert.deepEqual(terms(),['plans','old','first','second']);
    await get('toggle-2').click();
    const last=await next('last');
    await page.goBack();
    await text('draft-1','first');
    await text('hits-1','Notes');
    await last('Retired');
    await text('hits-1','Notes');
    assert.deepEqual(terms(),['plans','old','first','second','last']);
    // The same stack position now belongs to a different visit.
    await get('push-1').click();
    await text('draft-3','second');
    await (await next('second'))('New');
    await text('hits-3','New');
  });
  await screen('child',async ({get,page,next,text,terms})=>{
    const all=await next('all');
    await get('input-0').fill('notes ');
    await (await next('notes'))('Notes');
    await all('All');
    await text('hits-0','Notes');
    await get('push-0').click();
    await next('second');
    await page.goBack();
    await text('hits-0','Notes');
    assert.equal(await get('input-0').inputValue(),'notes ');
    assert.deepEqual(terms(),['all','notes','second']);
  });
  await screen('outlet',async ({get,next,text,terms})=>{
    const old=await next('v1');
    await get('show').click();
    await text('draft-0','v2');
    await (await next('v2'))('Current');
    await old('Old');
    await get('show').click();
    await text('hits-0','Current');
    await text('draft-0','v2');
    await get('input-0').fill('edited');
    await (await next('edited'))('Edited');
    await get('outlet').click();
    await get('outlet').click();
    await text('draft-0','edited');
    await text('hits-0','Edited');
    assert.deepEqual(terms(),['v1','v2','edited']);
  });
  await screen('refresh',async ({get,next,terms})=>{
    await (await next('config'))('Ready');
    const old=await next('');
    await get('panel').click();
    const again=await next('config');
    await old('Old');
    await again('Again');
    await (await next(''))('Current');
    assert.deepEqual(terms(),['config','','config','']);
  });
}
