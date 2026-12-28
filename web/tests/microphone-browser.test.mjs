import {afterAll, beforeAll, expect, test} from 'bun:test';
import {cpSync, mkdirSync, mkdtempSync, rmSync, writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join, resolve} from 'node:path';
import {suiteBrowser} from '../../tools/browser/launch.mjs';
import {staticPublication} from '../serve/static-publication.mjs';
import {webPublisher} from './support/browser.mjs';

const installed = resolve(import.meta.dir, '../../modules/schema/src/local/install');
const root = mkdtempSync(join(tmpdir(), 'exact-microphone-'));
const servers = [];

/** A release and a development build. */
beforeAll(async () => {
  const app = join(root, 'app');
  for (const name of ['audio', 'microphone']) {
    mkdirSync(join(app, 'modules', name, 'web'), {recursive: true});
    cpSync(join(installed, name, 'module.contract'), join(app, 'modules', name, 'module.contract'));
    cpSync(join(installed, name, 'index.mjs'), join(app, 'modules', name, 'web/index.mjs'));
  }
  cpSync(join(installed, 'microphone/clap-along.contract'), join(app, 'app.contract'));
  cpSync(join(installed, 'microphone/clap-along.ts'), join(app, 'app.ts'));
  // One loud frame, then 1 ms of silence.
  const click = Buffer.alloc(96);
  click.writeInt16LE(32767, 0);
  writeFileSync(join(app, 'samples.json'), JSON.stringify([click.toString('base64')]));
  writeFileSync(join(app, 'app.json'), JSON.stringify({app: {id: 'test.clap', name: 'Clap'},
    packages: ['local/audio', 'local/microphone'], grants: ['media.microphone'],
    // The strictest policy that Exact writes. It is recorded once the app names an origin.
    host: {web: {csp: {'script-src': ['https://scripts.test']}}}}));
  const publisher = webPublisher(process.env.EXACT_WEB_PUBLISHER);
  await Promise.all([[], ['--dev']].map(async (flags, index) => {
    const out = join(root, 'site' + index);
    const built = Bun.spawn([publisher, '--static-web', 'build', app, ...flags, '--out', out, '--json']);
    const said = await new Response(built.stdout).text();
    if (await built.exited) throw Error(said);
    writeFileSync(out + '.json', said);
    const serve = staticPublication(out);
    servers[index] = Bun.serve({hostname: '127.0.0.1', port: 0, fetch: async request => {
      const {pathname} = new URL(request.url);
      const {found} = await serve(pathname);
      const script = /\.m?js$/.test(pathname);
      return new Response(found.body, {headers: {'Content-Type': script ? 'text/javascript' : 'text/html; charset=utf-8',
        ...found.policy && {'Content-Security-Policy': found.policy}}});
    }});
  }));
}, 60000);
afterAll(() => {
  for (const server of servers) server?.stop(true);
  rmSync(root, {recursive: true, force: true});
});

/** Chromium's stand-in for a microphone, and for the person who answers its question. */
const device = '--use-fake-device-for-media-stream', dialog = '--use-fake-ui-for-media-stream';

async function open(index, {engine = 'chromium', launch = {args: [device, dialog]}, init} = {}) {
  const browser = await suiteBrowser(engine, launch);
  const page = await browser.newPage(), errors = [];
  page.setDefaultTimeout(15000);
  page.on('pageerror', error => errors.push(error.message));
  page.on('console', message => { if (message.type() === 'error') errors.push(message.text()); });
  if (init) await page.addInitScript(init);
  const reply = await page.goto(servers[index].url.href);
  expect(reply.headers()['content-security-policy']).toContain("script-src 'self'");
  const status = text => page.getByTestId('status').and(page.getByText(text, {exact: true})).waitFor();
  return {browser, page, errors, status, press: name => page.getByRole('button', {name, exact: true}).click()};
}

/** The microphone hears what the page plays, at the moment that the page renders it. */
function loop() {
  const Context = AudioContext, connect = AudioNode.prototype.connect;
  let room, made = 0;
  const shared = () => room ??= Object.assign(new Context(), {close: async () => {}});
  // The app opens its microphone first.
  window.AudioContext = function () { return made++ ? shared() : new Context(); };
  navigator.mediaDevices.getUserMedia = async asked => {
    window.asked = asked;
    window.heard = shared().createMediaStreamDestination();
    return window.heard.stream;
  };
  AudioNode.prototype.connect = function (to, ...rest) {
    if (window.heard && to === room.destination) connect.call(this, window.heard);
    return connect.call(this, to, ...rest);
  };
}

const firefox = {engine: 'firefox', launch: {firefoxUserPrefs: {
  'media.navigator.streams.fake': true, 'media.navigator.permission.disabled': true}}};

for (const [index, build] of [[0, 'release'], [1, 'development']])
test(`scheduled sounds come back at their times, ${build}`, async () => {
  const {browser, page, errors, status, press} = await open(index, {init: loop});
  try {
    await press('Listen');
    await status('listening');
    expect(await page.evaluate(() => window.asked)).toEqual({audio:
      {echoCancellation: false, noiseSuppression: false, autoGainControl: false, channelCount: 1}});
    await press('Play');
    await page.getByTestId('clap-2').waitFor();
    const claps = await Promise.all([0, 1, 2].map(async i =>
      Number(/-?\d+/.exec(await page.getByTestId('clap-' + i).textContent())[0])));
    // The loop skips the speaker, whose delay the start of the take includes.
    for (const [i, at] of claps.entries()) expect(Math.abs(at - 500 * (i + 1)), String(claps)).toBeLessThan(100);
    expect(Math.abs(claps[2] - claps[0] - 1000), String(claps)).toBeLessThan(25);

    await press('Stop listening');
    await status('Closed');
    expect(await page.evaluate(() => window.heard.stream.getAudioTracks()[0].readyState)).toBe('ended');
    expect(errors).toEqual([]);
  } finally {
    await browser.close();
  }
}, 40000);

test('a sound during a mute is not heard', async () => {
  const {browser, page, errors, status, press} = await open(0, {init: loop});
  const mute = muted => page.evaluate(muted => {
    const [track] = window.heard.stream.getAudioTracks();
    Object.defineProperty(track, 'muted', {configurable: true, value: muted});
    track.dispatchEvent(new Event(muted ? 'mute' : 'unmute'));
  }, muted);
  try {
    await press('Listen');
    await status('listening');
    await mute(true);
    await status('paused');
    await press('Play');
    // The take has begun, and the sound at 500 ms goes by.
    await page.getByText('Press Play', {exact: true}).waitFor({state: 'detached'});
    await Bun.sleep(750);
    await mute(false);
    const first = await page.getByTestId('clap-0').textContent();
    expect(Number(/-?\d+/.exec(first)[0]), first).toBeGreaterThan(750);
    expect(errors).toEqual([]);
  } finally {
    await browser.close();
  }
}, 40000);

/** Counts the blocks with sound that the audio thread sends to the page. */
function count() {
  const Node = AudioWorkletNode;
  window.blocks = 0;
  window.AudioWorkletNode = function (...args) {
    const node = new Node(...args);
    node.port.addEventListener('message', ({data}) => { if (data.some(level => level)) window.blocks++; });
    return node;
  };
}

// Firefox's made-up microphone hums. The loop above stays silent there.
test('Firefox hears its own microphone', async () => {
  const {browser, page, errors, status, press} = await open(0, {...firefox, init: count});
  try {
    await press('Listen');
    await status('listening');
    await page.waitForFunction(() => window.blocks > 10);
    await press('Stop listening');
    await status('Closed');
    expect(errors).toEqual([]);
  } finally {
    await browser.close();
  }
}, 40000);

test('a missing and a refused microphone are answers, and Chromium\'s own is heard', async () => {
  await Promise.all([[[], 'unavailable'], [[device, dialog + '=deny'], 'denied']].map(
    async ([args, answer]) => {
      const {browser, errors, status, press} = await open(0, {launch: {args}});
      try {
        await press('Listen');
        await status(answer);
        expect(errors).toEqual([]);
      } finally {
        await browser.close();
      }
    }));
  // It beeps once a second.
  const {browser, page, errors, status, press} = await open(0);
  try {
    await press('Listen without echo');
    await status('listening');
    await press('Play');
    await page.getByTestId('clap-0').waitFor();
    expect(errors).toEqual([]);
  } finally {
    await browser.close();
  }
}, 40000);
