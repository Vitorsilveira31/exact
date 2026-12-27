import assert from 'node:assert/strict';
import {describe} from '../web/props.js';
import {transitionCss} from '../web/springs.js';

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

// Keep the class override and the viewport record on the same media sample.
// A keyed child must still own its counter after the preceding row leaves.
export async function viewportMotion(check) {
  async function preference(page,node,reduce) {
    await page.emulateMedia({reducedMotion:reduce ? 'reduce' : 'no-preference'});
    await page.waitForFunction(({el,property,duration})=>{
      const style=getComputedStyle(el);
      return style.transitionProperty===property && style.transitionDuration===duration;
    },{el:await node.elementHandle(),property:reduce?'none':'background-color',duration:reduce?'0s':'0.11s'});
  }
  await check('fixtures/viewport/motion',async (get,page)=>{
    for (const reduce of [false,true,false]) {
      await preference(page,get('action'),reduce);
      assert.equal(await get('preference').textContent(),reduce?'Still':'Moving');
    }
  },'web/tests');
  await check('fixtures/viewport/keyed-motion',async (get,page)=>{
    const button=name=>page.getByRole('button',{name,exact:true});
    await preference(page,button('a'),false);
    // A paint transition replaces the native button face even in its 'none' arm.
    const appearance=node=>node.evaluate(el=>getComputedStyle(el).appearance);
    assert.equal(await appearance(button('a')),'none');
    assert.equal(await appearance(button('Remove')),'auto');
    await button('a').click();
    assert.equal(await get('selected').textContent(),'a');
    await preference(page,button('b'),true);
    assert.equal(await appearance(button('b')),'none');
    await button('b').click();
    assert.equal(await get('selected').textContent(),'b');
    await button('Count b 0').click();
    await button('Remove').click();
    assert.equal(await button('a').count(),0);
    assert.equal(await button('Count b 1').count(),1);
    await preference(page,button('b'),false);
    await button('Count b 1').click();
    assert.equal(await button('Count b 2').count(),1);
  },'web/tests');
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

// Reference samples from the upstream Web spring solver, sampled with
// the segment spacing of web/src/height_drag.rs.
export function springChecks() {
  // The Web projection names the tint and its transition "color".
  const model=(tint,color='')=>new Proxy({
    ex_kind:()=>2, ex_parent:()=>-1, ex_pressed:()=>-1, ex_color:()=>color,
    ex_style_count:()=>1, ex_style_key:()=>'-exact-tint-color', ex_style_value:()=>tint,
  },{get:(obj,key)=>obj[key]??(()=>0)});
  const describeTint=(tint,color)=>describe(model(tint,color),v=>v||'',0,{AccentColor:'blue'}).style;
  assert.equal(describeTint('AccentColor').color,'blue');
  assert.equal(describeTint('red')['-exact-tint-color'],undefined);
  assert.equal(describeTint('currentColor','green').color,'green');
  assert.equal(describeTint('unset','red').color,'red');
  assert.equal(transitionCss('opacity 1s, -EXACT-TINT-COLOR 250ms linear'),'opacity 1s, color 250ms linear');
  assert.equal(transitionCss('-exact-tint-color -EXACT-SPRING()'),transitionCss('color -exact-spring()'));
  assert.equal(transitionCss('NONE -exact-spring()'),'none');
  assert.equal(transitionCss('opacity\t-EXACT-SPRING()'),transitionCss('opacity -exact-spring()'));
  for (const bad of ['none -exact-spring(), opacity 1s','opacity 1s, none -exact-spring()',
    'unlisted -exact-spring()', 'stro\u212ae -exact-spring()', 'linear -exact-spring()',
    'opacity-exact-spring()', 'opacity\u00a0-exact-spring()',
    '-exact-spring()opacity', '-exact-spring() 0s 1.s', '-exact-spring() 0s .2.3ms'])
    assert.throws(()=>transitionCss(bad));
  for (const [params,ticks,count,first,last] of [
    ['180,12,1',311,242,'0.002525','1.000382'],
    ['',346,206,'0.002392','0.999297'],
    ['100,20,1',281,205,'0.001570','0.999895'],
    ['100,35,1',624,558,'0.001029','0.999683'],
    ['10,0,1',2400,320,'0.004879','0.021317'],
  ]) {
    const css=transitionCss('scale -exact-spring('+params+')');
    const [duration,curve]=css.slice(6,-1).split('s linear(');
    const stops=curve.split(',');
    assert.equal(Number(duration),ticks/240);
    assert.equal(stops.length,count+2);
    assert.equal(stops[1],first);
    assert.equal(stops.at(-2),last+' 100%');
    assert.equal(stops.at(-1),'1 100%');
  }
  const peer='opacity 200ms cubic-bezier(0.32, 0.72, 0, 1)';
  assert.equal(transitionCss(peer),peer);
  assert.ok(transitionCss(peer+', translate 0s -exact-spring() 150ms').startsWith(peer+',translate '));
  assert.ok(transitionCss('0s -exact-spring() 150ms').endsWith(') 150ms'));
  for (const invalid of ['-exact-spring(1,2)','-exact-spring(0,1,1)','-exact-spring(1,-1,1)',
    '-exact-spring(1,1,0)','1s -exact-spring()','0s -exact-spring() -1ms',
    '-exact-spring(100,1e200,1)','-exact-spring(1000000,0.01,1)'])
    assert.throws(()=>transitionCss('scale '+invalid));
}

export async function spring(get) {
  const timing=await get('hello').evaluate(el=>{
    const css=getComputedStyle(el);
    return [css.transitionProperty,css.transitionDuration,css.transitionTimingFunction];
  });
  assert.deepEqual(timing[0].split(', '),['scale','opacity']);
  const [duration,fade]=timing[1].split(', ').map(parseFloat);
  assert.ok(Math.abs(duration-311/240)<.0001);
  assert.equal(fade,.2);
  assert.ok(timing[2].startsWith('linear('));
  await get('toggle').click();
  assert.equal(await get('hello').evaluate(el=>el.style.scale),'1.5');
  assert.equal(await get('hello').evaluate(el=>el.style.opacity),'0.5');
}
