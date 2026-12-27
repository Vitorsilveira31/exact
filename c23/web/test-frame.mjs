import assert from 'node:assert/strict';

export async function mockCamera(page) {
  await page.addInitScript(()=>{
    window.mock={allow:false,requests:0,copied:''};
    Object.defineProperty(navigator,'clipboard',{value:{
      async writeText(text) { mock.copied=text; },
    }});
    Object.defineProperty(navigator,'mediaDevices',{value:{
      async getUserMedia(options) {
        mock.requests++;
        if (!mock.allow) throw new DOMException('Denied in test','NotAllowedError');
        if (options.audio!==false) throw Error('Audio requested');
        const canvas=document.createElement('canvas');
        canvas.width=240;canvas.height=320;
        const ctx=canvas.getContext('2d');
        ctx.fillStyle='#cc5511';
        const stream=canvas.captureStream(10);
        const timer=setInterval(()=>{
          if (!stream.active) return clearInterval(timer);
          ctx.fillRect(0,0,240,320);
        },50);
        mock.stream=stream;
        return stream;
      },
    }});
  });
}
export async function tryFrame(page,id,capture) {
  const click=s=>page.getByText(s,{exact:true}).click();
  const ready=s=>page.getByText(s,{exact:true}).waitFor();
  const finder=page.locator('#finder');
  await click('Try sample');
  await ready('SAMPLE');
  await id('grid').click();
  assert.equal(await finder.getAttribute('grid'),'true');
  await capture();
  await id('timer').click();
  await id('shutter').click();
  await ready('CAPTURING');
  await ready('COLOR PICKER');
  assert.match(await id('copy').innerText(),/Copy #[A-F0-9]{6}/);
  const before=await id('copy').innerText();
  const b=await finder.boundingBox();
  await page.mouse.click(b.x+b.width*.76,b.y+b.height*.83);
  const changed=await id('copy').innerText();
  assert.notEqual(before,changed);
  await id('copy').click();
  assert.equal(await page.evaluate(()=>mock.copied),changed.slice(-7));
  await capture();
  assert.equal(await page.evaluate(()=>mock.requests),0);
  await id('retake').click();
  await id('timer').click();
  await click('Return to camera');
  await click('Enable camera');
  await ready('Allow camera access in Settings.');
  await click('Open Settings');
  await click('Retry');
  await page.evaluate(()=>mock.allow=true);
  await click('Enable camera');
  await ready('LIVE');
  await id('shutter').click();
  await ready('COLOR PICKER');
  assert.match(await id('copy').innerText(),/Copy #C[A-F0-9]5[A-F0-9]1[A-F0-9]/);
  assert(await page.evaluate(()=>mock.requests===2 && !mock.stream.active));
  await id('retake').click();
  await ready('Enable camera');
}
