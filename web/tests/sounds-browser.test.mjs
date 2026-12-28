import {afterAll, beforeAll, expect, test} from 'bun:test';
import {copyFileSync, mkdtempSync, mkdirSync, readFileSync, rmSync, writeFileSync} from 'node:fs';
import {join} from 'node:path';
import {tmpdir} from 'node:os';
import {suiteBrowser} from '../../tools/browser/launch.mjs';
import {webPublisher} from './support/browser.mjs';

const source = `sound "assets/pulse.wav"
type Hit = { src: string, at: number, gain: number, group: string }
component Pad:
  action hit:
    playSound("assets/pulse.wav", gain=0.8, group="pad")
  action hits:
    playSounds([${[100,225,350].map(at => `Hit(src="assets/pulse.wav", at=performanceNow() + ${at}, gain=0.8, group="pad")`).join(', ')}])
  action slide:
    setSounds(group="pad", playbackRate=2, pan=1)
  action quiet:
    stopSounds(group="pad")
  action loose:
    playSound("assets/pulse.wav")
  action ungrouped:
    stopSounds(group="")
  view:
    column:
      button "Hits" press=hits
      button "Slide" press=slide
      button "Quiet" press=quiet
      button "Hit" press=hit
      button "Loose" press=loose
      button "Ungrouped" press=ungrouped
`;

test('scheduled group hits, live rate and stop reach Chrome output', async () => {
  const app = mkdtempSync(join(tmpdir(), 'exact-pad-')), out = join(app, 'site');
  const cli = webPublisher(process.env.EXACT_WEB_PUBLISHER);
  let browser, server;
  try {
    mkdirSync(join(app, 'assets'));
    // A one-second periodic probe with a known maximum difference between adjacent samples.
    const header = readFileSync(join(import.meta.dir,'../../semantics/corpus/actions/assets/tick.wav')).subarray(0,44);
    const pcm = Buffer.alloc(96000);
    for(let i=0;i<48000;i++) pcm.writeInt16LE(Math.round(12000*Math.cos(i*Math.PI/96)), i*2);
    header.writeUInt32LE(pcm.length+36,4);
    header.writeUInt32LE(pcm.length,40);
    writeFileSync(join(app,'assets/pulse.wav'), Buffer.concat([header,pcm]));
    writeFileSync(join(app,'app.json'), '{"name":"Pad","app":{"name":"Pad","id":"dev.exact.pad"}}');
    const check = text => {
      writeFileSync(join(app,'app.contract'),text);
      return Bun.spawnSync([cli,'check','web','--json'], {cwd:app});
    };
    const refused = check(source.replace(/^sound .*\n/, ''));
    expect(refused.exitCode).toBe(1);
    expect(refused.stdout.toString()).toContain('type-sound-undeclared');
    const quiet = body => `component Pad:
  action quiet:
    ${body}
  view:
    button "Quiet" press=quiet
`;
    const silent = check(quiet('stopSounds()\n    setSounds(gain=0)'));
    expect(silent.exitCode, silent.stdout.toString()).toBe(0);
    const publish = (text, name) => {
      const site = join(app,name);
      check(text);
      const built = Bun.spawnSync([cli,'--static-web','build',app,'--out',site,'--json']);
      expect(built.exitCode, built.stdout.toString()).toBe(0);
      return {html:readFileSync(join(site,'index.html'),'utf8'),
        wavs:[...new Bun.Glob('**/*.wav').scanSync(site)].map(path => path.split('/').pop().split('.')[0]).sort()};
    };
    // Without a declared sound, a stop costs no more than an assignment that does nothing.
    expect(publish(quiet('stopSounds()'),'stopped').html.length)
      .toBeLessThanOrEqual(publish(quiet('let nothing = 0'),'nothing').html.length+1);
    for (const name of ['other','unused']) copyFileSync(join(app,'assets/pulse.wav'),join(app,`assets/${name}.wav`));
    const declared = ['pulse','other','unused'].map(name => `sound "assets/${name}.wav"\n`).join('');
    const guarded = command => `${declared}type Page = { platform: string }
component Pad:
  resource page = exactPage() as shape Page
  action quiet:
    ${command}
    if page.platform != "web":
      playSound("assets/other.wav")
  view:
    button "Quiet" press=quiet
`;
    expect(publish(guarded('stopSounds()'),'silent').wavs).toEqual([]);
    const played = publish(guarded('playSound("assets/pulse.wav", at=performanceNow() + 100, group="pad")'),'played');
    expect(played.wavs).toEqual(['pulse']);
    expect(played.html).not.toContain('assets/other');
    // A page pays for loops only when its app writes `loop=`.
    expect(played.html).not.toContain('OfflineAudioContext');
    expect(publish(guarded('playSound("assets/pulse.wav", loop=page.platform == "web")'),'looped').html).toContain('OfflineAudioContext');
    expect(publish(guarded('playSound(performanceNow() < 0 ? "assets/other.wav" : "assets/pulse.wav")'),'chosen').wavs)
      .toContain('other');
    expect(publish(guarded('playSounds([])'),'listed').wavs).toEqual(['other','pulse','unused']);
    const result = check(source);
    expect(result.exitCode, result.stdout.toString()).toBe(0);
    const build = Bun.spawnSync([cli,'--static-web','build',app,'--out',out,'--json']);
    expect(build.exitCode, build.stdout.toString()).toBe(0);
    server = Bun.serve({hostname:'127.0.0.1',port:0,fetch(req) {
      const path = new URL(req.url).pathname;
      return new Response(Bun.file(join(out,path==='/'?'index.html':path)));
    }});
    browser = await suiteBrowser();
    const page = await browser.newPage();
    await page.addInitScript(() => {
      globalThis.exactClock = {now:()=>1234};
      // Model 10 ms output latency and an origin different from the document's.
      globalThis.AudioContext = class extends OfflineAudioContext {
        constructor() {super(2, 36000, 48000); globalThis.ctx = this;}
        get state() {return this.allowed ? 'running' : 'suspended';}
        resume() {this.allowed = true; return Promise.resolve();}
        getOutputTimestamp() {return {contextTime:0,performanceTime:1244};}
        async decodeAudioData(bytes) {
          const decoded = await super.decodeAudioData(bytes);
          globalThis.decodes = (globalThis.decodes || 0)+1;
          return decoded;
        }
      };
    });
    await page.goto(server.url.href);
    await page.waitForFunction(()=>globalThis.decodes);
    await page.evaluate(() => document.querySelectorAll('button')[3].click());
    await page.getByText('Hits').click();
    const samples = await page.evaluate(async () => {
      const slide = ctx.suspend(.4), stop = ctx.suspend(.6);
      const rendering = ctx.startRendering();
      await slide;
      document.querySelectorAll('button')[1].click();
      await OfflineAudioContext.prototype.resume.call(ctx);
      await stop;
      document.querySelectorAll('button')[2].click();
      await OfflineAudioContext.prototype.resume.call(ctx);
      const audio = await rendering;
      const left = audio.getChannelData(0), right = audio.getChannelData(1);
      const range = (start,end) => right.slice(start*48,end*48);
      const crossings = data => data.filter((x,i)=>x>=0 && data[i-1]<0).length;
      return {decodes, blocked:range(0,80).every(x=>x===0), hits:[90,215,340].map(t=>range(t-5,t+5).findIndex((x,i,a)=>x>.18 && a[i-1]<.05)/48-5),
        before:crossings(range(350,390)), after:crossings(range(450,490)),
        jump:Math.max(...range(395,430).map((x,i,a)=>Math.abs(x-(a[i-1]??x)))),
        panned:left.slice(480*48,500*48).every(x=>Math.abs(x)<.001),
        silent:[left,right].every(data=>data.slice(605*48).every(x=>x===0))};
    });
    console.info(samples);
    for(const delta of samples.hits) expect(Math.abs(delta)).toBeLessThan(3);
    expect(samples).toMatchObject({decodes:1,blocked:true,before:10,after:20,panned:true,silent:true});
    expect(samples.jump).toBeLessThan(.025);

    // Also exercise a real gesture and context, with teardown before the last hit.
    const live = await browser.newPage();
    await live.addInitScript(() => {
      const {start, stop} = AudioBufferSourceNode.prototype;
      globalThis.ends = [];
      globalThis.cancelled = 0;
      AudioBufferSourceNode.prototype.stop = function(time) {
        if (time===0) cancelled++;
        return stop.call(this,time);
      };
      AudioBufferSourceNode.prototype.start = function(...args) {
        ends.push(new Promise(done => this.addEventListener('ended', () => done())));
        if (ends.length===3) queueMicrotask(() => document.body.dispatchEvent(new Event('exact-retire')));
        return start.apply(this,args);
      };
    });
    await live.goto(server.url.href);
    await live.getByText('Hits').click();
    await live.waitForFunction(()=>ends.length===3, null, {timeout:5000});
    const ended = await live.evaluate(async () => {
      await Promise.all(ends);
      return cancelled;
    });
    expect(ended).toBe(3);

    // Fail the first download. Open audio 101 ms after the press and finish the retry at 250 ms.
    const held = await browser.newPage();
    await held.addInitScript(() => {
      globalThis.time = 400;
      let prerendering = true;
      Object.defineProperty(document, 'prerendering', {get:()=>prerendering});
      globalThis.activate = () => {
        time = 1000;
        prerendering = false;
        document.dispatchEvent(new Event('prerenderingchange'));
        return document.body._exactClockOrigin;
      };
      globalThis.exactClock = {now:()=>time};
      globalThis.calls = [];
      globalThis.dropped = 0;
      const load = globalThis.fetch, warn = console.warn;
      globalThis.fetch = (...args) => {
        globalThis.fetch = async (...args) => {
          await new Promise(done => { globalThis.arrive = done; });
          return load(...args);
        };
        return Promise.reject(new TypeError('offline'));
      };
      console.warn = (...args) => { if (args[0]==='Sound dropped') dropped++; warn(...args); };
      for (const name of ['start','stop'])
        AudioBufferSourceNode.prototype[name] = function(at) { calls.push([name, Math.round(at*1000)]); };
      globalThis.AudioContext = class extends OfflineAudioContext {
        constructor() {super(2, 36000, 48000);}
        get state() {return this.allowed ? 'running' : 'suspended';}
        resume() {return this.opening ??= new Promise(done => { globalThis.open = () => { this.allowed = true; done(); }; });}
        getOutputTimestamp() {return {contextTime:0,performanceTime:0};}
      };
    });
    await held.goto(server.url.href);
    await held.waitForFunction(()=>dropped===1);
    expect(await held.evaluate(() => activate())).toBe(1000);
    await held.getByText('Loose', {exact:true}).click();
    await held.getByText('Hits').click();
    await held.evaluate(async () => {
      time = 1101;
      open();
      await new Promise(done => setTimeout(done));
      time = 1250;
      arrive();
    });
    // The loose hit is too late for the device and the one due at 1100 for its file. The others keep their times.
    await held.waitForFunction(()=>calls.length>=3, null, {timeout:5000});
    expect(await held.evaluate(() => ({calls,dropped})))
      .toEqual({calls:[['start',124],['stop',249],['start',249]],dropped:3});
    await held.evaluate(() => { calls.length = 0; });
    await held.getByText('Loose', {exact:true}).click();
    await held.getByText('Ungrouped').click();
    expect(await held.evaluate(() => calls)).toEqual([['start',0],['stop',0]]);
  } finally {
    await browser?.close();
    server?.stop(true);
    rmSync(app,{recursive:true,force:true});
  }
},30000);

test('a loop joins its ends and stops with its page', async () => {
  const app = mkdtempSync(join(tmpdir(), 'exact-loop-')), out = join(app, 'site');
  const cli = webPublisher(process.env.EXACT_WEB_PUBLISHER);
  let browser, server;
  try {
    mkdirSync(join(app, 'assets'));
    // 100 whole cycles of 441 Hz at a rate that the output does not have.
    const header = readFileSync(join(import.meta.dir,'../../semantics/corpus/actions/assets/tick.wav')).subarray(0,44);
    const pcm = Buffer.alloc(20000);
    for(let i=0;i<10000;i++) pcm.writeInt16LE(Math.round(12000*Math.cos(i*Math.PI/50)), i*2);
    header.writeUInt32LE(pcm.length+36,4);
    header.writeUInt32LE(44100,24);
    header.writeUInt32LE(88200,28);
    header.writeUInt32LE(pcm.length,40);
    writeFileSync(join(app,'assets/hum.wav'), Buffer.concat([header,pcm]));
    writeFileSync(join(app,'app.json'), '{"name":"Loop","app":{"name":"Loop","id":"dev.exact.loop"}}');
    writeFileSync(join(app,'app.contract'), `sound "assets/hum.wav"
routes nav:
  home "/":
    song "/song"
    more "/more" modal
component App:
  action loop:
    playSound("assets/hum.wav", loop=true)
  action once:
    playSound("assets/hum.wav")
  action soften:
    setSounds(gain=0.5, playbackRate=1.5, ramp=100)
  action open(path: string):
    nav = push(nav, path)
  action leave:
    nav = back(nav)
  view:
    main navigationBack="leave":
      button "Loop" press=loop
      button "Once" press=once
      button "Soften" press=soften
      button "Song" press=open("/song")
      button "More" press=open("/more")
      button "Back" press=leave
`);
    const build = Bun.spawnSync([cli,'--static-web','build',app,'--out',out,'--json']);
    expect(build.exitCode, build.stdout.toString()).toBe(0);
    server = Bun.serve({hostname:'127.0.0.1',port:0,fetch(req) {
      const path = new URL(req.url).pathname, file = Bun.file(join(out,path));
      return new Response(path.includes('.') ? file : Bun.file(join(out,'index.html')), path.includes('.') ? {} : {headers:{'content-type':'text/html'}});
    }});
    browser = await suiteBrowser();
    const open = async () => {
      const page = await browser.newPage();
      await page.addInitScript(() => {
        globalThis.exactClock = {now:()=>0};
        globalThis.decodes = 0;
        globalThis.stops = [];
        const {decodeAudioData} = BaseAudioContext.prototype, {start,stop} = AudioBufferSourceNode.prototype;
        BaseAudioContext.prototype.decodeAudioData = function(bytes) {
          return decodeAudioData.call(this,bytes).then(data => { decodes++; return data; });
        };
        let count = 0;
        AudioBufferSourceNode.prototype.start = function(...args) { this.voice = ++count; return start.apply(this,args); };
        AudioBufferSourceNode.prototype.stop = function(...args) { stops.push(this.voice); return stop.apply(this,args); };
        globalThis.AudioContext = class extends OfflineAudioContext {
          constructor() {super(2, 48000, 48000); globalThis.ctx = this;}
          get state() {return this.allowed ? 'running' : 'suspended';}
          resume() {this.allowed = true; return Promise.resolve();}
        };
      });
      await page.goto(server.url.href);
      await page.waitForFunction(()=>decodes===1);
      return page;
    };
    const press = (page, name) => page.getByRole('button',{name,exact:true}).click();
    const left = await open();
    await press(left,'Loop');
    await press(left,'Once');
    await press(left,'More');
    await press(left,'Loop');
    expect(await left.evaluate(() => stops)).toEqual([]);
    // What the modal started ends with it, and the page beneath it stayed.
    await press(left,'Back');
    expect(await left.evaluate(() => stops)).toEqual([3]);
    await press(left,'Song');
    expect(await left.evaluate(() => stops)).toEqual([3,1]);
    await press(left,'Loop');
    await left.goBack();
    await left.waitForFunction(() => stops.length===3);
    expect(await left.evaluate(() => stops)).toEqual([3,1,4]);

    const heard = await open();
    await press(heard,'Loop');
    const samples = await heard.evaluate(async () => {
      const soften = ctx.suspend(.4), rendering = ctx.startRendering();
      await soften;
      // The clip ends for the second time in the middle of this change.
      [...document.querySelectorAll('button')].find(b => b.textContent==='Soften').click();
      await OfflineAudioContext.prototype.resume.call(ctx);
      const right = (await rendering).getChannelData(1);
      const range = (start,end) => right.slice(start*48,end*48);
      const step = data => Math.max(...data.map((x,i,a) => Math.abs(x-(a[i-1]??x))));
      return {before:step(range(10,400)), during:step(range(400,520)),
        after:Math.max(...range(600,990)), cycles:range(600,900).filter((x,i,a) => x>=0 && a[i-1]<0).length};
    });
    console.info(samples);
    // The steepest step of the tone itself is 0.015 at first.
    expect(samples.before).toBeLessThan(.0155);
    expect(samples.during).toBeLessThan(.0155);
    expect(Math.abs(samples.after-.129)).toBeLessThan(.003);
    expect(Math.abs(samples.cycles-198.45)).toBeLessThan(1.5);
  } finally {
    await browser?.close();
    server?.stop(true);
    rmSync(app,{recursive:true,force:true});
  }
},60000);

for (const key of ['id', 'url']) test(`a loop goes on under a sheet that its page asks for, where the ${key} is the key`, async () => {
  const app = mkdtempSync(join(tmpdir(), 'exact-asked-')), out = join(app, 'site');
  let server;
  try {
    mkdirSync(join(app,'assets'));
    copyFileSync(join(import.meta.dir,'../../semantics/corpus/actions/assets/tick.wav'),join(app,'assets/hum.wav'));
    writeFileSync(join(app,'app.json'), '{"name":"Asked","app":{"name":"Asked","id":"dev.exact.asked"}}');
    // `declared` is a modal route. `asked`, `mode` and `flat` ask for another presentation than theirs.
    const source = `sound "assets/hum.wav"
routes nav:
  home "/":
    song "/song"
    declared "/declared" modal
    asked "/asked"
    mode "/mode"
    flat "/flat" modal
component App:
  state sheet = true
  action loop:
    playSound("assets/hum.wav", loop=true)
  action change:
    sheet = !sheet
  action open(path: string):
    nav = push(nav, path)
  action leave:
    nav = back(nav)
  view:
    main navigationKey=\`\${top(nav).${key}}\` navigationBack="back" width="100%" height="100%":
      for e in stack(nav) key=e.id:
        column navigationKey=\`\${e.${key}}\` navigationPresentation=(e.name == "asked" ? "modal" : e.name == "mode" && sheet ? "modal" : e.name == "flat" ? "push" : "") background-color="white" position="absolute" inset=0:
          button "Loop" press=loop
          button "Change" press=change
          button "Song" press=open("/song")
          button "Declared" press=open("/declared")
          button "Asked" press=open("/asked")
          button "Mode" press=open("/mode")
          button "Flat" press=open("/flat")
          button "Back" id="back" press=leave
`;
    const publish = (source, out) => {
      writeFileSync(join(app,'app.contract'), source);
      const build = Bun.spawnSync([webPublisher(process.env.EXACT_WEB_PUBLISHER),'--static-web','build',app,'--out',out,'--json']);
      expect(build.exitCode, build.stdout.toString()).toBe(0);
      return readFileSync(join(out,'index.html'),'utf8');
    };
    // A page names its visit only in an app that repeats a sound.
    expect(publish(source.replace(', loop=true',''), join(app,'once'))).not.toContain('data-exact-visit');
    expect(publish(source, out)).toContain('data-exact-visit');
    server = Bun.serve({hostname:'127.0.0.1',port:0,fetch(req) {
      const path = new URL(req.url).pathname;
      return path.includes('.') ? new Response(Bun.file(join(out,path)))
        : new Response(Bun.file(join(out,'index.html')), {headers:{'content-type':'text/html'}});
    }});
    const page = await shared.newPage();
    page.setDefaultTimeout(5000);
    await page.addInitScript(() => {
      globalThis.sounding = 0;
      const {start,stop} = AudioBufferSourceNode.prototype;
      AudioBufferSourceNode.prototype.start = function(...args) { sounding++; return start.apply(this,args); };
      AudioBufferSourceNode.prototype.stop = function(...args) { sounding--; return stop.apply(this,args); };
    });
    await page.goto(server.url.href);
    const press = name => page.getByRole('button',{name,exact:true}).last().click();
    const playing = async (count, why) => {
      await page.waitForFunction(count => globalThis.sounding===count, count).catch(() => {});
      expect(await page.evaluate(() => globalThis.sounding), why).toBe(count);
    };
    for (const sheet of ['Declared','Asked','Mode']) {
      await press('Loop');
      await playing(1, sheet);
      await press(sheet);
      await playing(1, `under ${sheet}`);
      // What the sheet starts ends with it.
      await press('Loop');
      await playing(2, `in ${sheet}`);
      await press('Back');
      await playing(1, `after ${sheet}`);
      await press('Song');
      await playing(0, 'behind a page');
      await press('Back');
    }
    await press('Loop');
    await press('Flat');
    await playing(0, 'behind a modal route that asks to be a page');
    await press('Back');
    // A sheet that becomes a page covers the one beneath.
    await press('Loop');
    await press('Mode');
    await playing(1, 'under a sheet');
    await press('Change');
    await playing(0, 'behind a sheet that became a page');
    await page.close();
  } finally {
    server?.stop(true);
    rmSync(app,{recursive:true,force:true});
  }
},60000);

// Run the player alone against a clock that the test sets and files that the test delivers.
async function player(browser, loops = false) {
  const page = await browser.newPage();
  await page.evaluate(script => {
    globalThis.time = 0;
    globalThis.exactClock = {now:()=>time};
    globalThis.log = [];
    globalThis.voices = [];
    globalThis.drops = 0;
    globalThis.resumes = 0;
    globalThis.requests = {};
    const ms = t => Math.round(t*1000);
    console.warn = why => { if (why==='Sound dropped') drops++; };
    globalThis.answer = (body,status=200) => ({ok:status<300, status, arrayBuffer:async () => body});
    // `a` arrives at once. The test answers each request for `b`.
    globalThis.fetch = url => url==='/a' ? Promise.resolve(answer('a'))
      : new Promise((done,fail) => { (requests[url] ??= []).push({done,fail}); });
    globalThis.AudioContext = class extends OfflineAudioContext {
      constructor() {super(2, 48000, 48000); globalThis.ctx = this;}
      get currentTime() {return time/1000;}
      get state() {return this.allowed ? 'running' : 'suspended';}
      resume() {
        resumes++;
        return this.opening ??= new Promise(done => { globalThis.open = () => { this.allowed = true; done(); }; });
      }
      // Successive readings of the output clock differ by 10 microseconds.
      getOutputTimestamp() {return {contextTime:time/1000-(this.reading = !this.reading)*1e-5,performanceTime:time};}
      async decodeAudioData(file) {
        log.push(['decode',file]);
        return this.createBuffer(1,48000,48000);
      }
      createBufferSource() {
        const source = super.createBufferSource(), voice = [];
        source.start = at => { voice[0] = ms(at); voices.push(voice); log.push(['start',ms(at)]); };
        source.stop = at => { voice[1] = ms(at); log.push(['stop',ms(at)]); };
        const {playbackRate} = source;
        playbackRate.setValueAtTime = (x,at) => log.push(['rate',x,ms(at)]);
        playbackRate.linearRampToValueAtTime = (x,at) => log.push(['ramp',x,ms(at)]);
        return source;
      }
    };
    globalThis.sound = new Function('r',script)(document.body);
    globalThis.OfflineAudioContext = class { decodeAudioData(file) { return ctx.decodeAudioData(file); } };
    // Settle the promises of a delivered file.
    globalThis.settle = () => new Promise(done => setTimeout(done));
  }, `const SOUND_FILES=[['a',['/a',1]],['b',['/b',1]]];${select(oneRoute,'loop',loops)}`);
  return page;
}
const playerSource = readFileSync(process.env.EXACT_SOUND_PLAYER ?? join(import.meta.dir,'../src/sounds.js'),'utf8')+';return soundCommand;';
// The publisher keeps one side of each alternative.
const select = (source, name, yes) => source.replace(
  new RegExp(`/\\*${name}\\{\\*/([^]*?)/\\*\\}else\\{\\*/([^]*?)/\\*\\}${name}\\*/`,'g'), yes ? '$1' : '$2');
// `loop-asked` and `loop-modal` lie inside `loop-routes`, and that inside `loop`.
const oneRoute = ['loop-asked','loop-modal','loop-routes'].reduce((source,name) => select(source,name,false),playerSource);
const unlock = async page => {
  await page.mouse.click(5,5);
  await page.evaluate(async () => { open(); await settle(); log.length = 0; drops = 0; });
};

let shared;
beforeAll(async () => { shared = await suiteBrowser(); });
afterAll(() => shared?.close());

test('one press unlocks once, and an error answer is a failed file', async () => {
  const page = await player(shared);
  await page.mouse.click(5,5);
  expect(await page.evaluate(() => resumes)).toBe(1);
  const run = await page.evaluate(async () => {
    open();
    await settle();
    sound(['playSound','b']);
    requests['/b'].shift().done(answer('missing',404));
    await settle();
    const failed = {drops, voices:voices.length, decoded:log.filter(([name,file]) => name==='decode' && file!=='a')};
    sound(['playSound','b']);
    requests['/b'].shift().done(answer('b'));
    await settle();
    return {failed, voices:voices.length};
  });
  expect(run).toEqual({failed:{drops:1,voices:0,decoded:[]},voices:1});
}, 30000);

test('a glide runs while the file loads', async () => {
  const page = await player(shared);
  await unlock(page);
  const run = await page.evaluate(async () => {
    sound(['playSound','b']);
    sound(['setSounds',null,null,2,null,100]);
    time = 50;
    requests['/b'].shift().done(answer('b'));
    await settle();
    const begun = log.splice(0);
    // The rate reaches 2 at 100 ms after 87.5 ms of the file, so the clip ends at 556.25 ms.
    const alive = [];
    for (time of [556,557]) {
      sound(['setSounds',null,null,2]);
      alive.push(log.splice(0).length>0);
    }
    return {begun,alive};
  });
  expect(run).toEqual({begun:[['decode','b'],['rate',1.5,50],['ramp',2,100],['start',50]],alive:[true,false]});
}, 30000);

test('a voice ends when its replacement starts, not when it is asked for', async () => {
  const page = await player(shared);
  await unlock(page);
  const run = await page.evaluate(async () => {
    const seen = {};
    for (const outcome of ['failed','late','ready']) {
      time += 2000;
      log.length = 0;
      const asked = time;
      const at = list => list.map(([name,at]) => [name,at-asked]);
      const calls = () => at(log.filter(([name]) => name==='start' || name==='stop'));
      sound(['playSound','a',null,null,'pad']);
      time += 10;
      sound(['playSound','b',null,null,'pad']);
      const waiting = calls();
      time += outcome==='late' ? 101 : 40;
      const request = requests['/b'].shift();
      if (outcome==='failed') request.fail(new TypeError('offline'));
      else request.done(answer('b'));
      await settle();
      seen[outcome] = {waiting, then:calls().slice(waiting.length)};
      if (outcome==='late') {
        // Decoding succeeded for a voice that came too late. Load the file again.
        document._exactSounds.buffers.delete('/b');
      }
    }
    voices = [];
    const due = time+300;
    for (let turn=0; turn<3; turn++) {
      time += 10;
      sound(['playSound','a',due,null,'tied']);
    }
    seen.tied = voices.map(([start,end]) => start===end);
    return seen;
  });
  const waiting = [['start',0]];
  expect(run).toEqual({
    failed:{waiting,then:[]},
    late:{waiting,then:[]},
    ready:{waiting,then:[['stop',50],['start',50]]},
    // The last command for one time wins, whichever turn sent it.
    tied:[true,true,false],
  });
}, 30000);

test('capacity and groups match the table that the engine reads', async () => {
  const cases = JSON.parse(readFileSync(join(import.meta.dir,'../../engine/core-engine/tests/fixtures/sounds.json'),'utf8'));
  const page = await player(shared, true);
  await unlock(page);
  const results = await page.evaluate(cases => cases.map(({steps}) => {
    // Each case starts after every earlier voice, so its times count from there.
    sound(['stopSounds']);
    time += 1e7;
    const base = time;
    voices = [];
    drops = 0;
    const value = x => x==='NaN' ? NaN : x;
    const hit = ([src,at,...rest]) => [src, typeof at==='number' ? at+base : value(at), ...rest.map(value)];
    for (const {now,command:[name,...args],times=1,every=0} of steps) {
      time = base+now;
      for (let i=0; i<times; i++) {
        if (name==='playSound') sound([name,...hit(args)].map((x,at) => at===2 && every ? x+i*every : x));
        else if (name==='playSounds') sound([name,args[0].map(hit)]);
        else sound([name,...args.map(value)]);
      }
    }
    return {plays:voices.length, drops,
      ends:voices.filter(v => v.length===2).map(v => v.map(t => t-base)).sort((a,b) => a[0]-b[0] || a[1]-b[1])};
  }), cases);
  for (const [i,{name,plays,drops,ends=results[i].ends}] of cases.entries())
    expect({name,...results[i]}).toEqual({name,plays,drops,ends});
}, 30000);
