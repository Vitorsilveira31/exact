import assert from 'node:assert/strict';

// A fresh test origin and synthetic canvas stream keep hardware and the
// system clipboard out of this exercise. Decode the actual bundled label.
export async function mockDevices(page) {
  await page.addInitScript(()=>{
    window.devices = { mode:'deny', streams:[], copied:'' };
    Object.defineProperty(navigator,'clipboard',{value:{
      async writeText(text) {
        if (devices.blockCopy) throw Error('Clipboard denied in test');
        devices.copied=text;
      },
    }});
    Object.defineProperty(navigator,'mediaDevices',{value:{
      async getUserMedia() {
        if (devices.mode==='deny') throw Error('Test permission denied');
        const source = document.createElement('canvas');
        source.width = source.height = 384;
        const ctx = source.getContext('2d');
        if (devices.mode==='qr') ctx.drawImage(devices.qr,0,0);
        const stream = source.captureStream(10);
        devices.streams.push(stream);
        const draw = setInterval(()=>{
          if (!stream.active) return clearInterval(draw);
          if (devices.mode==='qr') ctx.drawImage(devices.qr,0,0);
          else ctx.fillRect(0,0,384,384);
        },75);
        return stream;
      },
    }});
  });
}

export async function tryStock(page,id,capture) {
  const tap = name => id(name).click();
  const has = (name,text) => id(name).filter({hasText:text}).waitFor();
  const read = () => page.evaluate(()=>JSON.parse(localStorage.getItem('dev.exact.stocktake.v1')));
  const qr = page.getByRole('img',{name:'Product code LIME-42'});
  await qr.waitFor();
  await qr.evaluate(el=>{
    devices.qr = document.createElement('canvas');
    devices.qr.width = devices.qr.height = 384;
    devices.qr.getContext('2d').drawImage(el,0,0);
  });
  await tap('scan');
  await has('notice','Camera unavailable');
  await page.evaluate(()=>devices.mode='blank');
  await tap('scan');
  await id('stop').waitFor();
  await tap('stop');
  await has('notice','Scanner closed');
  assert(await page.evaluate(()=>devices.streams.length>=2 && devices.streams.every(stream=>!stream.active)));
  await page.evaluate(()=>devices.mode='qr');
  await tap('scan');
  await has('selected','LIME-42');
  await has('quantity','1');
  assert(await page.evaluate(()=>devices.streams.every(stream=>!stream.active)));
  await tap('more');
  await has('quantity','2');
  await tap('less');
  await has('quantity','1');
  await tap('copy');
  await has('notice','Label copied');
  assert.equal(await page.evaluate(()=>devices.copied),'LIME-42');
  await capture();
  await id('code').fill('bad input!');
  await tap('add');
  await has('notice','letters, digits');
  assert.deepEqual(await read(),[['LIME-42',1]]);
  await id('code').fill('  APPLE_1  ');
  await tap('add');
  await has('selected','APPLE_1');
  await has('total','Total units · 2');
  await page.reload();
  await tap('list');
  await has('summary','APPLE_1');
  assert.equal(await id('summary').innerText(),'APPLE_1  ·  1\nLIME-42  ·  1');
  await capture();
  await page.getByText('Done',{exact:true}).click();
  await tap('sample');
  await has('quantity','2');
  await tap('less');
  await has('quantity','1');
  await tap('less');
  await has('quantity','0');
  assert.deepEqual(await read(),[['APPLE_1',1]]);
  await page.evaluate(()=>devices.blockCopy=true);
  await tap('copy');
  await has('notice','Could not copy');
  await page.evaluate(()=>Storage.prototype.setItem=()=>{ throw Error('Test quota exceeded'); });
  await tap('more');
  await has('notice','letters, digits');
  assert.deepEqual(await read(),[['APPLE_1',1]]);
}
