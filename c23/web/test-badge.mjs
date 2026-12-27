import assert from 'node:assert/strict';

export async function tryBadge(page,id,capture) {
  const image=page.getByRole('img',{name:'Badge preview'});
  const area=image.locator('canvas');
  const modal=page.getByRole('dialog',{name:'Crop badge'});
  const editor=modal.locator('canvas');
  const pixel=()=>area.evaluate(canvas=>{
    const side=Math.min(canvas.width,canvas.height);
    return [...canvas.getContext('2d').getImageData((canvas.width-side)/2+5,(canvas.height-side)/2+5,1,1).data];
  });
  const ready=text=>page.getByText(text,{exact:true}).waitFor();
  await ready('Original');
  assert.deepEqual(await pixel(),[252,213,90,255]);
  await id('edit').click();
  await ready('960 px');
  const slider=modal.getByLabel('Zoom');
  await slider.press('End');
  await ready('240 px');
  await editor.press('ArrowLeft');
  await modal.getByText('Rotate').click();
  await capture();
  await modal.getByText('Done').click();
  await ready('240 × 240 px');
  assert.match(await image.getAttribute('token'),/^v1\/[^/]+\/360\/372\/240\/1$/);
  assert.equal((await pixel())[3],0);
  await capture();
  const token=await image.getAttribute('token');
  await id('edit').click();
  await ready('960 px');
  const b=await editor.boundingBox();
  await page.mouse.move(b.x+b.width/2,b.y+b.height/2);
  await page.mouse.wheel(0,-100);
  await ready('768 px');
  await page.mouse.down();
  await page.mouse.move(b.x+b.width/2+45,b.y+b.height/2-25);
  await page.mouse.up();
  await page.keyboard.press('Escape');
  await ready('Cancelled. Your badge is unchanged.');
  assert.equal(await image.getAttribute('token'),token);
  await id('reset').click();
  await ready('Original');
  assert.deepEqual(await pixel(),[252,213,90,255]);
  await id('edit').click();
  await modal.getByText('Cancel').click();
  await ready('Cancelled. Your badge is unchanged.');
}
