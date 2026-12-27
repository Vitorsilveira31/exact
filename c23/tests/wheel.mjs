import assert from 'node:assert/strict';

// Match web/tests/events-browser.test.mjs using the original contract.
// The listener is on the padded track, but its child receives the event.
export async function wheel(get,page) {
  const track=get('track');
  const point=await track.evaluate(el=>{
    const {left,top}=el.getBoundingClientRect();
    return {x:left+32,y:top+17};
  });
  const unload=()=>page.evaluate(()=>{
    const event=new Event('beforeunload',{cancelable:true});
    dispatchEvent(event);
    return [event.defaultPrevented,document.querySelector('[data-testid=attempts]').textContent];
  });
  const move=options=>get('label').evaluate((el,{point,options})=>{
    const event=new WheelEvent('wheel',{bubbles:true,cancelable:true,clientX:point.x,clientY:point.y,
      deltaX:-0.5,deltaY:1.25,...options});
    el.dispatchEvent(event);
    return [event.defaultPrevented,...['sample','zoom'].map(id=>
      document.querySelector('[data-testid='+id+']').textContent)];
  },{point,options});
  assert.deepEqual(await unload(),[false,'1']);
  assert.deepEqual(await move({deltaMode:1,shiftKey:true,altKey:true}),
    [false,'32 17 -0.5 1.25 1 true false true false changed false','0 1']);
  assert.deepEqual(await move({deltaMode:2,ctrlKey:true}),
    [true,'32 17 -0.5 1.25 2 false true false false changed false','-32 2']);
  const sample='32 17 -0.5 1.25 0 false false false true changed false';
  assert.deepEqual(await move({deltaMode:0,metaKey:true}),[true,sample,'-96 4']);
  // Non-finite state rolls back the entire action, including preventDefault.
  assert.deepEqual(await move({deltaY:0,ctrlKey:true}),[false,sample,'-96 4']);

  // A DOM event without the numeric delta fields must not enter the action.
  await track.evaluate(el=>el.dispatchEvent(new Event('wheel',{bubbles:true})));
  assert.equal(await get('sample').textContent(),sample);
  assert.equal(await get('zoom').textContent(),'-96 4');

  const cdp=await page.context().newCDPSession(page);
  const scale=await page.evaluate(()=>visualViewport.scale);
  await track.evaluate(el=>{
    window.wheelResult=new Promise(resolve=>el.addEventListener('wheel',
      event=>resolve([event.isTrusted,event.defaultPrevented]),{once:true}));
  });
  await cdp.send('Input.dispatchMouseEvent',{type:'mouseWheel',...point,modifiers:2,deltaX:0,deltaY:-60});
  assert.deepEqual(await page.evaluate(()=>window.wheelResult),[true,true]);
  assert.deepEqual(await page.evaluate(()=>[scrollY,visualViewport.scale]),[0,scale]);
  assert.equal(await get('zoom').textContent(),'-224 8');
  await cdp.send('Input.dispatchMouseEvent',{type:'mouseWheel',...point,deltaX:0,deltaY:60});
  await page.waitForFunction(()=>scrollY>0);
  assert.equal(await get('zoom').textContent(),'-224 8');
  assert.deepEqual(await unload(),[true,'2']);

  const toggle=page.getByRole('button',{name:'Toggle editor'});
  await toggle.click();
  assert.equal(await track.count(),0);
  const {result}=await cdp.send('Runtime.evaluate',{expression:'window'});
  const {listeners}=await cdp.send('DOMDebugger.getEventListeners',{objectId:result.objectId});
  await cdp.send('Runtime.releaseObject',{objectId:result.objectId});
  assert.ok(!listeners.some(listener=>listener.type==='beforeunload'));
  assert.deepEqual(await unload(),[false,'2']);
  await toggle.click();
  const prompt=page.waitForEvent('dialog',{timeout:5000});
  await cdp.send('Page.close');
  const dialog=await prompt;
  assert.equal(dialog.type(),'beforeunload');
  await dialog.dismiss();
  assert.equal(await get('attempts').textContent(),'3');
}
