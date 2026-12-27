import assert from 'node:assert/strict';

// Exercises the original contracts and the resize boundaries from
// web/tests/routes/declared-split.mjs, after the document is interactive.
const frames=page=>page.evaluate(()=>new Promise(done=>requestAnimationFrame(()=>requestAnimationFrame(done))));
async function resize(page,width,height=760) {
  await page.setViewportSize({width,height});
  await frames(page);
}

export async function declaredSplits(check) {
  await check('routes/split-live',async (get,page)=>{
    const checkWidth=async width=>{
      await frames(page);
      const actual=await page.evaluate(()=>['list','detail'].map(id=>{
        const el=document.querySelector('[data-testid='+id+']');
        const rect=el.getBoundingClientRect();
        return getComputedStyle(el).visibility==='visible' && !el.inert ? [rect.left,rect.width] : null;
      }));
      assert.deepEqual(actual,width ? [[0,width],[width,1024-width]] : [null,[0,1024]]);
      assert.equal(new URL(page.url()).pathname,'/detail');
    };
    await resize(page,1024);
    await page.getByRole('button',{name:'Open'}).click();
    await checkWidth(320);
    const sidebar=page.getByRole('button',{name:'Sidebar'}), slider=page.getByRole('slider');
    await sidebar.click();
    await checkWidth(0);
    await slider.fill('300');
    await sidebar.click();
    await checkWidth(300);
    assert.ok(await page.getByText('Width 300').isVisible());
    for (const width of [0,300]) {
      await page.keyboard.press('[');
      await checkWidth(width);
    }
    for (const [value,width] of [['280',280],['400',400],['0',320]]) {
      await slider.fill(value);
      await checkWidth(width);
    }
    for (const height of [480,760]) {
      await resize(page,1024,height);
      await checkWidth(height<500 ? 0 : 320);
    }
  },'web/tests',null,null,async (page,snapshot)=>{
    await resize(page,1024);
    await page.getByRole('button',{name:'Open'}).click();
    await page.mouse.move(-1,-1);
    await frames(page);
    await snapshot('open');
    await page.getByRole('button',{name:'Sidebar'}).click();
    await page.mouse.move(-1,-1);
    await frames(page);
    await snapshot('collapsed');
  });
  await check('routes/split-reader',async (get,page)=>{
    const list=page.getByRole('button',{name:'Book list'});
    const shortcut=page.getByText('Shortcuts');
    const separator=page.getByRole('separator');
    const check=async wide=>{
      assert.equal(await list.count(),1);
      assert.equal(await shortcut.isVisible(),wide);
      assert.equal(await list.evaluate(el=>!!el.closest('[data-route-split-empty]')),wide);
    };
    await resize(page,699);
    await check(false);
    await resize(page,700);
    await check(true);
    const {x,y,height}=await separator.boundingBox();
    await page.mouse.move(x+4,y+height/2);
    await page.mouse.down();
    await page.mouse.move(x+44,y+height/2);
    await page.mouse.up();
    assert.equal(await separator.getAttribute('aria-valuenow'),'300');
    await resize(page,699);
    await check(false);
    await list.click();
    const detail=page.locator('[data-exact-visit]').filter({hasText:'Book selected'});
    const visit=await detail.getAttribute('data-exact-visit');
    for (const width of [700,699]) {
      await resize(page,width);
      assert.equal(new URL(page.url()).pathname,'/book');
      assert.ok(await detail.isVisible());
      assert.equal(await detail.getAttribute('data-exact-visit'),visit);
      assert.equal(await shortcut.isVisible(),width===700);
      if(width===700) assert.equal(await separator.getAttribute('aria-valuenow'),'300');
    }
    await page.goBack();
    await frames(page);
    await check(false);
    await page.evaluate(()=>document.documentElement.style.width='700px');
    await frames(page);
    await check(true);
    assert.equal(await separator.getAttribute('aria-valuenow'),'300');
    await resize(page,810);
    await page.reload();
    await frames(page);
    assert.equal(await separator.getAttribute('aria-valuenow'),'300');
    for (const [key,width] of [['ArrowLeft',284],['Shift+ArrowRight',348],['Home',200],['End',400],['Enter',260]]) {
      await separator.press(key);
      assert.equal(await separator.getAttribute('aria-valuenow'),String(width));
    }
  },'web/tests',null,null,async (page,snapshot)=>{
    await resize(page,700);
    await snapshot('empty');
    await page.getByRole('button',{name:'Book list'}).click();
    await page.mouse.move(-1,-1);
    await frames(page);
    await snapshot('book');
    await resize(page,699);
    await snapshot('compact');
  });
  await check('routes/split-widths',async (get,page,body)=>{
    await resize(page,900);
    await page.route('https://views.invalid/book',r=>r.fulfill({body,contentType:'text/html'}));
    await page.goto('https://views.invalid/book');
    const layout=get('layout');
    assert.equal(await layout.textContent(),'false false 900');
    const count=()=>page.locator('[data-exact-visit]:visible:not([inert])').count();
    for(const [width,text,expected] of [[699,'false true',2],[349,'true true',1],[700,'false false',3]]) {
      await page.evaluate(w=>document.documentElement.style.width=w+'px',width);
      await frames(page);
      assert.equal(await layout.textContent(),text+' 900');
      assert.equal(await count(),expected);
    }
    await page.evaluate(()=>document.documentElement.style.width='349px');
    const session=await page.context().newCDPSession(page);
    try {
      for (const folded of [false,true,false]) {
        await session.send('Emulation.setDeviceMetricsOverride',{width:900,height:760,deviceScaleFactor:1,mobile:true,
          displayFeature:folded ? {orientation:'vertical',offset:450,maskLength:1} : undefined});
        await frames(page);
        assert.equal(await layout.textContent(),folded ? 'false false 900' : 'true true 900');
        assert.equal(await count(),folded ? 2 : 1);
      }
      await page.evaluate(()=>document.body.dispatchEvent(new Event('exact-retire')));
      await page.evaluate(()=>document.documentElement.style.width='700px');
      await frames(page);
      assert.equal(await layout.textContent(),'true true 900');
    } finally { await session.detach(); }
  },'web/tests');
}
