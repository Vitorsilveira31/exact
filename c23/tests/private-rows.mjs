import assert from 'node:assert/strict';

export async function privateRows(check) {
  for (const name of ['change-value','scroll-key']) {
    await check('routes/private-'+name+'-row',async (get,page)=>{
      const sample='local-test-value';
      await get('password').fill(sample);
      if (name==='change-value') await get('password').blur();
      else await get('source-list').evaluate(el=>el.scrollTop=85);
      await get('inside').waitFor();
      assert.equal(await get('carried').textContent(),name==='change-value'?sample:sample+'-1');
      await get('strip').evaluate(el=>el.scrollLeft=60);
      await get('inside').click();
      assert.ok(await get('detail').isVisible());
      assert.equal(new URL(page.url()).pathname,'/detail');
      const exposed=await page.evaluate(()=>JSON.stringify([
        location.href,history.state,window.navigation?.entries().map(entry=>entry.getState())
      ]));
      assert.equal(exposed.includes(sample),false);
    },'web/tests');
  }
}
