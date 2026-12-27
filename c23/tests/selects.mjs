// Native select behavior from web/tests/native-controls-browser.test.mjs.
import assert from 'node:assert/strict';

export async function selects(check) {
  await check('fixtures/suggestions',async (get,page)=>{
    const offered=id=>get(id).evaluate(field=>Array.from(field.list.options,o=>o.value));
    const slider=get('goal');
    const marks=()=>slider.screenshot({animations:'disabled'});
    const marked=await marks();
    await slider.evaluate(el=>el.removeAttribute('list'));
    assert.equal(marked.equals(await marks()),false);
    await slider.evaluate(el=>el.setAttribute('list',document.querySelector('datalist').id));
    assert.ok(marked.equals(await marks()));
    assert.deepEqual(await page.locator('datalist').evaluateAll(nodes=>nodes.map(el=>el.getClientRects().length)),[0,0]);
    assert.deepEqual(await offered('goal'),['5','10','15','20','25']);
    for (const [key,steps] of [['ArrowRight',[20,25,25]],['ArrowLeft',[20,15,10,5,5]]]) {
      for (const step of steps) {
        await slider.press(key);
        assert.equal(await get('chosen').textContent(),step+' minutes, ');
      }
    }
    assert.deepEqual(await offered('fruit'),['Apple','Pear']);
    await get('ripen').click();
    assert.deepEqual(await offered('fruit'),['Apple','Pear','Plum']);
    await page.getByRole('combobox',{name:'Fruit'}).fill('Quince');
    assert.equal(await get('chosen').textContent(),'5 minutes, Quince');
  },'web/tests');

  const control=page=>page.getByRole('combobox',{name:'Note type'});
  await check('fixtures/select-group-default',async (get,page)=>{
    const menu=control(page);
    assert.equal(await menu.inputValue(),'basic');
    await menu.evaluate(el=>{
      el.value='listening';
      el.dispatchEvent(new Event('change',{bubbles:true}));
    });
    // Browser interaction skips disabled groups. A synthetic change can
    // still deliver a value, but the default returns to the first enabled row.
    assert.equal(await get('seen').textContent(),'listening');
    assert.equal(await menu.inputValue(),'basic');
    await get('toggle').click();
    assert.equal(await menu.inputValue(),'listening');
    await menu.selectOption('basic');
    assert.equal(await get('seen').textContent(),'basic');
    assert.equal(await menu.inputValue(),'listening');
    await get('toggle').click();
    assert.equal(await menu.inputValue(),'basic');
  },'web/tests');

  await check('fixtures/select-group-heading',async (get,page)=>{
    const menu=control(page);
    const group=()=>menu.locator('optgroup').first().evaluate(g=>[g.label,g.disabled,g.ariaLabel]);
    assert.deepEqual(await group(),['Suggested',true,null]);
    assert.equal(await menu.inputValue(),'basic');
    await get('rename').click();
    assert.deepEqual(await group(),['For you',false,null]);
    assert.equal(await menu.inputValue(),'listening');
  },'web/tests');

  await check('fixtures/select-groups',async (get,page)=>{
    const menu=control(page);
    const installed=['basic','cloze'];
    async function choices(value,title='Suggested',disabled=false,added=false,writing=false) {
      const expected=[['Installed',false,added?[...installed,'listening']:installed]];
      const suggestions=added?['writing']:writing?['listening','writing']:['listening'];
      if (title) expected.push([title,disabled,suggestions]);
      const state=await menu.evaluate(el=>[
        [...el.querySelectorAll('optgroup')].map(g=>[g.label,g.disabled,[...g.children].map(o=>o.value)]),
        el.value,el.selectedIndex===0
      ]);
      assert.deepEqual(state,[expected,title?value:'',!title]);
      assert.equal(await get('accepted').textContent(),value);
    }
    await choices('basic');
    await get('listen').click();
    await choices('listening');
    await get('rename').click();
    await choices('listening','For you',false,false,true);
    await get('install').click();
    await choices('listening','For you',false,true);
    await get('disconnect').click();
    await choices('listening','For you',true,true);
    await get('propose').click();
    await choices('writing','For you',true,true);
    await get('hide').click();
    await choices('writing',null,false,true);
    await menu.press('c');
    assert.equal(await menu.inputValue(),'cloze');
    assert.equal(await get('accepted').textContent(),'cloze');
  },'web/tests');

  await check('fixtures/select-lines',async (get,page)=>{
    const menu=control(page);
    const texts=()=>menu.locator('option:not([data-control-blank])').evaluateAll(all=>all.map(o=>o.text));
    assert.deepEqual(await texts(),['Listening Audio on front, transcript on back','Listening Transcript on front']);
    assert.equal(await menu.inputValue(),'listening');
    if (await page.evaluate(()=>CSS.supports('appearance','base-select'))) {
      assert.equal(await menu.locator('selectedcontent span').innerText(),'Listening');
      assert.equal(await menu.locator('selectedcontent small').isVisible(),false);
    }
    await get('revise').click();
    assert.equal((await texts())[0],'Listening Audio on front, picture on back');
    await menu.press('l');
    assert.equal(await get('accepted').textContent(),'reading');
  },'web/tests');
}
