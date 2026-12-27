import assert from 'node:assert/strict';

export async function tryTerminal(page,id,capture) {
  const tap=name=>id(name).click();
  const lines=n=>id('title-'+n).filter({hasText:new RegExp('shell '+n+': [0-9]+ lines')}).waitFor();
  const first=id('terminal-1');
  const content=()=>first.evaluate(el=>el.toDataURL());
  await lines(1);
  await tap('rest');
  const original=await content();
  await first.evaluate(el=>el.dispatchEvent(new WheelEvent('wheel',{deltaY:-400})));
  assert.notEqual(await content(),original);
  await tap('newest');
  assert.equal(await content(),original);
  await first.evaluate(el=>{
    const send=(type,pointerId,clientX)=>el.dispatchEvent(new PointerEvent('pointer'+type,{pointerId,clientX,clientY:10,pointerType:'touch'}));
    send('down',1,20); send('down',2,60); send('move',2,100); send('up',2,100); send('up',1,20);
  });
  assert.notEqual(await content(),original);
  await tap('measure');
  await page.waitForFunction(()=>document.querySelector('[data-testid="terminal-1"]').getContext('2d').getImageData(5,1,1,1).data[0]===0);
  await capture();
  // Advance the browser's test clock rather than sleeping through a minute.
  await page.evaluate(()=>{
    const time=performance.now.bind(performance);
    performance.now=()=>time()+61000;
  });
  await id('title-1').filter({hasText:'frames,'}).waitFor();
  await tap('lines');
  for (let n=2;n<=5;++n) await tap('open');
  await id('title-5').filter({hasText:'Only four terminals'}).waitFor();
  await lines(4);
  await tap('close-2');
  await id('terminal-2').waitFor({state:'hidden'});
  await lines(5);
  await tap('rest');
  await capture();
}
