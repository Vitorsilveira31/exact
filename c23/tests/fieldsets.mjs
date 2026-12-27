// Same views and disabled conditions as the upstream Web form and button suites.
import assert from 'node:assert/strict';

export async function fieldsets(check) {
  for (const [name,dimmed] of [
    ['disabled-buttons',['0.45','1','0.8','1','1','0.45','1']],
    ['buttons-dim-alike',['0.45','0.45','1','1']]
  ]) {
    await check('fixtures/'+name,async (_,page)=>{
      const opacity=()=>page.locator('button').evaluateAll(list=>list.map(el=>getComputedStyle(el).opacity));
      const field=page.getByLabel('Name');
      assert.deepEqual(await opacity(),dimmed);
      await field.fill('A');
      assert.deepEqual(await opacity(),dimmed.map(()=>'1'));
      await field.fill('');
      assert.deepEqual(await opacity(),dimmed);
    },'web/tests');
  }
  await check('form-fieldset',async (get,page)=>{
    const disabled=()=>Promise.all(['toggle','title','save','other','nested','locked']
      .map(id=>get(id).evaluate(el=>el.matches(':disabled'))));
    const opacity=()=>Promise.all(['save','other'].map(id=>get(id).evaluate(el=>getComputedStyle(el).opacity)));
    const locked=[false,true,true,true,true,true];
    const choices=()=>page.locator('select').evaluateAll(els=>els.map(el=>el.value));
    assert.equal(await get('toggle').evaluate(el=>getComputedStyle(el).display),'flex');
    assert.deepEqual(await disabled(),locked);
    assert.deepEqual(await choices(),['a','']);
    assert.deepEqual(await opacity(),['0.4','0.5']);
    for (const tag of ['fieldset','legend']) {
      assert.deepEqual(await page.locator(tag).first().evaluate(el=>{
        const s=getComputedStyle(el);
        return [s.margin,s.padding,s.borderLeftWidth];
      }),['0px','0px','0px']);
    }
    await get('toggle').press('Enter');
    assert.deepEqual(await choices(),['a','a']);
    assert.deepEqual(await disabled(),[false,false,true,false,false,true]);
    assert.deepEqual(await opacity(),['0.4','1']);
    await get('title').fill('Report');
    assert.deepEqual(await opacity(),['1','1']);
    await get('title').press('Enter');
    assert.equal(await get('saves').textContent(),'1');
    await get('save').click();
    assert.equal(await get('saves').textContent(),'2');
    await get('choice').evaluate(el=>{
      el.value='b';
      el.dispatchEvent(new Event('input'));
    });
    await get('toggle').click();
    assert.deepEqual(await choices(),['a','']);
    assert.deepEqual(await disabled(),locked);
    assert.deepEqual(await opacity(),['0.4','0.5']);
    await get('save').evaluate(el=>el.click());
    assert.equal(await get('saves').textContent(),'2');
  },'web/tests');
  await check('form-shared',async (get,page)=>{
    const state=()=>page.evaluate(()=>[
      ...['First','Second','Locked'].map(id=>getComputedStyle(
        document.querySelector('[data-testid="'+id+'"]')).opacity),
      document.querySelector('select').value
    ]);
    assert.deepEqual(await state(),['1','1','0.4','']);
    assert.ok(await get('one').evaluate(el=>getComputedStyle(el).color===getComputedStyle(el.parentElement).color));
    await get('toggle').click();
    assert.deepEqual(await state(),['1','1','1','a']);
    await get('toggle').click();
    assert.deepEqual(await state(),['1','1','0.4','']);
  },'web/tests');
}
