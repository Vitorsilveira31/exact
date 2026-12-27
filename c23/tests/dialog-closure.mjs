import assert from 'node:assert/strict';

// Replay the original Web browser journey with a local response for each save.
export async function dialogClosure(check) {
  await check('fixtures/dialog-closure',async (get,page)=>{
    const first=page.locator('#first');
    const open=()=>get('open').click();
    const closed=async n=>{
      await get('notifications').filter({hasText:String(n)}).waitFor();
      assert.equal(await get('notifications').textContent(),String(n));
      assert.equal(await first.evaluate(el=>el.open),false);
    };
    await open();
    await get('guard').click();
    await page.keyboard.press('Escape');
    assert.equal(await first.evaluate(el=>el.open),true);
    assert.equal(await get('notifications').textContent(),'0');
    await page.keyboard.press('Escape');
    await closed(1);
    assert.equal(await get('open').evaluate(el=>el===document.activeElement),true);
    await open();
    await get('done').click();
    await closed(2);
    await open();
    await page.mouse.click(2,2);
    await closed(3);
    await open();
    const draft=first.getByLabel('Draft');
    await draft.fill('edited');
    let pending;
    await page.route('https://draft.example/save',route=>pending(route));
    for (const ok of [false,true]) {
      const sent=new Promise((resolve,reject)=>{
        const timeout=setTimeout(()=>reject(Error('Missing save request')),5000);
        pending=route=>{ clearTimeout(timeout); resolve(route); };
      });
      await get('save').click();
      const route=await sent;
      const request=route.request();
      assert.equal(request.method(),'POST');
      assert.deepEqual(request.postDataJSON(),{value:'edited'});
      assert.equal(await first.evaluate(el=>el.open),true);
      await route.fulfill({status:ok ? 200 : 503,json:{ok},headers:{'Access-Control-Allow-Origin':'*'}});
      if (!ok) {
        await get('status').filter({hasText:'retry'}).waitFor();
        assert.equal(await draft.inputValue(),'edited');
      }
    }
    await closed(4);
    await open();
    await get('next').click();
    await closed(5);
    assert.equal(await page.locator('#second').evaluate(el=>el.matches(':modal')),true);
    assert.equal(await get('selection').textContent(),'second');
  },'web/tests');
}
