import { expect, test } from 'bun:test';
import { once, rejectionMessage } from './differential.mjs';

function countPresentedGeometry(){
  window.presentedGeometry={rects:0,observed:0,entries:0};
  const nativeRect=Element.prototype.getBoundingClientRect;
  Element.prototype.getBoundingClientRect=function(){
    if(this.dataset?.testid?.startsWith('row-'))window.presentedGeometry.rects++;
    return nativeRect.call(this);
  };
  const NativeObserver=IntersectionObserver;
  window.IntersectionObserver=class extends NativeObserver{
    constructor(callback,options){
      super((entries,observer)=>{window.presentedGeometry.entries+=entries.length;callback(entries,observer);},options);
    }
    observe(target){window.presentedGeometry.observed++;return super.observe(target);}
  };
}
async function visibilityCost(page,port,size,{fill,frames,scroll}){
  await fill(page,size);
  await frames(page);
  await page.evaluate(()=>{window.presentedGeometry={rects:0,observed:0,entries:0};});
  const started=performance.now();
  await scroll(page,port,792);
  await frames(page);
  const work=await page.evaluate(()=>window.presentedGeometry);
  expect(work.rects,'visible reports read the realized band').toBeGreaterThan(0);
  expect(work.rects,'visible reports read at most four bands').toBeLessThanOrEqual(36);
  expect(work.observed,'observers attach only to the entering band').toBeLessThanOrEqual(12);
  expect(work.entries,'observer callbacks stay within two bands').toBeLessThanOrEqual(24);
  console.log(JSON.stringify({operation:'visible reports',port,size,...work,elapsedMs:performance.now()-started}));
}

/** Visible reports and their observers cost what the presented band holds, not the list. */
export function registerVisibleReports({ changeDocument, withPage, ...drive }) {
  test('visible reports and observation scale with the presented band',async()=>{
    for(const port of ['document','element']){
      for(const size of [84,840])await withPage(port,'development',page=>visibilityCost(page,port,size,drive),
        '-visibility-events',countPresentedGeometry);
    }
  });
  test('seed repeats layout reads on every realized row',async()=>{
    changeDocument('element-development-visibility-events','-reads',html=>once(html,
      'for(const [i,slot]of slots){\n    if(i>=index)continue;',
      'for(const [i,slot]of slots){for(let k=0;k<12;k++)slot.firstElementChild.getBoundingClientRect();\n    if(i>=index)continue;'));
    expect(await rejectionMessage(withPage('element','development',page=>visibilityCost(page,'element',840,drive),
      '-visibility-events-reads',countPresentedGeometry))).toMatch('visible reports read at most four bands');
  });
}
