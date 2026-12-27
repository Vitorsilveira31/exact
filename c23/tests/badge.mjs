import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {bootWeb} from '../web/boot.mjs';

const context={viewport:{width:800,height:600}};
const change=page=>page.evaluate(()=>document.querySelector('button').click());
const tints=page=>page.evaluate(()=>{
  const labels=[...document.querySelectorAll('div')].filter(n=>!n.children.length);
  const fill=n=>getComputedStyle(n).backgroundColor;
  return [fill(document.querySelector('[data-testid=swatch]')),
    ...['State','Token','Hex','Default'].map(t=>fill(labels.find(n=>n.textContent===t).parentElement))];
});
async function checkTints(_,page,body) {
  const cold=await page.context().browser().newPage({...context,javaScriptEnabled:false});
  const ocean='rgb(18, 52, 86)',sky='rgb(171, 205, 239)';
  try {
    await cold.route('**/*',r=>r.fulfill({body,contentType:'text/html'}));
    await cold.goto(page.url());
    const snapshot=await tints(cold),neutral=snapshot[4];
    assert.ok(neutral!==sky && neutral!==ocean);
    assert.deepEqual(snapshot,[ocean,ocean,neutral,ocean,neutral]);
    assert.deepEqual(await tints(page),snapshot);
    await change(page);
    assert.deepEqual(await tints(page),[sky,sky,sky,neutral,neutral]);
    await change(page);
    assert.deepEqual(await tints(page),snapshot);
  } finally {await cold.close();}
}
const media=(session,value)=>session.send('Emulation.setEmulatedMedia',{
  features:[{name:'prefers-contrast',value}]
});
const watch=page=>page.addInitScript(()=>{
  const probe=window.probe={added:[],removed:[],guards:0};
  const native=matchMedia.bind(window);
  window.matchMedia=query=>{
    const list=native(query);
    if (query.startsWith('(prefers-contrast:')) {
      for (const [key,record] of [['addEventListener','added'],['removeEventListener','removed']]) {
        const invoke=list[key].bind(list);
        list[key]=(...args)=>{if(args[0]==='change') probe[record].push(query); return invoke(...args);};
      }
    }
    return list;
  };
  new MutationObserver(records=>{
    for (const record of records) for (const node of record.addedNodes)
      if (node.matches?.('style[data-exact-viewport-pending]')) probe.guards++;
  }).observe(document,{childList:true,subtree:true});
});
async function cycle(page,initial,snapshot) {
  const session=await page.context().newCDPSession(page);
  let ordinary;
  for (const [index,value] of [initial,'more','less','custom','no-preference'].entries()) {
    if (index) await media(session,value);
    await page.waitForFunction(v=>document.querySelector('[data-testid=contrast]')?.textContent===v,value);
    const {roles,highlight,literal}=await page.evaluate(()=>{
      const ref=document.createElement('div');
      ref.style.cssText='background:Highlight;color:HighlightText';
      document.body.append(ref);
      const highlight=[getComputedStyle(ref).backgroundColor,getComputedStyle(ref).color];
      ref.remove();
      const labels=[...document.querySelectorAll('div')].filter(n=>!n.children.length);
      function badge(label) {
        const n=labels.find(n=>n.textContent===label);
        return [getComputedStyle(n.parentElement).backgroundColor,getComputedStyle(n).color];
      }
      return {roles:['Full','Locked','New'].map(badge),literal:badge('Literal'),highlight};
    });
    if (value==='custom') for (const role of roles) assert.deepEqual(role,highlight);
    else {
      ordinary??=roles;
      assert.deepEqual(roles,ordinary);
      assert.equal(roles[0][0],'rgb(255, 141, 40)');
      for (const role of roles) assert.notDeepEqual(role,highlight);
    }
    assert.equal(literal[0],'rgb(255, 149, 0)');
    if (index && snapshot) await snapshot(value);
  }
  await session.detach();
}
async function checkContrast(_,page) {
  const ex=bootWeb(readFileSync('build/app.wasm'));
  ex.ex_init();
  assert.equal(ex.ex_viewport_contrast(4),0);
  assert.equal(ex.ex_viewport_contrast(-1),0);
  const session=await page.context().newCDPSession(page);
  for (const initial of ['no-preference','custom']) {
    if (initial==='custom') {await media(session,initial); await page.reload();}
    const active=await page.evaluate(()=>window.probe);
    assert.equal(active.guards,Number(initial==='custom'));
    const queries=['custom','less','more'].map(v=>'(prefers-contrast: '+v+')');
    assert.deepEqual(active.added.sort(),[...queries,...queries].sort());
    assert.deepEqual(active.removed.sort(),queries);
    await cycle(page,initial);
    await page.evaluate(()=>document.body.dispatchEvent(new Event('exact-retire')));
    assert.deepEqual(await page.evaluate(()=>window.probe.removed.sort()),active.added);
  }
}
export async function badge(check) {
  await check('fixtures/viewport/tints',checkTints,'web/tests',null,null,async(page,snapshot)=>{
    await change(page); await snapshot('sky');
    await change(page); await snapshot('restored');
  },{context});
  await check('fixtures/viewport/contrast',checkContrast,'web/tests',watch,null,
    (page,snapshot)=>cycle(page,'no-preference',snapshot),{context});
}
