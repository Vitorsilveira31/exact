import assert from 'node:assert/strict';
import {execFileSync} from 'node:child_process';
import {mkdtempSync,readFileSync,rmSync,writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';

async function paneVariant(page,name,path,edit) {
  const source='../web/tests/routes/'+name+'.contract';
  const dir=mkdtempSync(join(tmpdir(),'exact-split-'));
  try {
    const file=join(dir,'app.contract');
    writeFileSync(file,edit(readFileSync(source,'utf8')));
    execFileSync('make',['-s','web','APP='+file],{stdio:'inherit'});
    const body=readFileSync('build/web/index.html');
    const url='https://variants.invalid'+path;
    await page.route(url,r=>r.fulfill({body,contentType:'text/html'}));
    await page.goto(url);
    await frames(page);
  } finally { rmSync(dir,{recursive:true,force:true}); }
}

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
    // The upstream split-live-bounded regression. An explicit width
    // belongs to the app and cannot be dragged or persisted by the host.
    await paneVariant(page,'split-live','/',s=>s.replace('width=320','width=320 minPane=200 maxPane=400'));
    await page.getByRole('button',{name:'Open'}).click();
    for (const [input,width] of [[0,320],[50,200],[900,400],[280,280],[0,320]]) {
      await slider.fill(String(input));
      await checkWidth(width);
      assert.equal(await page.getByRole('separator').count(),input?0:1);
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
    // Both columns reserve room for the next column and the detail.
    await paneVariant(page,'split-widths','/book',s=>s
      .replace('width=200 minWidth=350','width=520 minWidth=600 minPane=200 maxPane=600')
      .replace('width=200 minWidth=700','width=240 minWidth=700 minPane=200 maxPane=400'));
    const widths=()=>page.locator('[data-exact-visit]:visible').evaluateAll(nodes=>
      nodes.map(el=>el.getBoundingClientRect().width));
    const rails=page.getByRole('separator');
    assert.deepEqual(await widths(),[460,200,240]);
    assert.equal(await rails.first().getAttribute('aria-valuemax'),'460');
    await rails.first().press('Home');
    assert.deepEqual(await widths(),[200,240,460]);
    assert.equal(await rails.first().getAttribute('aria-valuemax'),'420');
    assert.ok(await rails.first().evaluate(el=>el.matches(':focus-visible')));
    await page.keyboard.press('End');
    assert.deepEqual(await widths(),[420,240,240]);
  },'web/tests');
}

export async function stackBranches(check) {
  await check('routes/declared-split',async (get,page)=>{
    await resize(page,899);
    assert.equal(await page.title(),'List');
    await get('first-link').click();
    assert.equal(await page.title(),'first');
    assert.ok(await get('list').evaluate(e=>e.inert));
    await get('rename').click();
    await resize(page,900);
    const list=get('list');
    assert.equal((await list.boundingBox()).width,280);
    const detail=await get('pane-first').boundingBox();
    assert.deepEqual([detail.x,detail.width],[280,620]);
    assert.equal(await get('list-label').textContent(),'updated');
    assert.equal(await page.title(),'first');
    await get('list-scroll').evaluate(el=>el.scrollTop=64);
    await get('more').click();
    assert.equal(await page.title(),'second');
    assert.ok(await get('pane-second').isVisible());
    assert.equal(await get('list-scroll').evaluate(el=>el.scrollTop),64);
    await page.goBack();
    await frames(page);
    assert.equal(await page.title(),'first');
    assert.ok(await get('pane-first').isVisible());
    await get('sheet-link').click();
    assert.equal(await page.title(),'Sheet');
    await page.getByRole('button',{name:'Close'}).click();
    await frames(page);
    assert.equal(await page.title(),'first');
  },'web/tests');
  await check('routes/scroll-ownership/split-narrow-before-restore',async (get,page)=>{
    await resize(page,900);
    const click=id=>get(id).evaluate(el=>el.click());
    const y=id=>get(id).evaluate(el=>el.scrollTop);
    const back=async ()=>{
      await page.goBack();
      await frames(page);
      assert.equal(new URL(page.url()).pathname,'/detail');
      assert.equal(await get('route').textContent(),'/detail');
    };
    await click('detail');
    await get('detail-scroll').evaluate(el=>el.scrollTop=250);
    await click('next');
    assert.equal(await get('detail-pane').count(),0);
    await page.evaluate(()=>navigation.addEventListener('currententrychange',()=>{
      if (location.pathname==='/detail') document.documentElement.style.width='899px';
    },{once:true}));
    await back();
    await resize(page,899);
    assert.equal(await y('detail-scroll'),250);
    await page.evaluate(()=>document.documentElement.style.width='');
    await resize(page,900);
    await click('next');
    await get('list-scroll').evaluate(el=>el.scrollTop=500);
    await back();
    assert.equal(await y('list-scroll'),500);
    await click('other');
    await back();
    assert.equal(await y('list-scroll'),500);
    assert.equal(await y('detail-scroll'),250);
  },'web/tests');
  await check('route-loading/stack-routes/app',async (get,page)=>{
    let reads=0;
    await page.route('https://routes.example/items/a',route=>{
      ++reads;
      return route.fulfill({json:{id:'a',title:'Item A'},headers:{'access-control-allow-origin':'*'}});
    });
    assert.equal(await get('heading').textContent(),'Home');
    assert.equal(await get('item-first').count(),0);
    await get('open-item').click();
    await get('heading').filter({hasText:'Item A'}).waitFor();
    assert.equal(new URL(page.url()).pathname,'/items/a');
    assert.equal(reads,1);
    assert.equal(await get('item-first').textContent(),'First stack item view');
    assert.equal(await get('item-second-id').textContent(),'Second stack view of a');
    await page.goBack();
    await frames(page);
    assert.equal(await get('heading').textContent(),'Home');
    assert.equal(await get('item-second').count(),0);
  },'web/tests');
}
