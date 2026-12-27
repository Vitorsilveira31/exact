// WebGPU renders in a worker in the Rust build. A frame is ready only
// when the canvas actually contains the expected colors at the new size.
import assert from 'node:assert/strict';

export async function meterPaint(page, level, fraction, width) {
  await page.waitForFunction(({level,fraction,width}) => {
    const canvas = document.querySelector('canvas');
    if (!canvas || canvas.width !== width || canvas.getAttribute('aria-description') !== level+' percent')
      return false;
    const probe = new OffscreenCanvas(width,1).getContext('2d');
    probe.drawImage(canvas,0,1,width,1,0,0,width,1);
    const row = probe.getImageData(0,0,width,1).data;
    for (const x of [0.2,0.3,0.35,0.425,0.6,0.7,0.8]) {
      const i = Math.floor(x*width)*4;
      const expected = x < fraction ? [40,180,90,255] : [204,204,204,255];
      if (expected.some((value,j)=>row[i+j] !== value)) return false;
    }
    return true;
  },{level,fraction,width},{timeout:20000});
}

export async function tryMeter(page, id, width, capture) {
  assert.equal(await id('level').innerText(),'Level 0.4');
  const canvas = page.locator('canvas');
  await canvas.click();
  await id('taps').filter({hasText:'Taps 1'}).waitFor();
  await id('high').click();
  await meterPaint(page,75,0.75,width-48);
  await id('low').click();
  await meterPaint(page,25,0.25,width-48);

  const session = await page.context().newCDPSession(page);
  const { x,y } = await canvas.boundingBox();
  const touch = (type,...points) => session.send('Input.dispatchTouchEvent',{
    type,touchPoints:points.map((offset,id)=>({id,x:x+offset,y:y+10})),
  });
  try {
    await touch('touchStart',40);
    await touch('touchStart',40,80);
    await touch('touchMove',40,90);
    await touch('touchMove',40,190);
    await touch('touchEnd');
  } finally {
    await session.detach();
  }
  await id('zoom').filter({hasText:'Zoom 3'}).waitFor();
  await id('taps').filter({hasText:'Taps 3'}).waitFor();
  await meterPaint(page,25,0.75,width-48);
  await page.setViewportSize({width:width+16,height:810});
  await meterPaint(page,25,0.75,width-32);
  await capture();
  await canvas.dispatchEvent('wheel',{deltaY:50,ctrlKey:true});
  await id('zoom').filter({hasText:'Zoom 1.8'}).waitFor();
  await meterPaint(page,25,0.25*3*Math.exp(-0.5),width-32);
}
