import {afterAll, beforeAll, expect, test} from 'bun:test';
import {cpSync, mkdirSync, mkdtempSync, readdirSync, readFileSync, rmSync, writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {basename, join} from 'node:path';
import {suiteBrowser} from '../../../../tools/browser/launch.mjs';
import {webContentType} from '../../../../web/serve/serve.mjs';
import {policyOf} from '../../../../web/tests/route-loading/publication-host.mjs';
import {webPublisher} from '../../../../web/tests/support/browser.mjs';
import {createPlaybackSession} from './playback.mjs';

const cli = webPublisher(process.env.EXACT_WEB_PUBLISHER);
const engines = ['chromium', ...(process.platform === 'darwin' ? ['webkit', 'firefox'] : [])];
const manifest = {app: {id: 'dev.exact.level', name: 'Level'}, packages: ['@exact/media']};
const microphone = {...manifest, grants: ['media.microphone']};
/** The level of each second of a test sound. */
const loudness = [0.5, 0.5, 0.1, 0.1, 0.8, 0.8];

/** A tone whose level changes by the second, as 16-bit PCM. Only the last channel has it. */
function wav(rate, levels, hertz = 440, channels = 1) {
  const samples = rate * levels.length, frame = 2 * channels, out = Buffer.alloc(44 + samples * frame);
  out.write('RIFF', 0);
  out.writeUInt32LE(36 + samples * frame, 4);
  out.write('WAVEfmt ', 8);
  [16, 1 | channels << 16, rate, rate * frame, frame | 16 << 16].forEach((word, i) => out.writeUInt32LE(word, 16 + i * 4));
  out.write('data', 36);
  out.writeUInt32LE(samples * frame, 40);
  for (let i = 0; i < samples; i++) {
    const level = levels[Math.floor(i / rate)];
    out.writeInt16LE(Math.round(32767 * level * Math.sin(2 * Math.PI * hertz * i / rate)), 42 + (i + 1) * frame);
  }
  return out;
}

const sounds = {
  'note.wav': wav(44100, loudness),
  'phone.wav': wav(8000, loudness),
  'high.wav': wav(44100, loudness, 10000),
  'slow.wav': wav(44100, loudness),
  'stalls.wav': wav(44100, Array(20).fill(0.5)),
  'next.wav': wav(44100, [0.3, 0.3, 0.3, 0.3, 0.3, 0.3], 440, 2),
  'long.wav': wav(8000, Array(601).fill(0.5)),
};

const player = names => `use playbackLevel from "@exact/media"

component App:
  resource level = playbackLevel(id="note") as shape number
  state paused = true
  state at = 0
  state volume = 1
  state muted = false
  action toggle:
    paused = !paused
  action halted:
    paused = true
  action next:
    at = at + 1
  action again:
    retry level
  action quiet:
    volume = 0.5
  action mute:
    muted = true
  view:
    column gap=12:
      audio [${names.map(name => `"${name}"`).join(', ')}].at(at) ?? "" id="note" paused=paused volume=volume muted=muted ended=halted
      button "Play" press=toggle
      button "Next" press=next
      button "Again" press=again
      button "Quiet" press=quiet
      button "Mute" press=mute
      text level.toString() testId="level"
      text (failed(level) ? "failed" : "") testId="failed"
`;

/** The level sits in a component of its own, which the page can take away. */
const meter = `use playbackLevel from "@exact/media"

component App:
  state shown = true
  state sound = "note"
  state paused = true
  action toggle:
    paused = !paused
  action hide:
    shown = !shown
  action swap:
    sound = sound == "note" ? "other" : "note"
  view:
    column gap=12:
      audio "assets/next.wav" id="other"
      audio "assets/note.wav" id="note" paused=paused loop=true
      button "Play" press=toggle
      button "Hide" press=hide
      button "Swap" press=swap
      if shown:
        Meter(sound=sound)

component Meter(sound: string):
  resource level = playbackLevel(id=sound) as shape number
  view:
    text level.toString() testId="level"
`;

const list = `use playbackLevel from "@exact/media"

type Note = { id: string, src: string }

component App:
  state notes: Note[] = [Note(id="first", src="assets/note.wav"), Note(id="second", src="assets/next.wav")]
  view:
    column gap=12:
      for note in notes key=note.id:
        Voice(note=note)

component Voice(note: Note):
  state paused = true
  resource level = playbackLevel(id=note.id) as shape number
  action toggle:
    paused = !paused
  view:
    row gap=8:
      audio note.src id=note.id paused=paused loop=true
      button \`Play \${note.id}\` press=toggle
      text level.toString() testId=note.id
`;

let work, other, servers = [], asked = [], ended = 0, held = false;
/**
 * Serves the files of `folder` and records what for the page asks for a sound. The level's read of
 * `slow.wav` never gets an answer. The player gets `stalls.wav` at four times its own speed until
 * `held`, since WebKit starts only a file that seems to arrive in time.
 */
function serve(folder) {
  servers.push(Bun.serve({
    hostname: '127.0.0.1', port: 0, idleTimeout: 0,
    async fetch(request) {
      let {pathname} = new URL(request.url);
      if (pathname.endsWith('/')) pathname += 'index.html';
      const file = Bun.file(join(folder, pathname));
      if (!await file.exists()) return new Response('', {status: 404});
      const headers = {'content-type': webContentType(pathname)};
      if (!pathname.endsWith('.wav')) {
        if (pathname.endsWith('.html')) headers['content-security-policy'] = policyOf(await file.text());
        return new Response(file, {headers});
      }
      const kind = request.headers.get('sec-fetch-dest');
      asked.push(kind);
      if (kind === 'empty' && pathname.includes('slow'))
        return new Promise(done => request.signal.addEventListener('abort', () => {
          ended++;
          done(new Response(''));
        }));
      const bytes = await file.bytes(), range = /bytes=(\d+)-(\d*)/.exec(request.headers.get('range') ?? '');
      headers['accept-ranges'] = 'bytes';
      if (!range) return new Response(bytes, {headers});
      const from = Number(range[1]), to = Math.min(bytes.length - 1, Number(range[2] || bytes.length - 1));
      headers['content-range'] = `bytes ${from}-${to}/${bytes.length}`;
      const second = 2 * 44100;
      if (kind === 'empty' || !pathname.includes('stalls') || to < second || from > bytes.length - second)
        return new Response(bytes.subarray(from, to + 1), {status: 206, headers});
      const part = new ReadableStream({async pull(body) {
        for (let at = from; at <= to; at += second / 5) {
          await Bun.sleep(50);
          while (held && !request.signal.aborted) await Bun.sleep(50);
          if (request.signal.aborted) return;
          body.enqueue(bytes.subarray(at, Math.min(at + second / 5, to + 1)));
        }
        body.close();
      }});
      return new Response(part, {status: 206, headers});
    },
  }));
  return servers.at(-1).url;
}
const reads = () => asked.filter(kind => kind === 'empty').length;

beforeAll(() => {
  work = mkdtempSync(join(tmpdir(), 'exact-level-'));
  mkdirSync(join(work, 'assets'));
  for (const [name, bytes] of Object.entries(sounds)) writeFileSync(join(work, 'assets', name), bytes);
  other = serve(join(work, 'assets'));
});
afterAll(() => {
  for (const server of servers) server.stop(true);
  rmSync(work, {recursive: true, force: true});
});

/** Publishes an app and returns what the build refused. */
function build(name, text, settings = manifest, flags = []) {
  const app = join(work, name + '-app'), out = join(work, name);
  mkdirSync(app, {recursive: true});
  cpSync(join(work, 'assets'), join(app, 'assets'), {recursive: true});
  writeFileSync(join(app, 'app.json'), JSON.stringify(settings));
  writeFileSync(join(app, 'app.contract'), text);
  const built = Bun.spawnSync([cli, '--static-web', 'build', app, '--out', out, '--json', ...flags]);
  return built.exitCode ? JSON.parse(built.stdout).findings.map(finding => finding.message).join() : '';
}

async function open(engine, name) {
  const page = await (await suiteBrowser(engine)).newPage();
  page.setDefaultTimeout(20000);
  asked = [];
  await page.addInitScript(() => {
    globalThis.contexts = globalThis.looks = 0;
    const later = setTimeout;
    globalThis.setTimeout = (work, ms, ...rest) => {
      if (ms === 60) globalThis.looks++;
      return later(work, ms, ...rest);
    };
    for (const name of ['AudioContext', 'webkitAudioContext']) if (globalThis[name])
      globalThis[name] = class extends globalThis[name] { constructor(...args) { super(...args); globalThis.contexts++; } };
  });
  // WebKit holds `load` until a sound can play.
  await page.goto(serve(join(work, name)).href, {waitUntil: 'domcontentloaded'});
  await page.locator('audio').first().waitFor({state: 'attached'});
  const press = name => page.getByRole('button', {name}).click();
  /** `[seconds, level]` pairs, read together until the player reaches `until`. */
  const follow = until => page.evaluate(async until => {
    const sound = document.querySelector('audio'), level = document.querySelector('[data-testid=level]'), out = [];
    while (sound.currentTime < until && !sound.paused) {
      out.push([sound.currentTime, Number(level.textContent)]);
      await new Promise(done => setTimeout(done, 25));
    }
    return out;
  }, until);
  const level = (value, name = 'level') => page.waitForFunction(([value, name]) => {
    const now = Number(document.querySelector(`[data-testid=${name}]`).textContent);
    return Math.abs(now - value) < 0.02;
  }, [value, name]);
  /** How often the stream looks at the player in a third of a second. */
  const looks = () => page.evaluate(async () => {
    const before = globalThis.looks;
    await new Promise(done => setTimeout(done, 333));
    return globalThis.looks - before;
  });
  return {page, press, follow, level, looks};
}

/** Each reading of the inner part of a second is the level of that second in the file. */
function matches(read, levels = loudness) {
  const inner = read.filter(([at]) => at > 0.6 && at % 1 > 0.3 && at % 1 < 0.95);
  expect(inner.length).toBeGreaterThan(10);
  for (const [at, level] of inner) expect(Math.abs(level - levels[Math.floor(at)]), `${level} at ${at}`).toBeLessThan(0.02);
}

/**
 * The stream over players that the test moves. `answer` ends the read of a file with its samples,
 * or fails it. `look` counts how often the stream asks for the players.
 */
async function reader(run) {
  const {fetch, OfflineAudioContext} = globalThis, listeners = new Set(), waiting = new Map(), stop = new AbortController();
  const page = {
    looks: 0,
    sounds: [],
    querySelectorAll() {
      this.looks++;
      for (const sound of this.sounds) if (!sound.paused) sound.currentTime += 1e-6;
      return this.sounds;
    },
    addEventListener(type, call) { listeners.add([type, call]); },
    removeEventListener(type, call) {
      for (const entry of listeners) if (entry[0] === type && entry[1] === call) listeners.delete(entry);
    },
    fire(type, target) { for (const [name, call] of [...listeners]) if (name === type) call({type, target}); },
    listeners,
    sound: (id, currentSrc) => ({id, currentSrc, paused: false, readyState: 4, duration: 4, currentTime: 0,
      playbackRate: 1, volume: 1, muted: false}),
    async answer(source, samples) {
      while (!waiting.has(source)) await Bun.sleep(1);
      const {done, fail} = waiting.get(source);
      waiting.delete(source);
      if (samples) done({ok: true, arrayBuffer: async () => samples});
      else fail(Error('404'));
      await Bun.sleep(5);
    },
  };
  // This one ignores the end of its read, as a late error does.
  globalThis.fetch = source => new Promise((done, fail) => waiting.set(source, {done, fail}));
  globalThis.OfflineAudioContext = class {
    async decodeAudioData(samples) {
      return {duration: samples.length / 44100, length: samples.length, numberOfChannels: 1, getChannelData: () => samples};
    }
  };
  const levels = createPlaybackSession({root: page}).playbackLevel({signal: stop.signal, options: {id: 'note'}});
  try {
    await run(page, async () => (await levels.next()).value);
  } finally {
    stop.abort();
    await levels.return();
    Object.assign(globalThis, {fetch, OfflineAudioContext});
  }
  expect(listeners.size).toBe(0);
}
/** Samples whose level changes by the second. */
const samples = levels => Float32Array.from({length: 44100 * levels.length}, (_, i) => levels[Math.floor(i / 44100)]);

test('the first level after a jump leaves out what lies before it', () => reader(async (page, next) => {
  const sound = page.sound('note', 'a.wav');
  page.sounds = [page.sound('other', 'b.wav'), sound];
  expect(await next()).toBe(0);
  await page.answer('a.wav', samples([0.25, 1, 0, 1, 0]));
  sound.currentTime = 0.5;
  expect(await next()).toBe(0.25);
  // Each jump ends just behind a loud second.
  for (const [to, level] of [[2.02, 0], [0.5, 0.25], [4.02, 0], [1.02, 1]]) {
    sound.currentTime = to;
    page.fire('seeking', sound);
    expect(await next(), `to ${to}`).toBe(level);
  }
  // Another file starts at its beginning, without a jump.
  sound.currentTime = 4;
  page.fire('seeking', sound);
  expect(await next()).toBe(0);
  page.fire('emptied', sound);
  sound.currentTime = 1.5;
  expect(await next()).toBe(1);
}));

test('each look asks for the players once', () => reader(async (page, next) => {
  const sound = page.sound('note', 'a.wav');
  page.sounds = [page.sound('other', 'b.wav'), sound];
  await next();
  await page.answer('a.wav', samples([0.25, 0.5, 0.75, 1]));
  expect(await next()).toBe(0.25);
  for (const second of [1, 2, 3]) {
    const before = page.looks;
    sound.currentTime = second + 0.5;
    expect(await next()).toBe((second + 1) / 4);
    expect(page.looks - before).toBe(1);
  }
}));

test('a start is not missed while the page takes a level', () => reader(async (page, next) => {
  const sound = page.sound('note', 'a.wav');
  sound.paused = true;
  page.sounds = [sound];
  expect(await next()).toBe(0);
  sound.paused = false;
  page.fire('play', sound);
  const level = next();
  await page.answer('a.wav', samples([0.5]));
  expect(await level).toBe(0.5);
}));

test('another file clears a failure, and the same one keeps it', () => reader(async (page, next) => {
  const sound = page.sound('note', 'bad.wav');
  page.sounds = [sound];
  expect(await next()).toBe(0);
  await page.answer('bad.wav');
  expect(await next()).toMatchObject({code: 'Unavailable', message: expect.stringContaining('bad.wav')});

  // A pause and a new start of the same file change nothing.
  const cleared = next();
  sound.paused = true;
  await Bun.sleep(80);
  sound.paused = false;
  page.fire('play', sound);
  await Bun.sleep(80);
  expect(await Promise.race([cleared, 'waits'])).toBe('waits');

  Object.assign(sound, {currentSrc: '', readyState: 0, paused: true});
  page.fire('emptied', sound);
  expect(await cleared).toBe(0);
  Object.assign(sound, {currentSrc: 'good.wav', readyState: 4, paused: false});
  page.fire('play', sound);
  const level = next();
  await page.answer('good.wav', samples([0.5]));
  expect(await level).toBe(0.5);
}));

test('a late error of the file before does not fail the next one', () => reader(async (page, next) => {
  const sound = page.sound('note', 'bad.wav');
  page.sounds = [sound];
  expect(await next()).toBe(0);
  const level = next();
  await Bun.sleep(80);
  Object.assign(sound, {currentSrc: '', readyState: 0});
  page.fire('emptied', sound);
  await page.answer('bad.wav');
  await Bun.sleep(80);
  Object.assign(sound, {currentSrc: 'good.wav', readyState: 4});
  await page.answer('good.wav', samples([0.5]));
  expect(await level).toBe(0.5);
}));

for (const engine of engines) {
  test(`${engine}: the level is that of the file at the player's time`, async () => {
    expect(build('note', player(['assets/note.wav', 'assets/next.wav', 'assets/phone.wav']))).toBe('');
    const app = await open(engine, 'note');
    await app.page.waitForFunction(() => document.querySelector('audio').readyState > 0);
    await app.level(0);
    expect(reads()).toBe(0);
    await app.press('Play');
    matches(await app.follow(5));
    expect(reads()).toBe(1);
    await app.press('Quiet');
    await app.level(0.4);
    await app.level(0);
    expect(await app.page.evaluate(() => document.querySelector('audio').ended)).toBe(true);
    // The next file, and its level at once after a start.
    await app.press('Next');
    await app.press('Play');
    await app.level(0.15);
    await app.press('Mute');
    await app.level(0);
    await app.press('Play');
    expect(await app.page.evaluate(() => document.querySelector('audio').paused)).toBe(true);
    // The player's own output never passes through Web Audio.
    expect(await app.page.evaluate(() => contexts)).toBe(0);
    await app.page.close();
  }, 60000);

  test(`${engine}: a file of 8 kHz and a tone of 10 kHz have a level, and a pause has none`, async () => {
    expect(build('phone', player(['assets/phone.wav', 'assets/high.wav']))).toBe('');
    const app = await open(engine, 'phone');
    await app.press('Play');
    matches(await app.follow(2));
    await app.press('Play');
    await app.level(0);
    await app.press('Play');
    await app.level(0.1);
    expect(reads()).toBe(1);
    await app.press('Next');
    await app.level(0.5);
    matches(await app.follow(3));
    await app.page.close();
  }, 60000);

  test(`${engine}: a view that goes, a pause and another file end an unfinished read`, async () => {
    const until = async (asks, ends) => {
      while (reads() < asks || ended < ends) await Bun.sleep(20);
      expect([reads(), ended]).toEqual([asks, ends]);
    };
    expect(build('slow', meter.replace('assets/note.wav', 'assets/slow.wav'))).toBe('');
    let app = await open(engine, 'slow');
    ended = 0;
    await app.press('Play');
    await until(1, 0);
    await app.press('Hide');
    await until(1, 1);
    await app.press('Hide');
    await until(2, 1);
    await app.press('Play');
    await until(2, 2);
    await app.page.close();
    expect(build('switch', player(['assets/slow.wav', 'assets/note.wav']))).toBe('');
    app = await open(engine, 'switch');
    ended = 0;
    await app.press('Play');
    await until(1, 0);
    await app.press('Next');
    await app.level(0.5);
    await until(2, 1);
    await app.page.close();
  }, 60000);

  test(`${engine}: the stream looks only at a playing sound that a view reads`, async () => {
    expect(build('meter', meter)).toBe('');
    const app = await open(engine, 'meter');
    await app.level(0);
    expect(await app.looks()).toBe(0);
    await app.press('Play');
    await app.level(0.5);
    expect(await app.looks()).toBeGreaterThan(1);
    await app.press('Hide');
    await app.page.waitForFunction(() => !document.querySelector('[data-testid=level]'));
    await app.looks();
    expect(await app.looks()).toBe(0);
    await app.press('Hide');
    await app.level(0.1);
    await app.press('Swap');
    await app.level(0);
    await app.press('Swap');
    await app.level(0.5);
    await app.press('Play');
    await app.level(0);
    await app.looks();
    expect(await app.looks()).toBe(0);
    await app.page.close();
  }, 60000);

  test(`${engine}: a sound that cannot be read plays on`, async () => {
    const far = new URL('note.wav', other).href;
    for (const [name, file] of [['far', far], ['long', 'assets/long.wav']]) {
      expect(build(name, player([file, 'assets/note.wav']))).toBe('');
      const app = await open(engine, name);
      await app.press('Play');
      await app.page.waitForFunction(() => document.querySelector('[data-testid=failed]').textContent === 'failed');
      const before = await app.page.evaluate(() => document.querySelector('audio').currentTime);
      await app.page.waitForFunction(before => document.querySelector('audio').currentTime > before + 0.5, before);
      if (name === 'long') expect(reads()).toBe(0);
      const failed = () => app.page.getByTestId('failed').textContent();
      // A retry reads the same file again.
      const read = reads();
      await app.press('Again');
      if (name === 'far') while (reads() === read) await Bun.sleep(20);
      await app.page.waitForFunction(() => document.querySelector('[data-testid=failed]').textContent === 'failed');
      // The next file needs none.
      await app.press('Next');
      await app.level(0.5);
      expect(await failed()).toBe('');
      await app.page.close();
    }
  }, 60000);
}

// Firefox does not start a file that stops arriving.
for (const engine of engines.filter(name => name !== 'firefox')) {
  test(`${engine}: a sound that waits for its file is silent`, async () => {
    expect(build('stalls', player(['assets/stalls.wav']))).toBe('');
    held = false;
    const app = await open(engine, 'stalls');
    await app.press('Play');
    await app.level(0.5);
    held = true;
    await app.level(0);
    expect(await app.page.evaluate(() => {
      const {paused, ended} = document.querySelector('audio');
      return [paused, ended];
    })).toEqual([false, false]);
    await app.page.close();
  }, 60000);
}

test('no reading after a seek is of the loud second before it', async () => {
  expect(build('seek', player(['assets/note.wav']))).toBe('');
  const app = await open('chromium', 'seek');
  await app.press('Play');
  await app.level(0.5);
  const highest = await app.page.evaluate(async () => {
    const sound = document.querySelector('audio'), level = document.querySelector('[data-testid=level]'), out = [];
    const wait = ms => new Promise(done => setTimeout(done, ms));
    for (let i = 0; i < 10; i++) {
      sound.currentTime = 4.2;
      for (const end = performance.now() + 5000; Number(level.textContent) < 0.75 && performance.now() < end;) await wait(5);
      // The seeks fall at different moments between two looks.
      await wait(i * 6);
      const read = [];
      const seen = new MutationObserver(() => read.push(Number(level.textContent)));
      seen.observe(level, {characterData: true, childList: true, subtree: true});
      sound.currentTime = 2.02;
      for (const end = performance.now() + 5000; !read.length && performance.now() < end;) await wait(5);
      await wait(150);
      seen.disconnect();
      out.push(Math.max(...read));
    }
    return out;
  });
  for (const level of highest) expect(level, highest.join()).toBeWithin(0, 0.12);
  await app.page.close();
}, 60000);

test('a development build reports a file that cannot be read, unless a view reads the failure', async () => {
  const silent = meter.replace('assets/note.wav', 'assets/long.wav');
  const watched = silent + '    text (failed(level) ? "failed" : "") testId="failed"\n';
  for (const [name, text, said] of [['silent', silent, 1], ['watched', watched, 0]]) {
    expect(build(name, text, manifest, ['--dev'])).toBe('');
    const app = await open('chromium', name), errors = [];
    app.page.on('console', message => message.type() === 'error' && errors.push(message.text()));
    await app.press('Play');
    if (said) for (const end = Date.now() + 5000; !errors.length && Date.now() < end;) await Bun.sleep(20);
    else await app.page.waitForFunction(() => document.querySelector('[data-testid=failed]').textContent === 'failed');
    await Bun.sleep(200);
    expect(errors).toEqual(Array(said).fill(expect.stringMatching(/^exact: unhandled resource failure \[Unavailable\] .*at most 10 minutes/)));
    await app.page.close();
  }
}, 60000);

test('one page reads the level of a recording and of a sound', async () => {
  const both = player(['assets/note.wav']).replace('use playbackLevel', 'use audioLevel, playbackLevel')
    .replace('  state paused', '  resource input = audioLevel() as shape number\n  state paused')
    .replace('      text level', '      text input.toString() testId="input"\n      text level');
  expect(build('both', both, microphone)).toBe('');
  const app = await open('chromium', 'both');
  await app.press('Play');
  await app.level(0.5);
  expect(await app.page.getByTestId('input').textContent()).toBe('0');
  await app.page.close();
}, 60000);

test('a playing sound that gets the id later has its level', async () => {
  expect(build('late', `use playbackLevel from "@exact/media"

component App:
  resource level = playbackLevel(id="note") as shape number
  state name = "other"
  state paused = true
  action toggle:
    paused = !paused
  action rename:
    name = "note"
  view:
    column gap=12:
      audio "assets/next.wav" id=name paused=paused loop=true
      button "Play" press=toggle
      button "Rename" press=rename
      text level.toString() testId="level"
`)).toBe('');
  const app = await open('chromium', 'late');
  await app.press('Play');
  await app.page.waitForFunction(() => document.querySelector('audio').currentTime > 0.2);
  await app.level(0);
  await app.press('Rename');
  await app.level(0.3);
  await app.page.close();
}, 60000);

test('each row of a list reads its own sound', async () => {
  expect(build('list', list)).toBe('');
  const app = await open('chromium', 'list');
  await app.press('Play second');
  await app.level(0.3, 'second');
  await app.level(0, 'first');
  await app.press('Play first');
  await app.level(0.5, 'first');
  await app.level(0.3, 'second');
  await app.press('Play second');
  await app.level(0, 'second');
  await app.level(0.1, 'first');
  await app.page.close();
}, 60000);

test('a page of routes reads its own sound', async () => {
  const text = player(['assets/note.wav']).replace('component App:', `routes nav:
  home "/" Player
  notfound Missing

component App:
  view:
    main:
      outlet

component Missing:
  view:
    text "Missing"

component Player:`);
  expect(build('routed', text)).toBe('');
  const app = await open('chromium', 'routed');
  expect(await app.page.locator('audio').getAttribute('id')).toMatch(/^note@/);
  await app.press('Play');
  await app.level(0.5);
  await app.press('Play');
  await app.level(0);
  await app.page.close();
}, 60000);

test('a recording has a level, also while Chromium does not know its length', async () => {
  const text = player(['assets/note.wav']).replace('  state paused', '  state address = "assets/note.wav"\n  state paused')
    .replace('  action toggle', '  action take(next: string):\n    address = next\n  action toggle')
    .replace('["assets/note.wav"].at(at) ?? ""', 'address loop=true')
    .replace('      button "Play"', '      input aria-label="Address" value=address input=take\n      button "Play"');
  expect(build('recorded', text)).toBe('');
  const app = await open('chromium', 'recorded');
  const address = await app.page.evaluate(async () => {
    const context = new AudioContext(), tone = new OscillatorNode(context), out = context.createMediaStreamDestination();
    tone.connect(new GainNode(context, {gain: 0.25})).connect(out);
    tone.start();
    const recorder = new MediaRecorder(out.stream), parts = [];
    recorder.ondataavailable = event => parts.push(event.data);
    recorder.start(200);
    await new Promise(done => setTimeout(done, 1500));
    await new Promise(done => {
      recorder.onstop = done;
      recorder.stop();
    });
    return URL.createObjectURL(new Blob(parts));
  });
  await app.page.locator('input').fill(address);
  await app.page.waitForFunction(() => document.querySelector('audio').duration === Infinity);
  await app.press('Play');
  await app.level(0.25);
  const failed = text => app.page.waitForFunction(text =>
    document.querySelector('[data-testid=failed]').textContent === text, text);
  // Ten minutes and a second of silence, with the length that Chromium gives a recording.
  const long = await app.page.evaluate(header => {
    Object.defineProperty(HTMLMediaElement.prototype, 'duration', {get: () => Infinity});
    return URL.createObjectURL(new Blob([new Uint8Array(header), new Uint8Array(601 * 16000)]));
  }, [...sounds['long.wav'].subarray(0, 44)]);
  await app.page.locator('input').fill(long);
  await failed('failed');
  // A file of the network without a length is a live stream.
  await app.page.locator('input').fill(address);
  await app.press('Again');
  await failed('');
  await app.page.locator('input').fill(new URL('slow.wav', other).href);
  await failed('failed');
  expect(reads()).toBe(0);
  await app.page.close();
}, 60000);

for (const dev of [false, true]) test('a recording start reports microphone refusal and clears it on retry, dev=' + dev, async () => {
  const source = `use startAudioRecording from "@exact/media"
component App:
  state recording = false
  mutation started as shape unit then accepted
  action accepted:
    recording = true
  action record:
    send started = startAudioRecording()
  view:
    column:
      button "Record" press=record
      text (failure(started)?.code ?? (recording ? "Recording" : "Idle"))
      match started:
        case Failed(e):
          text \`Refused \${e.code}\`
        case Pending:
          text "Asking"
        case Ok(_):
          text "Started"
        case Idle:
          text "Not started"
      text (started == none ? "No answer" : "Answered")
`;
  const name = dev ? 'permission-dev' : 'permission';
  expect(build(name, source, microphone, dev ? ['--dev'] : [])).toBe('');
  const page = await (await suiteBrowser('chromium')).newPage();
  try {
    await page.addInitScript(() => {
      let refused = false;
      navigator.mediaDevices.getUserMedia = async () => {
        if (refused) return new AudioContext().createMediaStreamDestination().stream;
        refused = true;
        throw new DOMException('Microphone refused', 'NotAllowedError');
      };
    });
    await page.goto(serve(join(work, name)).href);
    const shows = async messages => {
      for (const message of messages) await page.getByText(message, {exact: true}).waitFor({timeout: 5000});
    };
    await shows(['Idle', 'Not started', 'No answer']);
    for (const messages of [['PermissionDenied', 'Refused PermissionDenied', 'No answer'], ['Recording', 'Started', 'Answered']]) {
      await page.getByRole('button', {name: 'Record'}).click();
      await shows(messages);
    }
  } finally {
    await page.close();
  }
}, 30000);

test('a page carries only the half of the package that it reads', () => {
  const files = name => readdirSync(join(work, name, 'exact-pkg/media'), {recursive: true})
    .filter(file => file.endsWith('.mjs')).map(file => basename(file));
  expect(build('only', player(['assets/note.wav']))).toBe('');
  expect(files('only')).toEqual(['playback.mjs']);
  const recorder = `use audioLevel, startAudioRecording from "@exact/media"
component App:
  resource level = audioLevel() as shape number
  action record:
    startAudioRecording()
  view:
    column:
      button "Record" press=record
      text level.toString()
`;
  expect(build('recorder', recorder, microphone)).toBe('');
  expect(files('recorder')).toEqual(['audio.mjs']);
  const runtime = name => readdirSync(join(work, name)).filter(file => file.startsWith('exact-modules.'))
    .map(file => readFileSync(join(work, name, file), 'utf8')).join('');
  const options = /signal, [^;]*options/;
  expect(runtime('only')).toMatch(options);
  expect(runtime('recorder')).not.toMatch(options);
  // A page that takes photos and records gets the combined file without this half.
  const booth = recorder.replace('startAudioRecording from', 'startAudioRecording, takePhoto from')
    .replace('  action', '  mutation still as shape string\n  action')
    .replace('  view:', '  action photo:\n    send still = takePhoto()\n  view:')
    .replace('      text', '      button "Photo" press=photo\n      text');
  expect(build('booth', booth, {...manifest, grants: ['media.microphone', 'media.camera']})).toBe('');
  expect(files('booth').sort()).toEqual(['audio.mjs', 'camera.mjs', 'media.mjs']);
  const entry = readdirSync(join(work, 'booth/exact-pkg/media'), {recursive: true}).find(file => basename(file) === 'media.mjs');
  expect(readFileSync(join(work, 'booth/exact-pkg/media', entry), 'utf8')).not.toMatch(/playback/i);
});

test('the build names an id that no audio has', () => {
  const source = player(['assets/note.wav']);
  for (const [text, reason] of [
    [source.replace('id="note" paused', 'id="other" paused'), 'playbackLevel needs a sound. Pass the id of an audio.'],
    [source.replace('testId="level"', 'id="title"').replace('id="note")', 'id="title")'), 'The id `title` belongs to'],
  ]) {
    expect(build('wrong', text)).toContain(reason);
  }
});
