// Fixed child requests and an editor that can leave while a write is
// unresolved, from web/tests/routed-input-mutation-browser.test.mjs.
import assert from 'node:assert/strict';

export async function visitRequests(check) {
  async function clickCounts(page,snapshot) {
    // Repeat the physical inputs from route-loading/data-split-acts.mjs
    // after startup. The first result adds a line above the button, so
    // the second click lands on that line. Double-click again once stable.
    const get=id=>page.getByTestId(id);
    const clear=get('clear'), keep=get('keep');
    await get('draft').fill('draft');
    await keep.click();
    await clear.dblclick();
    await keep.press('Space');
    await keep.click();
    await clear.press('Space');
    assert.equal(await get('draft').inputValue(),'');
    assert.equal(await get('changes').textContent(),'101');
    assert.ok(await keep.isChecked());
    await clear.click();
    await clear.press('Space');
    assert.equal(await get('clicks').textContent(),'1010');
    await clear.dblclick();
    assert.equal(await get('clicks').textContent(),'101012');
    if (snapshot) await snapshot('clicks');
  }
  await check('route-loading/read-routes/app',async (get,page)=>{
    await clickCounts(page);
    const reads=[];
    await page.route('https://routes.example/items/*',r=>{
      const id=new URL(r.request().url()).pathname.split('/').pop();
      reads.push(id);
      return r.fulfill({json:{id,title:'Item '+id}});
    });
    await get('destination').fill('/items/a?q=about&sort=asc');
    await get('push').click();
    await page.getByText('Item a',{exact:true}).waitFor();
    assert.equal(await get('sort').textContent(),'asc');
    assert.ok(await get('query-about').isVisible());
    assert.equal(await get('item-second-id').textContent(),'Second view of a');
    await get('increment').click();
    assert.equal(await get('count').textContent(),'1');
    await get('next').click();
    await page.getByText('Item b',{exact:true}).waitFor();
    assert.equal(await get('query').textContent(),'second');
    assert.equal(await get('item-second-id').textContent(),'Second view of b');
    assert.deepEqual(reads,['a','b']);
  },'web/tests',undefined,undefined,clickCounts);
  const controls=page=>({
    click:name=>page.getByRole('button',{name,exact:true}).click(),
    show:text=>page.getByText(text,{exact:true}).waitFor(),
    edit:name=>page.getByRole('textbox',{name,exact:true})
  });
  await check('routes/visits',async (_,page,body)=>{
    const {click,show}=controls(page);
    const reads=[], held=[];
    await page.route('https://notes.example/**',route=>{
      const id=Number(route.request().url().split('/').pop());
      reads.push(id);
      const version=reads.filter(v=>v===id).length;
      const deliver=()=>route.fulfill({json:{id,title:'Record '+id+'-'+version}});
      if (version===3) held.push(deliver);
      else return deliver();
    });
    async function visit(button,id,version=1) {
      await click(button);
      await show('Record '+id+'-'+version);
      await show('Record '+(id+10)+'-'+version);
    }
    await visit('Open',1);
    await visit('Next',2);
    await visit('Next',1,2);
    await visit('Back',2);
    const requests=[1,11].map(id=>page.waitForRequest('https://notes.example/notes/'+id));
    await click('Next');
    await Promise.all(requests);
    await visit('Back',2);
    assert.equal(held.length,2);
    for (const release of held.reverse()) await release();
    await visit('Back',1);
    assert.deepEqual(reads.sort((a,b)=>a-b),[1,1,1,2,11,11,11,12]);
    await page.route('https://views.invalid/notes/**',r=>r.fulfill({body,contentType:'text/html'}));
    await page.goto('https://views.invalid/notes/01');
    await show('Open');
    await page.goto('https://views.invalid/notes/9007199254740992');
    await show('Open');
    assert.equal(reads.length,8);
    await page.goto('https://views.invalid/notes/%37');
    await show('Record 7-1');
    await show('Record 17-1');
  },'web/tests');
  await check('routes/settings',async (_,page)=>{
    const {click,show,edit}=controls(page);
    let release;
    const writes=[],reads=[],checks=[];
    await page.route('https://settings.example/**',route=>{
      const req=route.request();
      const path=new URL(req.url()).pathname;
      if (path.startsWith('/read/')) {
        const id=Number(path.split('/').pop());
        reads.push(id);
        return route.fulfill({json:{id,revision:1,summary:id===1?'A':'B'}});
      }
      const data=req.postDataJSON();
      const {id,operation}=data;
      if (path==='/append') {
        writes.push(data);
        if (id===1) { release=()=>route.abort('failed'); return; }
      } else checks.push(data);
      return route.fulfill({json:{id,operation,decision:'committed',revision:2}});
    });
    await click('Edit A');
    await show('Loaded 1 A');
    await edit('Name').fill('Alice');
    const sent=page.waitForRequest('https://settings.example/append');
    await click('Save name');
    await sent;
    await show('Sending 1 name');
    await click('Back');
    await click('Edit B');
    await show('Loaded 1 B');
    assert.equal(await edit('Name').inputValue(),'');
    await edit('City').fill('Oslo');
    await release();
    await show('Unknown 1 name');
    await click('Resolve');
    await show('Saved 1 name');
    assert.equal(await edit('City').inputValue(),'Oslo');
    await click('Save city');
    await show('Saved 2 city');
    assert.deepEqual(reads,[1,2]);
    assert.deepEqual(checks,[{id:1,operation:1}]);
    assert.deepEqual(writes,[
      {id:1,operation:1,field:'name',value:'Alice',base:1},
      {id:2,operation:2,field:'city',value:'Oslo',base:1}
    ]);
  },'web/tests');
}
