// The original GTK controls fixture exposes event order and separate
// preview/commit counts. Exercise it identically in both Web publishers.
import assert from 'node:assert/strict';

export async function controls(page,shot) {
  const flag=page.getByLabel('Flag',{exact:true});
  const include=page.getByLabel('Include read',{exact:true});
  const range=page.getByLabel('Batch size',{exact:true});
  const lock=page.getByRole('button',{name:'Lock'});
  async function state(status,trail,counts) {
    for (const text of ['Status '+status,'Trail '+trail,'Adjustments '+counts])
      await page.getByText(text,{exact:true}).waitFor();
  }
  await state('plain all 10','','0 / 0');
  await flag.check();
  await state('flagged all 10','IC','0 / 0');
  assert.equal(await flag.getAttribute('aria-checked'),'true');
  await shot('check');
  await include.uncheck();
  await state('flagged unread 10','ICS','0 / 0');
  assert.equal(await include.getAttribute('aria-checked'),'false');
  await shot('switch');
  await range.press('ArrowRight');
  await state('flagged unread 15','ICS','1 / 1');
  await shot('keyboard');
  // Two previews followed by one commit, as in a pointer drag. Browser
  // pointer stepping varies with the platform's native slider geometry.
  for (const value of [20,35]) {
    await range.evaluate((el,v)=>{
      el.value=String(v);
      el.dispatchEvent(new Event('input',{bubbles:true}));
    },value);
  }
  await state('flagged unread 35','ICS','3 / 1');
  await shot('preview');
  await range.dispatchEvent('change');
  await state('flagged unread 35','ICS','3 / 2');
  await shot('commit');
  await lock.click();
  for (const field of [flag,include,range]) {
    assert.ok(await field.isDisabled());
    await field.dispatchEvent('input');
    await field.dispatchEvent('change');
  }
  await state('flagged unread 35','ICS','3 / 2');
  await shot('locked');
  await lock.click();
  await flag.uncheck();
  await state('plain unread 35','ICSIC','3 / 2');
  assert.equal(await flag.getAttribute('aria-checked'),'false');
  await shot('unlock');
}
