import assert from 'node:assert/strict';

export async function mockPlayer(page) {
  await page.addInitScript(()=>{
    const log=window.testPlayer={calls:0,plays:0,pauses:0,confirms:[],saved:[],seeks:[]};
    // Silent PCM and two local stand-ins exercise the file grant and the
    // transport without using any audio device, external files or network.
    const wav=new ArrayBuffer(8044), view=new DataView(wav);
    const text=(at,label)=>new Uint8Array(wav,at,label.length).set(new TextEncoder().encode(label));
    const word=(at,n)=>view.setUint16(at,n,true), number=(at,n)=>view.setUint32(at,n,true);
    text(0,'RIFF'); number(4,8036); text(8,'WAVEfmt '); number(16,16); word(20,1); word(22,1);
    number(24,8000); number(28,8000); word(32,1); word(34,8); text(36,'data'); number(40,8000);
    new Uint8Array(wav,44).fill(128);
    window.showOpenFilePicker=async ()=>{
      if (++log.calls===1) throw new DOMException('Try again','AbortError');
      const names=log.calls===2?['playlist.m3u8']:['First.wav','Second.mp3','Third.mp4'];
      return names.map(name=>({getFile:async()=>new File([name.endsWith('wav')?wav:''],name)}));
    };
    const urls=new Map();
    const create=URL.createObjectURL.bind(URL);
    URL.createObjectURL=file=>{const url=create(file);urls.set(url,file);return url;};
    window.confirm=note=>{log.confirms.push(note);return log.confirms.length>1;};
    HTMLAnchorElement.prototype.click=async function() {
      log.saved.push([this.download,await urls.get(this.href).text()]);
    };
    const proto=HTMLMediaElement.prototype;
    Object.defineProperties(proto,{
      src:{get(){return this.local||'';},set(value){
        if (!value.startsWith('blob:') || !urls.has(value)) throw Error('Unexpected media URL');
        this.local=value;
        queueMicrotask(()=>this.dispatchEvent(new Event('durationchange')));
      }},
      duration:{get(){return 120;}},
      currentTime:{get(){return this.seconds||0;},set(v){
        this.seconds=v;
        queueMicrotask(()=>this.dispatchEvent(new Event('timeupdate')));
      }}
    });
    proto.play=async ()=>{log.plays++;};
    proto.pause=()=>{log.pauses++;};
    proto.fastSeek=function(seconds){log.seeks.push(seconds);this.currentTime=seconds;};
  });
}

export async function tryPlayer(page,id,capture) {
  const tap=name=>id(name).click();
  const title=value=>page.waitForFunction(title=>document.title===title+' — Player',value);
  const status=value=>id('status').filter({hasText:value}).waitFor();
  const range=(name,value)=>id(name).evaluate((el,n)=>{el.value=String(n);el.dispatchEvent(new Event('change'));},value);
  const log=()=>page.evaluate(()=>window.testPlayer);
  const choose=page.getByRole('button',{name:'Choose tracks…'});
  await choose.click();
  assert.equal((await log()).calls,2);
  await page.keyboard.press('Control+o');
  await title('First');
  await id('play-2').waitFor();
  assert.equal(await id('time').innerText(),'0:00 / 2:00');
  assert.equal(await page.title(),'First — Player');
  assert.equal(await id('timeline').getAttribute('max'),'120');
  await capture();
  await tap('toggle');
  await status('Now playing');
  assert.equal((await log()).plays,1);
  await tap('mute');
  await range('volume',40);
  assert.equal(await id('audio').evaluate(el=>el.muted && el.volume),.4);
  await tap('speed');
  assert.equal(await id('audio').evaluate(el=>el.playbackRate),1.25);
  await range('timeline',31);
  await tap('mark');
  await tap('ahead10');
  await tap('go-to-mark');
  assert.deepEqual((await log()).seeks,[31,41,31]);
  await page.keyboard.press('5');
  assert.equal((await log()).seeks.at(-1),60);
  await tap('next');
  await title('Second');
  await id('audio').dispatchEvent('ended');
  await title('Third');
  await tap('expand');
  await id('queue').waitFor({state:'hidden'});
  await capture();
  await page.keyboard.press('Escape');
  await id('queue').waitFor();
  await id('video').dispatchEvent('ended');
  await status('Finished');
  await tap('play-0');
  await status('Now playing');
  await tap('toggle');
  await status('Paused');
  await page.keyboard.press('End');
  assert(await id('play-2').evaluate(el=>el===document.activeElement));
  await page.keyboard.press('ArrowUp');
  assert(await id('play-1').evaluate(el=>el===document.activeElement));
  await tap('move-0');
  await tap('last-0');
  await id('play-2').filter({hasText:'First'}).waitFor();
  await tap('undo-order');
  await id('play-0').filter({hasText:'First'}).waitFor();
  await tap('redo-order');
  await id('play-2').filter({hasText:'First'}).waitFor();
  await tap('save-playlist');
  assert.equal((await log()).saved.length,0);
  assert.equal((await log()).confirms.length,1);
  await tap('save-playlist');
  await page.waitForFunction(()=>window.testPlayer.saved.length===1);
  assert.deepEqual((await log()).saved,[['Playlist.m3u8','Second.mp3\nThird.mp4\nFirst.wav\n']]);
  await tap('restore-order');
  await id('play-0').filter({hasText:'First'}).waitFor();
  await tap('shuffle');
  await id('play-1').filter({hasText:'Third'}).waitFor();
  await tap('restore-order');
  await id('play-1').filter({hasText:'Second'}).waitFor();
  await id('move-2').focus();
  await page.keyboard.press('Control+ArrowUp');
  await id('play-1').filter({hasText:'Third'}).waitFor();
  await tap('restore-order');
  await id('play-1').filter({hasText:'Second'}).waitFor();
  if (page.viewportSize().width>=1000) {
    const from=await id('move-2').boundingBox(),to=await id('move-0').boundingBox();
    await page.mouse.move(from.x+10,from.y+10);
    await page.mouse.down();
    await page.mouse.move(to.x+10,to.y+3,{steps:9});
    await page.mouse.up();
    await id('play-0').filter({hasText:'Third'}).waitFor();
  }
  await capture();
  await id('audio').dispatchEvent('error');
  await status('Cannot play this track');
}
