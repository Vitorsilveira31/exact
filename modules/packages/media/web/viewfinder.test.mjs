import {afterAll, beforeAll, expect, test} from 'bun:test';
import {mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {extname, join} from 'node:path';
import {suiteBrowser} from '../../../../tools/browser/launch.mjs';
import {webContentType} from '../../../../web/serve/serve.mjs';
import {policyOf} from '../../../../web/tests/route-loading/publication-host.mjs';
import {webPublisher} from '../../../../web/tests/support/browser.mjs';

const cli = webPublisher(process.env.EXACT_WEB_PUBLISHER);
const engines = ['chromium', 'firefox', ...(process.platform === 'darwin' ? ['webkit'] : [])];
const manifest = {
  app: {id: 'dev.exact.finder', name: 'Finder'}, packages: ['@exact/media'], grants: ['media.camera'],
};
const source = `use Viewfinder as camera-view, takePhoto from "@exact/media"

component App:
  state open = false
  state front = false
  state whole = false
  state near = 1
  state why = ""
  state hits = 0
  state flat = false
  state running = true
  state src = ""
  state second = false
  mutation shot as shape string
  action show:
    open = !open
  action turn:
    front = !front
  action fit:
    whole = !whole
  action review:
    running = false
    src = shot ?? ""
  action retake:
    src = ""
    running = true
  action reuse:
    src = shot ?? ""
  action toggle:
    running = !running
  action another:
    second = true
  action flatten:
    flat = !flat
  action closer:
    near = near + 1
  action failed(reason: string):
    why = reason
  action hit:
    hits = hits + 1
  action snap:
    send shot = takePhoto()
  view:
    column:
      if open:
        box position="relative" width=320 height=(flat ? 0 : 320):
          camera-view active=running src=src facingMode=(front ? "user" : "environment") object-fit=(whole ? "contain" : "cover") zoom=near unavailable=failed width="100%" height="100%" aria-label="Camera" testId="finder"
          button \`Over \${hits}\` press=hit position="absolute" top=100 left=100 width=100 height=100
      button "Show" press=show
      button "Turn" press=turn
      button "Fit" press=fit
      button "Closer" press=closer
      button "Flatten" press=flatten
      button "Review" press=review
      button "Retake" press=retake
      button "Reuse" press=reuse
      button "Toggle" press=toggle
      button "Another" press=another
      if second:
        camera-view facingMode="user" unavailable=failed width=80 height=80
      button "Take photo" press=snap
      text why testId="why"
      text (shot ?? "") testId="shot"
      text (failure(shot)?.code ?? "") testId="code"
      text (failure(shot)?.message ?? "") testId="message"
      box height=2000
`;
const opening = `use Viewfinder as camera-view, takePhoto from "@exact/media"

routes nav:
  scan "/" Scan
  help "/help" Help
  notfound Missing
component App:
  action explain:
    nav = push(nav, "/help")
  provide:
    explain = explain
  view:
    main position="relative" height=600:
      outlet
component Scan:
  inject:
    explain: action
  mutation shot as shape string
  action snap:
    send shot = takePhoto()
  view:
    column:
      camera-view width=320 height=320
      button "Take photo" press=snap
      button "Help" press=explain
      text (shot ?? "") testId="shot"
component Help:
  view:
    text "Hold the card still"
component Missing:
  props:
    url: string
  view:
    text url
`;
const still = `use takePhoto from "@exact/media"

component App:
  mutation shot as shape string
  action snap:
    send shot = takePhoto()
  view:
    column:
      button "Take photo" press=snap
      text (shot ?? "") testId="shot"
`;
const timed = `use Viewfinder as camera-view, takePhoto from "@exact/media"

component App:
  mutation shot as shape string
  action snap:
    send shot = takePhoto()
  task countdown mount:
    after(300ms, snap)
  view:
    column:
      camera-view width=320 height=320
      text (shot ?? "") testId="shot"
`;

let work, site, server;
beforeAll(() => {
  work = mkdtempSync(join(tmpdir(), 'exact-finder-'));
  for (const [name, text] of Object.entries({app: source, opening, timed, still})) publish(name, text);
  server = Bun.serve({
    hostname: '127.0.0.1', port: 0,
    async fetch(request) {
      const path = new URL(request.url).pathname, name = extname(path) ? path : '/index.html';
      const file = Bun.file(join(site, name));
      if (!await file.exists()) return new Response('', {status: 404});
      const headers = {'content-type': webContentType(name)};
      if (extname(name) === '.html') headers['content-security-policy'] = policyOf(await file.text());
      return new Response(file, {headers});
    },
  });
}, 120000);
afterAll(() => {
  server?.stop(true);
  rmSync(work, {recursive: true, force: true});
});

function publish(name, text) {
  const app = join(work, name);
  mkdirSync(app, {recursive: true});
  writeFileSync(join(app, 'app.json'), JSON.stringify(manifest));
  writeFileSync(join(app, 'app.contract'), text);
  const built = Bun.spawnSync([cli, '--static-web', 'build', app, '--out', app + '-site', '--json']);
  expect(built.exitCode, built.stdout.toString().slice(0, 1200)).toBe(0);
}

const scripts = name => [...new Bun.Glob('exact-pkg/media/*/*.mjs').scanSync(join(work, name + '-site'))].sort();

/**
 * The camera is a picture of 1280 by 720 pixels in four columns: red, green, blue and white.
 * `answer` holds each question open. `state` is what the browser says about the permission, and
 * `unknown` is a browser that cannot say. `late` is a browser that plays a video before it knows its size.
 */
function camera(settings) {
  const camera = globalThis.camera = {asks: [], tracks: [], faces: ['environment', 'user'], ...settings};
  const canvas = document.createElement('canvas');
  canvas.width = 1280;
  canvas.height = 720;
  const context = canvas.getContext('2d');
  const draw = () => ['#f00', '#0f0', '#00f', '#fff'].forEach((color, i) => {
    context.fillStyle = color;
    context.fillRect(i * 320, 0, 320, 720);
  });
  draw();
  setInterval(draw, 40);
  if (camera.state) {
    navigator.permissions.query = async () => {
      camera.queried = true;
      if (camera.state === 'unknown') throw new TypeError('camera');
      return {state: camera.state};
    };
    // A script of the test counts as a press in the browser's own record.
    const activation = {hasBeenActive: false};
    Object.defineProperty(navigator, 'userActivation', {value: activation});
    addEventListener('pointerup', () => { activation.hasBeenActive = true; });
  }
  if (camera.late) {
    const {play} = HTMLMediaElement.prototype, known = new WeakSet();
    for (const side of ['videoWidth', 'videoHeight']) {
      const {get} = Object.getOwnPropertyDescriptor(HTMLVideoElement.prototype, side);
      Object.defineProperty(HTMLVideoElement.prototype, side, {get() { return known.has(this) ? get.call(this) : 0; }});
    }
    addEventListener('resize', event => {
      if (event.isTrusted && event.target !== window) event.stopImmediatePropagation();
    }, true);
    HTMLMediaElement.prototype.play = async function () {
      known.delete(this);
      await play.call(this);
      setTimeout(() => {
        known.add(this);
        this.dispatchEvent(new Event('resize'));
      }, 300);
    };
  }
  delete globalThis.ImageCapture;
  // WebKit can drop a property of `navigator.mediaDevices` itself.
  MediaDevices.prototype.getUserMedia = async options => {
    const facingMode = options.video.facingMode;
    camera.asks.push(facingMode ?? 'any');
    if (camera.hold) await new Promise(done => { camera.answer = done; });
    if (camera.refuse) throw new DOMException('A name inside the browser', camera.refuse);
    const stream = canvas.captureStream(25), [track] = stream.getVideoTracks();
    track.getSettings = () => ({facingMode: camera.faces.includes(facingMode) ? facingMode : camera.faces[0]});
    camera.tracks.push(track);
    return stream;
  };
}

async function open(engine, name = 'app', settings = {}, origin) {
  site = join(work, name + '-site');
  const browser = await suiteBrowser(engine);
  const page = await browser.newPage({viewport: {width: 700, height: 800}});
  page.setDefaultTimeout(15000);
  const errors = [];
  page.on('pageerror', error => errors.push(error.message));
  if (origin) {
    await page.route(origin + '/**', async route => {
      const {pathname} = new URL(route.request().url());
      await route.fulfill({response: await route.fetch({url: server.url.origin + pathname})});
    });
  } else await page.addInitScript(camera, settings);
  await page.goto(origin ?? server.url.href);
  const live = count => page.waitForFunction(
    n => camera.tracks.filter(track => track.readyState === 'live').length === n, count, {timeout: 1000});
  const press = name => page.getByRole('button', {name, exact: true}).click();
  return {
    page, errors, live, press,
    close: () => browser.close(),
    asks: () => page.evaluate(() => camera.asks),
    playing: () => page.waitForFunction(() => document.querySelector('video')?.videoWidth > 0),
    /** The size of the next photo and the colors at its left edge, middle and right edge. */
    async photo() {
      const shot = page.getByTestId('shot'), before = await shot.textContent();
      await press('Take photo');
      await page.waitForFunction(before => {
        const now = document.querySelector('[data-testid=shot]').textContent;
        return now && now !== before;
      }, before);
      return page.evaluate(async url => {
        const image = new Image();
        image.src = url;
        await image.decode();
        const {width, height} = image, canvas = Object.assign(document.createElement('canvas'), {width, height});
        const context = canvas.getContext('2d');
        context.drawImage(image, 0, 0);
        const color = x => [...context.getImageData(x, height / 2, 1, 1).data].slice(0, 3).map(v => v > 127 ? 1 : 0).join('');
        return [width, height, color(4), color(width / 2 - 8), color(width - 5)];
      }, await shot.textContent());
    },
  };
}
const RED = '100', GREEN = '010', BLUE = '001', WHITE = '111';

test.each(engines)('%s: the photo is what the view shows, from the one open camera', async engine => {
  const {page, press, photo, playing, live, asks, errors, close} = await open(engine);
  try {
    expect(await asks()).toEqual([]);
    await press('Show');
    await playing();
    const transform = () => page.evaluate(() => getComputedStyle(document.querySelector('video')).transform);
    expect(await transform()).toBe('none');
    // The square view shows the middle 720 pixels.
    expect(await photo()).toEqual([720, 720, RED, GREEN, WHITE]);
    await press('Closer');
    expect(await transform()).toBe('matrix(2, 0, 0, 2, 0, 0)');
    expect(await photo()).toEqual([360, 360, GREEN, GREEN, BLUE]);
    await press('Fit');
    expect(await photo()).toEqual([640, 640, GREEN, GREEN, BLUE]);
    expect(await asks()).toEqual(['environment']);
    await live(1);
    await press('Turn');
    await page.waitForFunction(() => camera.asks.length === 2);
    await playing();
    expect(await transform()).toBe('matrix(-2, 0, 0, 2, 0, 0)');
    expect(await photo()).toEqual([640, 640, GREEN, GREEN, BLUE]);
    expect(await asks()).toEqual(['environment', 'user']);
    await live(1);
    expect(errors).toEqual([]);
  } finally { await close(); }
}, 60000);

test.each(engines)('%s: review stops the camera, retake discards the photo and an inactive view stays off', async engine => {
  const {page, press, live, asks, photo, playing, close} = await open(engine);
  try {
    await press('Show');
    await playing();
    await photo();
    await press('Review');
    await live(0);
    const still = page.locator('[data-testid=finder] img');
    await still.waitFor();
    expect(await still.evaluate(async img => { await img.decode(); return img.naturalWidth; })).toBe(720);
    await press('Retake');
    await live(1);
    await still.waitFor({state: 'detached'});
    await press('Reuse');
    await page.waitForFunction(() => document.querySelector('[data-testid=why]').textContent === 'expired');
    await live(0);
    await press('Retake');
    await live(1);
    await press('Toggle');
    await live(0);
    await press('Take photo');
    await page.waitForFunction(() => document.querySelector('[data-testid=code]').textContent === 'CameraUnavailable');
    expect(await asks()).toEqual(['environment', 'environment', 'environment']);
  } finally { await close(); }
}, 60000);

test.each(engines)('%s: a second preview waits for the camera and takes over when the first stops', async engine => {
  const {page, press, live, asks, playing, close} = await open(engine);
  try {
    await press('Show');
    await playing();
    await press('Another');
    await page.waitForFunction(() => document.querySelector('[data-testid=why]').textContent === 'busy');
    expect(await asks()).toEqual(['environment']);
    await press('Toggle');
    await page.waitForFunction(() => camera.asks.length === 2);
    await live(1);
    expect(await asks()).toEqual(['environment', 'user']);
  } finally { await close(); }
}, 60000);

test.each(engines)('%s: a photo right after opening or turning the camera waits for the size of the picture', async engine => {
  const {press, photo, asks, close} = await open(engine, 'app', {late: true});
  try {
    await press('Show');
    expect(await photo()).toEqual([720, 720, RED, GREEN, WHITE]);
    await press('Turn');
    expect(await photo()).toEqual([720, 720, RED, GREEN, WHITE]);
    expect(await asks()).toEqual(['environment', 'user']);
  } finally { await close(); }
}, 60000);

test.each(engines)('%s: a photo of a view that just lost its size says that the camera is off', async engine => {
  const {page, press, playing, asks, close} = await open(engine);
  try {
    await press('Show');
    await playing();
    // Both presses come before the browser measures the view again.
    await page.evaluate(() => {
      for (const button of document.querySelectorAll('button')) {
        if (['Flatten', 'Take photo'].includes(button.textContent)) button.click();
      }
    });
    await page.waitForFunction(() => document.querySelector('[data-testid=message]').textContent.includes('The camera is off.'));
    expect(await asks()).toEqual(['environment']);
  } finally { await close(); }
}, 60000);

test.each(engines)('%s: the view is an image for a screen reader while it has a label', async engine => {
  const {page, press, close} = await open(engine);
  try {
    const role = role => page.waitForFunction(
      role => document.querySelector('[data-testid=finder]').getAttribute('role') === role, role);
    await press('Show');
    await role('img');
    const label = text => page.evaluate(text => {
      const view = document.querySelector('[data-testid=finder]');
      text ? view.setAttribute('aria-label', text) : view.removeAttribute('aria-label');
    }, text);
    await label(null);
    await role(null);
    await label('Front camera');
    await role('img');
  } finally { await close(); }
}, 60000);

test.each(engines)('%s: content after the view lies above it and takes presses', async engine => {
  const {page, press, playing, close} = await open(engine);
  try {
    await press('Show');
    await playing();
    expect(await page.getByRole('img', {name: 'Camera'}).count()).toBe(1);
    await page.mouse.click(150, 150);
    await page.getByRole('button', {name: 'Over 1'}).waitFor();
  } finally { await close(); }
}, 60000);

test.each(engines)('%s: the camera stops within a second wherever nobody sees the view', async engine => {
  const {page, press, live, asks, close} = await open(engine);
  try {
    const hide = hidden => page.evaluate(hidden => {
      Object.defineProperty(document, 'hidden', {configurable: true, get: () => hidden});
      document.dispatchEvent(new Event('visibilitychange'));
    }, hidden);
    const scroll = y => page.evaluate(y => scrollTo(0, y), y);
    await press('Show');
    await live(1);
    for (const move of [hide, scroll]) {
      await move(move === hide ? true : 1500);
      await live(0);
      await move(move === hide ? false : 0);
      await live(1);
    }
    await press('Flatten');
    await live(0);
    await press('Flatten');
    await live(1);
    const show = value => page.evaluate(value => {
      document.querySelector('[data-testid=finder]').parentElement.style.visibility = value;
    }, value);
    await show('hidden');
    await live(0);
    await show('');
    await live(1);
    await press('Show');
    await live(0);
    // A stream that arrives after the view left is stopped.
    await page.evaluate(() => { camera.hold = true; });
    await press('Show');
    await page.waitForFunction(() => camera.answer);
    await press('Show');
    const count = await page.evaluate(() => { camera.answer(); return camera.tracks.length; });
    await page.waitForFunction(n => camera.tracks.length > n, count);
    await live(0);
    expect(await asks()).toHaveLength(6);
  } finally { await close(); }
}, 60000);

test.each(engines)('%s: a refusal says why, and the next photo asks again', async engine => {
  const {page, press, photo, live, asks, close} = await open(engine, 'app', {refuse: 'NotAllowedError'});
  try {
    const why = text => page.waitForFunction(
      text => document.querySelector('[data-testid=why]').textContent === text, text);
    await press('Show');
    await why('denied');
    await press('Take photo');
    await page.waitForFunction(() => document.querySelector('[data-testid=code]').textContent === 'PermissionDenied');
    expect(await asks()).toHaveLength(2);
    await page.evaluate(() => { camera.refuse = null; });
    expect((await photo()).slice(0, 2)).toEqual([720, 720]);
    await live(1);
    await page.evaluate(() => {
      const [track] = camera.tracks;
      track.stop();
      track.onended();
    });
    await why('failed');
    await page.evaluate(() => { camera.refuse = 'NotFoundError'; });
    await press('Turn');
    await why('missing');
  } finally { await close(); }
}, 60000);

test.each(engines)('%s: a page that opens with the view asks at the first press, and a covered route stops', async engine => {
  const {page, press, live, asks, playing, photo, close} = await open(engine, 'opening', {state: 'prompt'});
  try {
    await page.locator('video').waitFor();
    await page.waitForFunction(() => camera.queried);
    expect(await asks()).toEqual([]);
    expect(await photo()).toEqual([720, 720, RED, GREEN, WHITE]);
    expect(await asks()).toEqual(['environment']);
    await press('Help');
    await page.getByText('Hold the card still').waitFor();
    await live(0);
    await page.goBack();
    await live(1);
    await playing();
  } finally { await close(); }
  const allowed = await open(engine, 'opening', {state: 'granted'});
  try {
    await allowed.live(1);
  } finally { await allowed.close(); }
}, 60000);

test.each(engines)('%s: a browser that cannot tell the permission waits for a press, and a click without a pointer is one', async engine => {
  const {page, live, asks, close} = await open(engine, 'opening', {state: 'unknown'});
  try {
    await page.waitForFunction(() => camera.queried);
    // The view would ask in the promise jobs that follow the answer.
    await page.evaluate(() => new Promise(done => setTimeout(done)));
    expect(await asks()).toEqual([]);
    await page.evaluate(() => document.body.click());
    await live(1);
  } finally { await close(); }
}, 60000);

test.each(engines)('%s: a photo that a timer takes does not wait for a press', async engine => {
  const {page, asks, close} = await open(engine, 'timed', {state: 'prompt'});
  try {
    await page.waitForFunction(() => document.querySelector('[data-testid=shot]').textContent);
    expect(await asks()).toEqual(['environment']);
  } finally { await close(); }
}, 60000);

test.each(engines)('%s: a page without HTTPS says so in the view and in the photo', async engine => {
  const {page, press, close} = await open(engine, 'app', {}, 'http://finder.test');
  try {
    const says = id => page.waitForFunction(
      id => document.querySelector(`[data-testid=${id}]`).textContent.includes('Open this page over HTTPS'), id);
    await press('Show');
    await page.waitForFunction(() => document.querySelector('[data-testid=why]').textContent === 'failed');
    await press('Take photo');
    await says('message');
  } finally { await close(); }
}, 60000);

test('takePhoto without the view opens a camera of its own and links nothing of the view', async () => {
  expect(scripts('app').map(path => path.split('/').pop())).toEqual(['camera.mjs', 'viewfinder.mjs']);
  const [camera, ...others] = scripts('still');
  expect(others).toEqual([]);
  expect(readFileSync(join(work, 'still-site', camera), 'utf8')).not.toMatch(/finder/i);
  const {photo, live, asks, close} = await open('chromium', 'still');
  try {
    expect((await photo()).slice(0, 2)).toEqual([1280, 720]);
    expect(await asks()).toEqual(['any']);
    await live(0);
  } finally { await close(); }
});
