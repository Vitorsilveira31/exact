import assert from 'node:assert/strict';

// Feed two synthetic JPEGs in arbitrarily split packets, with a small
// thumbnail-like EOI in metadata. No camera or real receiver participates.
export async function mockVideo(page) {
  await page.addInitScript(()=>{
    const base=window.fetch.bind(window);
    const demo=window.demo={calls:[],stops:0};
    window.fetch=async (url,options)=>{
      if (String(url)!=='http://127.0.0.1:8090/frames') return base(url,options);
      const {method,redirect,credentials,referrerPolicy,signal}=options;
      demo.calls.push([method,redirect,credentials,referrerPolicy]);
      if (demo.calls.length===1) return new Response('Offline',{status:503});
      const frame=document.createElement('canvas');
      frame.width=140; frame.height=90;
      const ctx=frame.getContext('2d');
      ctx.fillStyle='#44aaee'; ctx.fillRect(0,0,140,90);
      const blob=await new Promise(resolve=>frame.toBlob(resolve,'image/jpeg'));
      const jpeg=new Uint8Array(await blob.arrayBuffer());
      const header=new TextEncoder().encode('--test\r\nContent-Type: image/jpeg\r\n\r\n');
      const bytes=Uint8Array.from([...header,255,216,255,225,0,6,255,216,255,217,...jpeg.slice(2)]);
      return new Response(new ReadableStream({
        start(ctrl) {
          const send=()=>{
            ctrl.enqueue(bytes.slice(0,header.length+1));
            ctrl.enqueue(bytes.slice(header.length+1,header.length+5));
            ctrl.enqueue(bytes.slice(header.length+5,-1));
            ctrl.enqueue(bytes.slice(-1));
          };
          send();
          const handle=setInterval(send,300);
          signal.addEventListener('abort',()=>{ clearInterval(handle); ctrl.close(); demo.stops++; });
        },
      }),{headers:{'content-type':'multipart/x-mixed-replace; boundary=test'}});
    };
  });
}
export async function tryViewer(page,capture) {
  const click=name=>page.getByRole('button',{name,exact:true}).click();
  const status=text=>page.getByText(text,{exact:true}).waitFor();
  const video=page.getByRole('img',{name:'Workshop monitor'});
  await status('Live');
  assert(await video.evaluate(el=>el.width===140 && el.height===90 && el.getContext('2d').getImageData(5,5,1,1).data[2]>225));
  await video.click();
  await status('pointerup');
  await capture();
  await click('Pause');
  await status('Paused');
  assert.equal(await page.evaluate(()=>demo.stops),1);
  await click('Resume');
  await status('Live');
  await click('Send input to loopback');
  await video.focus();
  await status('Check the loopback receiver and VIEWER_INPUT_TOKEN.');
  await status('Send input to loopback');
  await page.keyboard.press('Shift');
  await click('Pause');
  assert.equal(await page.evaluate(()=>demo.stops),2);
  const calls=await page.evaluate(()=>demo.calls);
  assert.equal(calls.length,3);
  for (const call of calls) assert.deepEqual(call,['GET','error','omit','no-referrer']);
}
