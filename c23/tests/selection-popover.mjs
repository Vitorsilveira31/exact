import assert from 'node:assert/strict';

export async function selectionPopover(check) {
  await check('fixtures/selection-popover',async (_,page)=>{
    const field=page.getByRole('textbox',{name:'Text'});
    const count=()=>field.evaluate(el=>Number(el.previousElementSibling.textContent));
    const expectCount=n=>page.waitForFunction(n=>document.querySelector('textarea').previousElementSibling.textContent===String(n),n);
    const compose=(type,data)=>field.evaluate((el,[type,data])=>
      el.dispatchEvent(new CompositionEvent(type,{data,bubbles:true})),[type,data]);
    assert.equal(await count(),0);
    await compose('compositionend','orphan');
    assert.equal(await count(),0);
    await compose('compositionstart','か');
    assert.equal(await count(),1);
    await compose('compositionend','漢');
    assert.equal(await count(),2);
    await compose('compositionstart','');
    await compose('compositionend','');
    assert.equal(await count(),2);
    // A late end after focus loss must not complete the same composition twice.
    assert.equal(await field.evaluate(el=>{
      el.focus();
      const before=Number(el.previousElementSibling.textContent);
      el.dispatchEvent(new CompositionEvent('compositionstart',{data:'かな'}));
      el.blur();
      el.dispatchEvent(new CompositionEvent('compositionend',{data:'late'}));
      return Number(el.previousElementSibling.textContent)-before;
    }),1);
    // Selection endpoints use UTF-16 units, including two for the emoji.
    const offsets=await field.evaluate(el=>{
      el.value='ab🤖de';
      const mark=(type,end)=>{
        el.setSelectionRange(1,end,'backward');
        el.dispatchEvent(new Event(type,{bubbles:true}));
        return el.previousElementSibling.textContent;
      };
      return [mark('select',4),mark('selectionchange',5)];
    });
    assert.deepEqual(offsets,['4','5']);
    assert.equal(await field.inputValue(),'ab🤖de');
    await field.evaluate(el=>{el.nextElementSibling.scrollTop=120});
    await expectCount(6);
    const popover=page.locator('[popover]');
    assert.equal(await popover.isVisible(),false);
    await popover.evaluate(el=>el.showPopover());
    await expectCount(7);
    assert.equal(await popover.isVisible(),true);
    await popover.evaluate(el=>el.hidePopover());
    await expectCount(8);
    assert.equal(await popover.isVisible(),false);
  },'web/tests');
}
