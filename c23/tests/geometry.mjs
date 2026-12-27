// Exercise the original element geometry and row cases from
// web/tests/list-maximum-browser.test.mjs in the Wasm host.
import assert from 'node:assert/strict';

export async function geometry(check) {
  await check('fixtures/geometry',async (get,page)=>{
    const press=label=>page.getByText(label).click();
    const size=value=>page.waitForFunction(expected=>
      document.querySelector('[data-testid=size]').textContent===expected,value);
    await size('120x40');
    await press('Read');
    assert.equal(await get('bounds').textContent(),'60/80');
    assert.equal(await page.locator('#pane:focus').count(),1);
    await press('Grow');
    await size('240x40');
    await press('Read');
    assert.equal(await get('bounds').textContent(),'120/96');
    assert.equal(await page.locator('#pane:focus').count(),0);
    assert.equal(await page.locator('#pane').evaluate(el=>el.offsetHeight),40);
    await press('Hide');
    await page.evaluate(()=>new Promise(done=>requestAnimationFrame(()=>requestAnimationFrame(done))));
    assert.equal(await get('samples').textContent(),'2');
    await press('Read');
    assert.equal(await get('bounds').textContent(),'0/0');
  },'web/tests');
  await check('fixtures/geometry-rows',async (get,page)=>{
    await page.getByText('Read').last().click();
    assert.equal(await get('width').textContent(),'160');
    await page.getByText('Read').first().click();
    assert.equal(await get('width').textContent(),'80');
  },'web/tests');
}
