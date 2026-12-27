import assert from 'node:assert/strict';

export async function dragHandles(check) {
  await check('fixtures/gestures-extra',async (get,page)=>{
    const geometry=text=>page.waitForFunction(t=>document.querySelector('[data-testid=geometry]').textContent===t,text);
    const handle=page.locator('[data-transformdragfor]');
    await geometry('200/200/200/200');
    assert.equal(await handle.textContent(),'1');
    assert.equal(await handle.evaluate(e=>getComputedStyle(e).touchAction),'none');
    const box=await get('release').evaluate(el=>el.nextElementSibling.getBoundingClientRect().toJSON());
    await page.mouse.move(box.x+10,box.y+10);
    await page.mouse.down();
    await page.mouse.move(box.x+30,box.y+20);
    assert.equal(await get('release').textContent(),'0|20|10|1');
    await page.evaluate(()=>window.dispatchEvent(new Event('blur')));
    await page.mouse.up();
    assert.equal(await get('release').textContent(),'0|0|0|1');
    const {x,y,height}=await handle.boundingBox();
    await page.mouse.move(x+15,y+height/2);
    await page.mouse.down();
    await page.mouse.move(x+27,y+height/2);
    await page.mouse.move(x+75,y+height/2);
    assert.equal(await page.locator('#photo').evaluate(e=>parseFloat(getComputedStyle(e).translate)),48);
    assert.equal(await get('release').textContent(),'0|0|0|1');
    await page.mouse.up();
    assert.equal(await get('release').textContent(),'1|48|0|1');
    await page.addStyleTag({content:'#photo{width:150px!important}'});
    await geometry('200/200/150/200');
    const cdp=await page.context().newCDPSession(page);
    await cdp.send('Emulation.setTouchEmulationEnabled',{enabled:true,maxTouchPoints:2});
    const touch=(type,points=[])=>cdp.send('Input.dispatchTouchEvent',{
      type,touchPoints:points.map(([x,y],i)=>({x,y,id:i+1})),
    });
    const midY=y+height/2;
    await touch('touchStart',[[90,midY]]);
    await touch('touchStart',[[90,midY],[140,midY]]);
    for (const spread of [30,36,43,50])
      await touch('touchMove',[[115-spread,midY-2],[115+spread,midY+2]]);
    const ratio=Math.hypot(100,4)/50;
    await page.waitForFunction(r=>Math.abs(Number(getComputedStyle(photo).scale)-r)<1e-4,ratio);
    await touch('touchEnd');
    const pose=await get('release').textContent();
    const [count,tx,ty,scale]=pose.split('|').map(Number);
    assert.equal(count,2);
    assert.ok(Math.abs(tx-(40+8*ratio))<0.05,pose);
    assert.ok(Math.abs(ty-(midY-100)*(1-ratio))<0.05,pose);
    assert.ok(Math.abs(scale-ratio)<1e-4,pose);
    const authored=await page.evaluate(()=>[photo.style.translate,photo.style.scale]);
    for (const selector of [null,'[data-transformdragfor]','#photo',':has(> #photo)']) {
      await touch('touchStart',[[100,10]]);
      await touch('touchMove',[[100,25]]);
      await touch('touchMove',[[100,55]]);
      await page.waitForFunction(t=>photo.style.translate!==t,authored[0]);
      if (selector) {
        await page.locator(selector).evaluate(e=>e.dataset.k='new-generation');
        await page.waitForFunction(t=>photo.style.translate===t,authored[0]);
        await touch('touchEnd');
      } else await touch('touchCancel');
      assert.equal(await get('release').textContent(),pose);
      assert.deepEqual(await page.evaluate(()=>[photo.style.translate,photo.style.scale]),authored);
    }
    await page.reload();
    await geometry('200/200/200/200');
    const style=await page.addStyleTag({content:':has(> #photo){width:160.5px!important}'});
    await geometry('160.5/200/160.5/200');
    assert.equal(await handle.textContent(),'2');
    const node=await handle.elementHandle();
    await node.evaluate(e=>e.remove());
    await style.evaluate(e=>e.textContent=':has(> #photo){width:140px!important}');
    await page.evaluate(()=>new Promise(done=>requestAnimationFrame(()=>requestAnimationFrame(done))));
    assert.equal(await get('geometry').textContent(),'160.5/200/160.5/200');
    await node.evaluate(e=>document.querySelector('#photo').append(e));
    await geometry('140/200/140/200');
    assert.equal(await handle.textContent(),'3');
    await style.evaluate(e=>e.textContent+='#photo{width:230.75px!important;height:135.5px!important}');
    await geometry('140/200/230.75/135.5');
    await style.evaluate(e=>e.textContent+=':has(> #photo){box-sizing:content-box;padding-left:9.25px}');
    await geometry('149.25/200/230.75/135.5');
  },'web/tests',null,async page=>{
    // Rust attaches the geometry observer after its motion module loads.
    await page.getByTestId('geometry').filter({hasText:'200/200/200/200'}).waitFor({timeout:5000});
  });
  await check('fixtures/legend-gestures',async (get,page)=>{
    await page.evaluate(()=>{window.cues=[];navigator.vibrate=value=>cues.push(value)});
    await page.locator('[data-reorderfor][tabindex="0"]').first().waitFor();
    const result = () => page.getByTestId('result').textContent();
    const drag = async (id, dx, dy) => {
      const {x,y} = await page.getByTestId(id).boundingBox();
      await page.mouse.move(x+30,y+10);
      await page.mouse.down();
      await page.mouse.move(x+30+dx,y+10+dy,{steps:dx ? 2 : 1});
    };
    await page.getByText('Press').click();
    await page.getByText('Locked').click({force:true});
    for (const id of ['height', 'pan', 'locked']) {
      await drag(id,0,30);
      await page.mouse.up();
    }
    // Text that is still selected must not start a drag of its own in place of the gesture.
    for (const [id, dx] of [['pan',30], ['swipe',150], ['photo',60]]) {
      await page.evaluate(() => getSelection().selectAllChildren(document.body));
      await drag(id,dx,0);
      await page.mouse.up();
    }
    await page.getByRole('button', {name:'b',exact:true}).press('Space');
    await page.keyboard.press('ArrowLeft');
    await page.keyboard.press('Enter');
    assert.deepEqual([await page.evaluate(() => cues), await result()],[[5], 'height pan pan pan swipe photo b']);

    const grip = page.getByTestId('d');
    assert.equal(await grip.evaluate(el => el.dispatchEvent(
      new KeyboardEvent('keydown',{key:' ',bubbles:true,cancelable:true}))),true);
    const disable = value => page.locator('fieldset').evaluate((el,v) => el.disabled=v, value);
    await disable(false);
    await drag('d',-100,0);
    assert.equal(await grip.getAttribute('aria-pressed'),'true');
    await disable(true);
    await page.mouse.up();
    assert.equal(await result(),'height pan pan pan swipe photo b');
  },'web/tests');
}
