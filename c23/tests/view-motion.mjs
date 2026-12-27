import assert from 'node:assert/strict';

export async function keyframes(get) {
  const frames=el=>el.evaluate(node=>node.getAnimations().map(a=>[a.animationName,a.effect.getKeyframes()]));
  const [breath]=await frames(get('mark'));
  assert.ok(breath,'breathe animation should run');
  assert.equal(breath[0],'breathe');
  assert.equal(breath[1][0].scale,'0.9');
  assert.equal(breath[1][1].opacity,'1');
  assert.equal(breath[1][1].offset,0.5);
  const [added]=await frames(get('added'));
  assert.equal(added[1][0].easing,'ease-out');
  assert.equal(added[1][0].translate,'0px 8px');
  await get('toggle').click();
  assert.deepEqual(await frames(get('mark')),[]);
}

export async function motionFeel(get,page) {
  const sample=(id,key)=>get(id).evaluate((el,k)=>getComputedStyle(el)[k],key);
  assert.equal(await sample('root','animationName'),'rise');
  assert.equal(await sample('card','opacity'),'0.92');
  await get('record').hover();
  await page.mouse.down();
  assert.equal(await sample('record','scale'),'0.97');
  await page.mouse.up();
  assert.equal(await sample('record','scale'),'none');
  assert.equal(await get('count').textContent(),'Pressed 1');
  await page.emulateMedia({reducedMotion:'reduce'});
  await page.waitForFunction(()=>getComputedStyle(document.querySelector('[data-testid=root]')).animationName==='none');
  assert.equal(await sample('record','transitionProperty'),'none');
  await page.emulateMedia({reducedMotion:'no-preference'});
  await page.waitForFunction(()=>getComputedStyle(document.querySelector('[data-testid=root]')).animationName==='rise');
}

export async function presence(get,page) {
  const result=await get('toggle').evaluate(async el=>{
    el.click();
    await new Promise(requestAnimationFrame);
    const exit=document.getAnimations().find(a=>a.animationName==='leave');
    const move=document.querySelector('[data-testid=second]').getAnimations()[0];
    return [exit?.effect.getTiming().duration, move?.effect.getTiming().duration];
  });
  assert.deepEqual(result,[200,320]);
  assert.equal(await get('first').count(),0);
  await page.waitForFunction(()=>document.getAnimations().length===0);
  await get('toggle').click();
  await get('first').waitFor();
  await page.emulateMedia({reducedMotion:'reduce'});
  await get('toggle').click();
  assert.equal(await page.evaluate(()=>document.getAnimations().length),0);
}
