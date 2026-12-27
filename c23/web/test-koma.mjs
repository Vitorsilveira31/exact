import assert from 'node:assert/strict';

export async function mockDisplay(page) {
  await page.addInitScript(()=>{
    window.fake={calls:0,deny:false};
    Object.defineProperty(navigator,'mediaDevices',{value:{
      async getDisplayMedia(options) {
        fake.calls++;
        if (fake.deny || options.audio!==false) throw new DOMException('Denied in test','NotAllowedError');
        const canvas=document.createElement('canvas');
        canvas.width=320; canvas.height=180;
        const ctx=canvas.getContext('2d');
        fake.stream=canvas.captureStream(10);
        const timer=setInterval(()=>{
          if (!fake.stream.active) return clearInterval(timer);
          ctx.fillRect(0,0,320,180);
        },75);
        return fake.stream;
      },
    }});
  });
}

export async function tryCapture(page,id,capture) {
  const button=page.getByRole('button',{name:'Capture all displays'});
  assert(await page.evaluate(()=>fake.calls===0));
  await button.click();
  await id('status').filter({hasText:'320 × 180 px'}).waitFor();
  assert(await button.isDisabled());
  assert(await page.evaluate(()=>fake.calls===1 && !fake.stream.active && !localStorage.length));
  await capture();
  await page.reload();
  await id('ready').waitFor();
  await page.evaluate(()=>fake.deny=true);
  await page.keyboard.press('Control+Shift+PrintScreen');
  await id('status').filter({hasText:'Capture failed'}).waitFor();
  assert(await button.isDisabled());
  assert.equal(await page.evaluate(()=>fake.calls),1);
}
