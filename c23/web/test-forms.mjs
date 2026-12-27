import assert from 'node:assert/strict';

export function mockInventory() {
  const rows=[{id:1,title:'Pencils',quantity:7},{id:2,title:'Paper',quantity:5}];
  const writes=[], reads=[];
  let item,save;
  const loading=new Promise(resolve=>{item=resolve;});
  const saving=new Promise(resolve=>{save=resolve;});
  return {
    origin:'http://127.0.0.1:43189', writes,reads,item,save,
    async request(route,url) {
      const req=route.request(), path=url.pathname;
      if (req.method()==='GET') {
        reads.push(path);
        if (path==='/api/items') return route.fulfill({json:rows});
        if (path==='/api/items/1') await loading;
        const row=rows.find(row=>path==='/api/items/'+row.id);
        return row ? route.fulfill({json:row}) : route.fulfill({status:404,json:null});
      }
      if (req.method()!=='PATCH' || path!=='/api/items/1') return route.abort();
      writes.push({type:req.headers()['content-type'],body:req.postDataJSON()});
      if (writes.length===1) return route.fulfill({status:409,body:'Conflict'});
      await saving;
      rows[0]={id:1,title:'Pens',quantity:4};
      return route.fulfill({json:rows[0]});
    },
  };
}

export async function tryForms(page,id,fixture,capture) {
  const tap=name=>id(name).click();
  const has=(name,text)=>id(name).filter({hasText:text}).waitFor();
  const field=(name,value)=>id(name).fill(value);
  async function ready(name,value) {
    // The publisher keeps previous visits mounted under the active one.
    await page.waitForFunction(([name,value])=>
      [...document.querySelectorAll('[data-testid="'+name+'"]')].some(el=>
        !el.closest('[inert]') && el.getClientRects().length && el.value===value), [name,value]);
  }
  try {
    await has('item-1','Pencils');
    await tap('item-1');
    await id('loading-item').waitFor();
    assert(!await id('title').isEditable());
    fixture.item();
    await ready('title','Pencils');
    await field('title','  ');
    await field('quantity','1.5');
    await id('title-error').waitFor();
    await id('quantity-error').waitFor();
    assert.equal(await id('title').getAttribute('aria-invalid'),'true');
    assert(await id('save').isDisabled());
    await capture();
    await field('title','Pens');
    await field('quantity','4');
    await id('quantity').press('Enter');
    await id('save-error').waitFor();
    await tap('save');
    await page.locator('fieldset:disabled').waitFor();
    assert(await id('title').isDisabled());
    fixture.save();
    await id('save-error').waitFor({state:'hidden'});
    await id('other-item').waitFor();
    await ready('title','Pens');
    assert.equal(fixture.writes.length,2);
    for (const write of fixture.writes) {
      assert.match(write.type,/application\/json/);
      assert.deepEqual(write.body,{id:'1',title:'Pens',quantity:4});
    }
    assert.deepEqual(fixture.reads.slice(-2).sort(),['/api/items','/api/items/1']);
    await field('title','Draft');
    // Compare both routes via the in-app control. The standalone C23
    // suite also checks the browser's history integration.
    if (process.env.EXACT_REFERENCE) await tap('back');
    else await page.goBack();
    await id('discard-dialog').waitFor();
    await capture();
    await tap('keep-editing');
    await ready('title','Draft');
    assert.equal(new URL(page.url()).pathname,'/items/1');
    await tap('other-item');
    await ready('title','Paper');
    await tap('items-tab');
    await id('keep-stack').waitFor();
    await tap('discard-stack-edits');
    await has('item-1','Pens');
    await tap('settings-tab');
    await tap('preference');
    await tap('reminders-title');
    assert(await id('reminders').isChecked());
    await id('frequency').selectOption('weekly');
    await tap('details');
    await has('status','Reminders on');
    await has('interval','weekly');
    await tap('details-back');
    await tap('meaning');
    await field('meaning-field','Updated');
    await tap('save-meaning');
    await has('summary-value','Updated');
    assert.equal(await id('frequency').inputValue(),'weekly');
    await capture();
    await tap('items-tab');
    await has('item-1','Quantity: 4');
    await capture();
    await tap('item-1');
    await ready('title','Pens');
    await field('title','Discard me');
    await tap('cancel');
    await tap('discard-edits');
    await has('item-1','Pens');
  } finally {
    fixture.item();
    fixture.save();
  }
}
