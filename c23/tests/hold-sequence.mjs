// The recognizer in host/linux/trials/gtk/hold.contract is a sequence.
// Fix both the scheduled hold and the sample timestamps for the release.
import assert from 'node:assert/strict';

export async function hold(page,shot) {
  const parcel=page.getByTestId('parcel');
  await page.waitForFunction(()=>document.querySelector('[data-testid=parcel]')?.style.touchAction==='none');
  await page.clock.pauseAt(new Date('2026-01-01T00:06:00Z'));
  const box=await parcel.boundingBox();
  async function sample(type,time,x=0,y=0) {
    await parcel.evaluate((el,{type,time,x,y})=>{
      const e=new PointerEvent('pointer'+type,{
        pointerId:5,pointerType:'touch',bubbles:true,isPrimary:true,clientX:x,clientY:y
      });
      Object.defineProperty(e,'timeStamp',{value:time});
      el.dispatchEvent(e);
    },{type,time,x:box.x+30+x,y:box.y+25+y});
  }
  async function state(holds,drops,speed='0, moved nowhere') {
    assert.equal(await page.getByTestId('status').innerText(),'Holds: '+holds+', drops: '+drops);
    assert.equal(await page.getByTestId('speed').innerText(),'Speed: '+speed);
  }
  // Dragging too soon invalidates the hold.
  await sample('down',0);
  await sample('move',25,20);
  await page.clock.runFor(400);
  await sample('up',425,25);
  await state(0,0);
  // Holding alone does not drop. The first slop-crossing move after
  // the next hold sets the anchor, and only later travel is reported.
  await sample('down',500);
  await page.clock.runFor(400);
  await sample('up',900);
  await state(1,0);
  await shot('held');
  await sample('down',1000);
  await page.clock.runFor(400);
  await sample('move',1500,4,3);
  await sample('move',1525,44,15);
  await state(2,0);
  await shot('drag');
  await sample('up',1700,44,15);
  await state(2,1,'0, moved 40, 12 by clause 1');
  await shot('drop');
  // The lift itself supplies the second sample of this flick. Preserve
  // the reference velocity's full precision through string interpolation.
  await sample('down',2000);
  await page.clock.runFor(400);
  await sample('move',2500,8,6);
  await sample('up',2562.5,38,20);
  const speed='255.99999999999997, moved 30, 14 by clause 1';
  await state(3,2,speed);
  await shot('flick');
  await sample('down',3000);
  await page.clock.runFor(400);
  await sample('move',3500,10);
  await sample('move',3550,50);
  await sample('cancel',3600,50);
  await state(4,2,speed);
  await shot('cancel');
}
