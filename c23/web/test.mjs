// Run from c23/. Chromium sees only the files of each build, at the same origin.
import { chromium } from 'playwright-core';
import { execFileSync } from 'node:child_process';
import { resolve, sep } from 'node:path';
import { copyFileSync, cpSync, existsSync, mkdirSync, readFileSync, symlinkSync, writeFileSync } from 'node:fs';
import assert from 'node:assert/strict';
import { largeLiveList, messagesStress } from './test-transcript.mjs';
import { sharedElements } from './test-shared.mjs';
import { canvasGallery, compareGallery, regions } from './test-canvas.mjs';
import { reflow } from './test-reflow.mjs';

const reference = process.env.EXACT_REFERENCE;
const samples = [
  ['hello', 'apps/hello/app.contract'],
  ['counter', 'semantics/corpus/counter.contract'],
  ['inputs', 'semantics/corpus/actions/input-change.contract'],
  ['visibility', 'semantics/corpus/views/when-else.contract'],
  ['testid-dynamic', 'semantics/corpus/views/testid-dynamic.contract'],
  ['slots', 'apps/select-walk-fixture/app.contract'],
  ['windows-desk', 'apps/windows-desk/app.contract'],
  ['weather-now', 'apps/weather-now/app.contract'],
  ['theme-fixture', 'apps/theme-fixture/app.contract'],
  ['forma-host', 'apps/forma-host/app.contract'],
  ['orientation-fixture', 'apps/orientation-fixture/app.contract'],
  ['module-fixture', 'apps/module-fixture/app.contract'],
  ['listen-fixture', 'apps/listen-fixture/app.contract'],
  ['sparkline', 'apps/sparkline/app.contract'],
  ['motion-gallery', 'apps/motion-gallery/app.contract'],
  ['svg-gallery', 'apps/svg-gallery/app.contract'],
  ['update-lab', 'apps/update-lab/app.contract'],
  ['variable-type', 'apps/variable-type/app.contract'],
  ['video-player', 'apps/video-player/app.contract'],
  ['carousel', 'apps/carousel/app.contract'],
  ['stream-fixture', 'apps/stream-fixture/app.contract'],
  ['textflow', 'apps/textflow/app.contract'],
  ['geofence-fixture', 'apps/geofence-fixture/app.contract'],
  ['activity-fixture', 'apps/activity-fixture/app.contract'],
  ['completion-storm', 'apps/completion-storm/app.contract'],
  ['contacts-calendar-fixture', 'apps/contacts-calendar-fixture/app.contract'],
  ['map-demo', 'apps/map-demo/app.contract'],
  ['unsaid', 'apps/unsaid/app.contract'],
  ['messages-stress', 'apps/messages-stress/app.contract'],
  ['large-live-list', 'apps/large-live-list/app.contract'],
  ['typetour', 'apps/typetour/app.contract'],
  ['shared-elements', 'apps/shared-elements/app.contract'],
  ['canvas-gallery', 'apps/canvas-gallery/app.contract'],
  ['reflow', 'apps/reflow/app.contract'],
  ['material', 'apps/material-specimens/app.contract'],
  ['disabled', 'apps/material-specimens/specimens/text-field-disabled.contract'],
  ['filled', 'apps/material-specimens/specimens/filled-button.contract'],
  ['checked', 'apps/material-specimens/specimens/checkbox-checked.contract'],
  ...[
    'checkbox-unchecked', 'filled-button-disabled', 'filled-button-icon',
    'icon-button', 'icon-button-outlined', 'icon-button-tonal', 'icon-toggle-checked',
    'outlined-button', 'radio-selected', 'radio-unselected', 'segmented-buttons',
    'text-button-icon', 'text-button', 'text-field-empty', 'text-field-filled',
    'text-field-focused', 'tonal-button-disabled', 'tonal-button',
    'navigation-bar', 'top-app-bar', 'top-app-bar-up',
  ].map(name => [name, 'apps/material-specimens/specimens/' + name + '.contract']),
];
for (const name of process.argv.slice(2))
  assert(samples.some(([key]) => key === name), 'Unknown sample ' + name);
// A partial redraw of a formerly hovered button can leave different
// antialiasing at its border. Compare complete rasters on both paths.
const browser = await chromium.launch({
  executablePath: process.env.CHROMIUM_PATH, args: ['--disable-partial-raster'],
});
let failures = 0;

// Keep both programs offline and exercise the declared sources through fetch.
async function weatherFixture(page) {
  const forecasts = [], queries = [];
  const loading = Promise.withResolvers();
  const headers = { 'access-control-allow-origin': '*' };
  await page.route('https://api.open-meteo.com/v1/forecast?*', async route => {
    const url = new URL(route.request().url());
    forecasts.push(url.search);
    if (forecasts.length === 1) await loading.promise;
    if (forecasts.length <= 2) return route.fulfill({ status: 503, headers });
    return route.fulfill({ headers, json: { current: {
      temperature_2m: forecasts.length === 3 ? -2.3 : 22.7,
      apparent_temperature: 16.8, wind_speed_10m: 5.7, relative_humidity_2m: 83,
    } } });
  });
  await page.route('https://geocoding-api.open-meteo.com/v1/search?*', route => {
    const url = new URL(route.request().url());
    queries.push(url.search);
    const results = [
      { id: 3448439, name: 'São Paulo', admin1: 'São Paulo', country: 'Brazil', latitude: -23.55, longitude: -46.63 },
      { id: 2, name: 'São João', country: 'Portugal', latitude: 38, longitude: -27 },
      { id: 3, name: 'São Pedro', admin1: 'Bahia', latitude: 0, longitude: 0 },
      { id: 4, name: 'São Luís', latitude: 0, longitude: 0 },
    ];
    return route.fulfill({ headers, json: url.searchParams.get('name') === 'São' ? { results } : {} });
  });
  return { forecasts, queries, loading };
}

// A desktop Chromium session cannot rotate a real mobile device. Observe
// both hosts' requests and releases at the browser API boundary.
function screenAPIs() {
  window.rotation = null;
  window.awake = false;
  Object.defineProperties(screen.orientation, {
    lock: { value: async type => { window.rotation = type; } },
    unlock: { value: () => { window.rotation = null; } },
  });
  Object.defineProperty(navigator, 'wakeLock', { value: {
    async request(type) {
      if (type !== 'screen') throw Error('Unexpected wake lock');
      const sentinel = new EventTarget();
      window.awake = true;
      sentinel.release = async () => {
        sentinel.released = true;
        window.awake = false;
        sentinel.dispatchEvent(new Event('release'));
      };
      return sentinel;
    },
  } });
}

function locationAPI() {
  const permission = window.geoPermission = { state: 'prompt' };
  const requests = window.positions = [];
  Object.defineProperty(navigator, 'permissions', { value: {
    query: async ({ name }) => name === 'geolocation' ? permission : null,
  } });
  Object.defineProperty(navigator, 'geolocation', { value: {
    getCurrentPosition(success, failure, options) { requests.push({ success, failure, options }); },
  } });
}

function streamFixture() {
  const nativeFetch = globalThis.fetch;
  const connections = globalThis.connections = [];
  globalThis.fetch = async (request, options) => {
    const url = String(request.url || request);
    if (!url.startsWith('http://127.0.0.1:4340/')) return nativeFetch(request, options);
    const connection = { url, active: true };
    connections.push(connection);
    const body = new ReadableStream({
      start(controller) {
        const signal = options?.signal || request.signal;
        signal?.addEventListener('abort', () => {
          if (connection.active) controller.close();
          connection.active = false;
        });
        const avcc = Uint8Array.of(0, 0, 0, 5, 1, 1, 66, 224, 30, 0, 0, 0, 2, 2, 1, 0, 0, 0, 2, 3, 2);
        controller.enqueue(avcc.slice(0, 2));
        controller.enqueue(avcc.slice(2));
      },
      cancel() { connection.active = false; },
    });
    const response = new Response(body, { headers: { 'content-type': 'application/octet-stream' } });
    Object.defineProperty(response, 'url', { value: url });
    return response;
  };
  globalThis.WebSocket = class extends EventTarget {
    static CONNECTING = 0; static OPEN = 1; static CLOSING = 2; static CLOSED = 3;
    constructor(url) {
      super();
      this.url = String(url);
      this.active = true;
      this.readyState = 0;
      connections.push(this);
      setTimeout(() => {
        if (!this.active) return;
        this.readyState = 1;
        this.emit(new Event('open'));
        const frame = new Uint8Array(70000);
        frame.set([83, 69, 77, 85, 1, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 8, 0, 0, 0, 1, 103, 66, 224, 30]);
        this.emit(new MessageEvent('message', { data: frame.buffer }));
      }, 0);
    }
    emit(event) { this.dispatchEvent(event); this['on' + event.type]?.(event); }
    close() {
      this.active = false;
      this.readyState = 3;
      this.emit(new CloseEvent('close', { code: 1000, wasClean: true }));
    }
  };
  const instantiate = WebAssembly.instantiate;
  WebAssembly.instantiate = async (...args) => {
    const result = await instantiate(...args);
    if (result.instance?.exports?.ex_stream_frames) globalThis.feeds = result.instance.exports;
    return result;
  };
}

async function stormFixture(page) {
  const { createFixture } = await import('../../apps/completion-storm/fixture.mjs');
  await page.context().grantPermissions(['local-network-access'], { origin: 'http://127.0.0.1' });
  const fixture = await createFixture({ port: 0, controlPort: 0, dist: null });
  // Use two private ports for each test. Chromium still owns the socket
  // pools, CORS preflight, truncated reads and cancellation on navigation.
  for (const [port, server] of [[4319, fixture.data], [4320, fixture.control]]) {
    await page.route('http://127.0.0.1:' + port + '/api/**', route => {
      const url = new URL(route.request().url());
      return route.continue({ url: server + url.pathname + url.search });
    });
  }
  return fixture;
}

async function exercise(dir, sample, width, scheme, variant, socket) {
  const page = await browser.newPage({ viewport: { width, height: 720 }, colorScheme: scheme });
  const origin = sample === 'completion-storm' || socket ? 'http://127.0.0.1' : 'https://exact.test';
  if (socket) await page.context().grantPermissions(['local-network-access'], { origin });
  page.setDefaultTimeout(20000);
  const errors = [];
  page.on('pageerror', e => errors.push(e.message));
  await page.route('**/*', route => {
    const url = new URL(route.request().url());
    const entry = url.pathname === '/' || (sample === 'activity-fixture' && url.pathname === '/detail');
    const path = resolve(dir, '.' + (entry ? '/index.html' : url.pathname));
    if (url.origin !== origin || !path.startsWith(resolve(dir) + sep) || !existsSync(path)) return route.abort();
    const range = route.request().headers().range?.match(/^bytes=(\d+)-(\d*)$/);
    if (range && path.endsWith('.mp4')) {
      const bytes = readFileSync(path);
      const start = Number(range[1]);
      const end = range[2] ? Number(range[2]) : bytes.length - 1;
      return route.fulfill({ status: 206, contentType: 'video/mp4', body: bytes.subarray(start, end + 1),
        headers: { 'accept-ranges': 'bytes', 'content-range': 'bytes ' + start + '-' + end + '/' + bytes.length } });
    }
    return route.fulfill({ path });
  });
  const weather = sample === 'weather-now' && await weatherFixture(page);
  const storm = sample === 'completion-storm' && await stormFixture(page);
  if (sample === 'map-demo') {
    // Preserve the app's tile template and credit. Both builds see the
    // same offline tiles at the positions requested by the map.
    await page.route('https://tile.openstreetmap.org/**', route => route.fulfill({
      contentType: 'image/svg+xml',
      body: '<svg xmlns="http://www.w3.org/2000/svg" width="256" height="256"><rect width="256" height="256" fill="#e8ecef" stroke="#c9d1d8"/></svg>',
    }));
  }
  if (sample === 'module-fixture') await page.addInitScript(locationAPI);
  if (sample === 'shared-elements') await page.emulateMedia({ reducedMotion: 'reduce' });
  if (sample === 'unsaid') {
    await page.emulateMedia({ reducedMotion: 'reduce' });
    await page.addInitScript(() => {
      window.emitted = [];
      navigator.vibrate = ms => { window.emitted.push(['vibrate', ms]); return true; };
      Object.defineProperty(navigator, 'clipboard', { value: {
        writeText: async text => window.emitted.push(['copy', text]),
      } });
      navigator.share = async data => window.emitted.push(['share', data]);
      window.open = (...args) => window.emitted.push(['open', ...args]);
    });
  }
  if (sample === 'contacts-calendar-fixture') await page.addInitScript(available => {
    // Exercise both browser capabilities without opening a real picker.
    Object.defineProperty(navigator, 'contacts', { value: available ? {
      async select(properties, options) {
        window.picker = { properties, options, activated: navigator.userActivation.isActive };
        return [{ name: ['Ana', 'Silva'], email: ['ana@example.invalid'] }, { name: ['Zoë'] }];
      },
    } : undefined });
  }, width >= 600);
  if (sample === 'variable-type') await page.emulateMedia({ reducedMotion: 'reduce' });
  if (sample === 'stream-fixture') await page.addInitScript(streamFixture);
  if (sample === 'orientation-fixture') {
    await page.addInitScript(screenAPIs);
    await page.emulateMedia({ reducedMotion: 'reduce' });
  }
  const id = name => page.getByTestId(name);
  const frames = [];
  async function capture() {
    await page.mouse.move(width - 1, sample === 'shared-elements' ? 0 : 710);
    // Disabling animations restarts even the explicitly paused ring. Let
    // the toolbar finish its hover transition without changing its phase.
    const frozen = sample === 'sparkline';
    const motion = sample === 'motion-gallery';
    const svg = sample === 'svg-gallery';
    if (frozen || motion || svg) await id(frozen ? 'freeze' : 'page-1').evaluate(el => Promise.all(
      el.parentElement.getAnimations({ subtree: true }).map(a => a.finished.catch(() => {}))));
    if (motion) await page.evaluate(async () => {
      const running = [];
      for (const a of document.getAnimations()) {
        if (a instanceof CSSTransition) a.finish();
        if (a instanceof CSSAnimation && a.playState === 'running') {
          a.pause();
          running.push(a);
        }
      }
      await Promise.all(running.map(a => a.ready));
      for (const a of running) a.currentTime = 300;
    });
    const frame = await page.screenshot({
      animations: frozen || motion || svg ? 'allow' : 'disabled', caret: 'hide',
      // Decoders run on independent clocks. Check the bytes and decoding of
      // each GIF/WebP below and compare the rest at the same animation time.
      mask: motion ? [page.locator('img:visible')] : sample === 'video-player' ? [id('video')] : [],
    });
    const folder = 'build/screens/' + sample + '/' + width + '-' + scheme;
    mkdirSync(folder, { recursive: true });
    writeFileSync(folder + '/' + variant + '-' + frames.length + '.png', frame);
    if (sample === 'canvas-gallery') frame.regions = await regions(page);
    frames.push(frame);
  }
  try {
    await page.goto(origin + '/');
    await page.waitForSelector('#exact-root > *');
    if (sample === 'hello') {
      assert.equal(await page.locator('#exact-root').innerText(), 'Hello world');
    } else if (sample === 'counter') {
      assert.equal(await id('msg').innerText(), 'hi: 0 (0)');
      await capture();
      await id('inc').click();
      await id('add').click();
      assert.equal(await id('msg').innerText(), 'hi!: 7 (14)');
    } else if (sample === 'inputs') {
      await id('first').fill('João');
      assert.equal(await id('full').innerText(), '');
      await id('last').fill('李 😀');
      await id('last').press('Enter');
      assert.equal(await id('meta').innerText(), 'last 2');
      assert.equal(await id('full').innerText(), 'João 李 😀');
      if (variant === 'c23') {
        await id('last').fill('x'.repeat(1024));
        await id('last').blur();
        assert.equal(await id('last').inputValue(), '李 😀');
      }
      await id('first').fill('<img>');
      await id('first').blur();
      assert.equal(await id('full').innerText(), '<img> 李 😀');
      assert.equal(await page.locator('img').count(), 0);
    } else if (sample === 'visibility') {
      assert.equal(await id('reset').isVisible(), false);
      await id('inc').click();
      assert.equal(await id('nonzero').innerText(), 'n=1');
      assert(await id('few').isVisible());
      await id('inc').click();
      assert.equal(await id('reset').isVisible(), false);
      await id('inc').click();
      assert(await id('many').isVisible());
      assert.equal(await id('few').isVisible(), false);
      await capture();
      await id('reset').click();
      assert(await id('zero').isVisible());
    } else if (sample === 'testid-dynamic') {
      assert.equal(await id('btn-a').count(), 2);
      await id('btn-a').first().click();
      assert.equal(await id('hits').innerText(), '1');
      await id('flip').click();
      await id('btn-a').click();
      await id('btn-b').click();
      assert.equal(await id('hits').innerText(), '121');
    } else if (sample === 'slots') {
      for (const [name, text] of [['body', 'body'], ['glyph', 'g'], ['panel-fill', 'panel fill'], ['wrapped', 'wrapped']]) {
        assert.equal(await id(name).innerText(), text);
      }
      assert.equal((await id('post').boundingBox()).y, 240);
      assert.equal((await id('root').boundingBox()).width, width);
    } else if (sample === 'windows-desk') {
      const field = key => page.locator('#' + key);
      assert.equal(await field('title').inputValue(), 'Welcome to Windows Desk');
      assert.equal(await field('status').innerText(), 'Ready');
      assert.equal(await field('font').locator('option').count(), 3);
      await capture();
      await field('checklist').click();
      assert.equal(await field('title').inputValue(), "Today's checklist");
      assert.match(await field('body').inputValue(), /^TODAY/);
      await field('pin').check();
      await field('body').fill('Primeira linha\nSegunda linha');
      assert.equal(await field('status').innerText(), 'Unsaved changes');
      await field('body').blur();
      await capture();
      await field('new').click();
      assert.equal(await field('pin').isChecked(), false);
      assert.equal(await field('body').inputValue(), '');
      assert.equal(await field('title').inputValue(), 'Untitled');
      assert.equal(await field('status').innerText(), 'Ready');
    } else if (sample === 'weather-now') {
      const query = page.getByRole('searchbox', { name: 'Find a city' });
      await page.getByRole('progressbar', { name: 'Loading' }).waitFor();
      assert.equal(await id('city').innerText(), 'Berlin');
      await capture();
      weather.loading.resolve();
      assert.equal(await id('error').innerText(), "The weather couldn't be reached.");
      await capture();
      const retry = page.waitForResponse('https://api.open-meteo.com/v1/forecast?*');
      await id('retry').click();
      await retry;
      await id('error').waitFor();
      await id('retry').click();
      assert.equal(await id('temp').innerText(), '-2°');
      assert.equal(await id('feels').innerText(), 'Feels like 17°');
      assert.equal(await id('wind').innerText(), 'Wind 6 km/h · Humidity 83%');
      await capture();
      // Chromium may asynchronously underline city names, depending on its dictionary.
      await query.evaluate(el => { el.spellcheck = false; });
      await query.fill('  S ');
      assert(await id('city').isVisible());
      await query.fill('  nowhere  ');
      assert.equal(await id('none').innerText(), 'No places found.');
      await capture();
      await query.fill('  São  ');
      await id('place-3448439').waitFor();
      assert.deepEqual(await id('places').getByRole('button').allTextContents(),
        ['São PauloSão Paulo, Brazil', 'São JoãoPortugal', 'São PedroBahia', 'São Luís']);
      await capture();
      await id('place-3448439').click();
      assert.equal(await id('city').innerText(), 'São Paulo');
      assert.equal(await query.inputValue(), '');
      assert.equal(await id('temp').innerText(), '23°');
      assert.deepEqual(weather.queries, ['nowhere', 'S%C3%A3o'].map(
        name => '?name=' + name + '&count=6&language=en&format=json'));
      const forecast = (lat, lon) => '?latitude=' + lat + '&longitude=' + lon +
        '&current=temperature_2m,apparent_temperature,relative_humidity_2m,wind_speed_10m';
      const berlin = forecast(52.52, 13.41);
      assert.deepEqual(weather.forecasts, [berlin, berlin, berlin, forecast(-23.55, -46.63)]);
    } else if (sample === 'theme-fixture') {
      const color = name => id(name).evaluate(el => getComputedStyle(el).backgroundColor);
      const black = 'rgb(0, 0, 0)', dim = 'rgb(21, 32, 43)', white = 'rgb(255, 255, 255)';
      const start = scheme === 'dark' ? black : white;
      assert.equal(await color('page'), start);
      assert.equal(await color('light'), white);
      assert.equal(await color('dim-preview'), dim);
      assert.equal(await color('black-preview'), black);
      assert.equal(await page.locator('svg circle').evaluate(el => getComputedStyle(el).stroke), 'rgb(29, 155, 240)');
      await capture();
      await id('dim').click();
      assert.equal(await color('page'), scheme === 'dark' ? dim : white);
      await capture();
      await id('swap').click();
      assert.equal(await color('dim-preview'), black);
      assert.equal(await color('black-preview'), dim);
      await capture();
      await id('black').click();
      assert.equal(await color('page'), start);
      assert.equal(await color('black-preview'), dim);
    } else if (sample === 'forma-host') {
      const swatch = name => id(name).evaluate(el => getComputedStyle(el).getPropertyValue('--x-swatch-fill'));
      assert.equal(await page.locator('exact-swatch').count(), 2);
      assert.equal(await page.locator('[data-hatch="swatch"]').count(), 2);
      assert.notEqual(await swatch('window'), await swatch('pinned'));
      assert.equal(await swatch('window'), await swatch('android-window'));
      assert.equal(await swatch('pinned'), await swatch('android-pinned'));
      assert.equal(await id('window-said').textContent(), ' ×0');
      await capture();
      await id('flip').click();
      assert.equal(await swatch('window'), await swatch('pinned'));
      await capture();
      // No web implementation ships for the Apple view or Android hatch.
      // Exercise the original browser event protocol independently.
      const message = (name, value) => id(name).evaluate((el, value) =>
        el.dispatchEvent(new CustomEvent('exact-native', { detail: { kind: 'message', value } })), value);
      await message('window', 'Warm');
      await message('window', 'Cool');
      await message('pinned', 'Pinned');
      assert.equal(await id('window-said').innerText(), 'Cool ×2');
      assert.equal(await id('pinned-said').innerText(), 'Pinned ×1');
    } else if (sample === 'orientation-fixture') {
      // Follow apps/orientation-fixture/test/drive.mjs through nested locks.
      const step = async (name, orientation, awake = false) => {
        if (name) await id(name).click();
        // The original JS host updates navigator.wakeLock on render commits.
        // A native dialog command can open without triggering a commit.
        await page.waitForFunction(([orientation, awake, variant]) =>
          window.rotation === orientation && (variant === 'c23' ? window.awake : !!window.exact.wakelock().held) === awake,
        [orientation, awake, variant]);
      };
      await step(null, null);
      await capture();
      await step('page-portrait', 'portrait');
      await step('page-none', null);
      await step('page-current', await page.evaluate(() => screen.orientation.type));
      await step('page-none', null);
      await step('page-landscape', 'landscape');
      await step('open-dialog', 'landscape', true);
      await page.locator('dialog:modal').waitFor();
      await capture();
      await step('close-dialog', 'landscape');
      await step('open-dialog', 'landscape', true);
      await page.keyboard.press('Escape');
      await page.locator('dialog:modal').waitFor({ state: 'hidden' });
      await step(null, 'landscape');
      await step('page-portrait', 'portrait');
      await step('open-sheet', 'landscape');
      await page.waitForURL('https://exact.test/sheet');
      await capture();
      await step('sheet-none', 'portrait');
      await step('sheet-landscape', 'landscape');
      await step('open-over', 'landscape');
      await page.waitForURL('https://exact.test/over');
      assert.equal(await page.locator('[role="dialog"][aria-modal="true"]:not([inert])').count(), 1);
      await capture();
      await step('close-over', 'landscape');
      await step('close-sheet', 'portrait');
      await step('page-none', null);
      await step('root-portrait', 'portrait');
      await step('open-landscape', 'landscape');
      await page.waitForURL('https://exact.test/landscape');
      await capture();
      await step('landscape-back', 'portrait');
      await page.waitForURL('https://exact.test/');
      await step('page-any', 'any');
      await step('page-portrait', 'portrait');
      await step('side-landscape', null);
      await step('side-none', 'portrait');
      await step('page-sideways', 'portrait');
      assert.equal(await id('page-word').innerText(), 'Page: sideways');
    } else if (sample === 'module-fixture') {
      await page.waitForFunction(() => !!window.geoPermission.onchange);
      assert.equal(await page.evaluate(() => window.positions.length), 0);
      assert.equal(await id('status').innerText(), 'prompt');
      assert.equal(await id('here').innerText(), 'none');
      await capture();
      const permission = state => page.evaluate(state => {
        window.geoPermission.state = state;
        return window.geoPermission.onchange();
      }, state);
      await permission('granted');
      assert.equal(await id('status').innerText(), 'granted');
      await id('locate').click();
      await id('locate').click();
      assert.deepEqual(await page.evaluate(() => window.positions.map(r => r.options)),
        [{ maximumAge: 600000 }, { maximumAge: 600000 }]);
      await page.evaluate(() => {
        window.positions[1].success({ coords: { latitude: -23.55, longitude: -46.63 } });
        window.positions[0].failure({ code: 3 });
      });
      assert.equal(await id('here').innerText(), '-23.55,-46.63');
      await capture();
      await permission('denied');
      assert.equal(await id('status').innerText(), 'denied');
      for (const [code, expected] of [[3, 'TIMEOUT'], [2, 'POSITION_UNAVAILABLE'], [1, 'PERMISSION_DENIED']]) {
        await id('locate').click();
        await page.evaluate(code => window.positions.at(-1).failure({ code }), code);
        assert.equal(await id('here').innerText(), 'error ' + expected);
      }
    } else if (sample === 'listen-fixture') {
      await page.getByText('unsupported', { exact: true }).waitFor();
      assert.equal(await id('unsupported').innerText(), 'This host cannot listen.');
      assert.equal(await id('path').innerText(), '/tmp/exact-listen-fixture/echo.sock');
      assert.equal(await id('toggle').innerText(), 'Stop');
      assert.equal(await id('take-over').innerText(), 'Waits');
      await capture();
      await id('toggle').click();
      await id('take-over').click();
      assert.equal(await id('toggle').innerText(), 'Listen');
      assert.equal(await id('take-over').innerText(), 'Takes over');
      await id('answer').click();
      assert.equal(await id('answer').innerText(), 'Answer later (0)');
      await id('focus').click();
      assert.equal(await id('status').innerText(), 'unsupported');
    } else if (sample === 'sparkline') {
      const line = n => id('line-c' + n);
      const points = n => line(n).getAttribute('points');
      const ring = id('ring-c0');
      await id('row-c0').waitFor();
      assert.equal((await id('row-c0').boundingBox()).height, 64);
      assert.equal((await id('chart-c0').boundingBox()).width, 96);
      assert.equal(await line(0).getAttribute('pathLength'), '1');
      assert.equal(await line(0).evaluate(el => getComputedStyle(el).animationName), 'draw');
      const before = await points(0), other = await points(1);
      assert.equal(before.split(' ').length, 48);
      assert.equal(await id('chart-c0').evaluate(el => getComputedStyle(el).color), 'rgb(220, 38, 38)');
      assert((await id('row-c0').innerText()).includes('Voltaris0'));
      await id('freeze').click();
      assert.equal(await id('freeze').innerText(), 'Run');
      assert.equal(await line(0).evaluate(el => getComputedStyle(el).animationName), 'none');
      const radius = await ring.evaluate(el => parseFloat(getComputedStyle(el).r));
      assert(radius > 5 && radius < 6);
      await capture();
      await id('tick').click();
      await page.waitForFunction(before => document.querySelector('[data-testid="line-c0"]')?.getAttribute('points') !== before, before);
      assert.equal(await points(1), other);
      assert.notEqual(await points(0), before);
      assert.equal(await ring.evaluate(el => parseFloat(getComputedStyle(el).r)), radius);
      await capture();
      await id('rows').evaluate(el => { el.scrollTop = el.scrollHeight; });
      await id('row-c39').waitFor();
      assert((await id('row-c39').textContent()).includes('Kalypt4'));
      await id('freeze').click();
      assert.equal(await id('ring-c39').evaluate(el => getComputedStyle(el).animationPlayState), 'running');
      await id('freeze').click();
      await id('row-c39').waitFor();
    } else if (sample === 'motion-gallery') {
      // Keep Chromium's SVG filter on the same raster layer in both runs.
      await page.addStyleTag({ content: 'svg { will-change: transform }' });
      const assets = { gif: 'spin.gif', once: 'once.gif', zero: 'zero.gif', large: 'large.gif',
        webp: 'twice.webp', alpha: 'pulse.webp', round: 'spin.gif' };
      for (const [name, file] of Object.entries(assets)) {
        const image = id('fx-' + name);
        const bytes = await image.evaluate(async el => {
          await el.decode();
          return Array.from(new Uint8Array(await (await fetch(el.src)).arrayBuffer()));
        });
        assert(Buffer.from(bytes).equals(readFileSync('../apps/motion-gallery/assets/' + file)));
        assert.equal((await image.boundingBox()).width, 64);
        assert((await image.getAttribute('alt')).length > 0);
      }
      await page.waitForFunction(() =>
        getComputedStyle(document.querySelector('[data-testid="fx-blur"] > *')).filter === 'blur(0px)');
      assert.equal(await id('fx-held').evaluate(el => getComputedStyle(el.firstElementChild).animationPlayState), 'paused');
      assert.equal(await id('fx-sweep').evaluate(el => getComputedStyle(el.firstElementChild).animationName), 'sweep');
      await capture();
      await id('page-2').click();
      await id('skeleton').waitFor();
      assert.equal(await id('skeleton').evaluate(el => el.children.length), 12);
      assert.equal(await id('skeleton').evaluate(el =>
        el.getAnimations({ subtree: true }).filter(a => a.animationName === 'sweep').length), 36);
      await capture();
      await id('page-1').click();
      await id('fx-gif').waitFor();
    } else if (sample === 'svg-gallery') {
      const targets = ['shapes', 'color', 'gradients', 'plot', 'runs', 'hit',
        'arrows', 'mask-lum', 'blur', 'geometry'];
      for (const [i, target] of targets.entries()) {
        if (i) await id('page-' + (i + 1)).click();
        await id('fx-' + target).waitFor();
        if (target === 'hit') {
          assert.equal(await id('picked-label').innerText(), 'none');
          await id('fx-hit').locator('circle').press('Enter');
          assert.equal(await id('picked-label').innerText(), 'disc');
          await id('fx-bars').locator('g').press('Space');
          assert.equal(await id('picked-label').innerText(), 'bars');
          for (const [tile, x, y, label] of [['hit', 60, 40, 'disc'], ['hit', 5, 5, 'back'],
            ['bars', 24, 65, 'bars'], ['bars', 60, 20, 'line']]) {
            await id('fx-' + tile).click({ position: { x, y } });
            assert.equal(await id('picked-label').innerText(), label);
          }
          assert(await id('fx-bars').locator('polyline').evaluate(el => el === document.activeElement));
          await id('fx-bars').evaluate(el => Promise.all(
            el.parentElement.getAnimations({ subtree: true }).map(a => a.finished.catch(() => {}))));
        }
        if (target === 'blur') {
          const images = id('fx-image-filter').locator('img');
          assert.equal(await images.count(), 4);
          await images.evaluateAll(list => Promise.all(list.map(el => el.decode())));
        }
        if (i + 1 < targets.length) await capture();
      }
    } else if (sample === 'update-lab') {
      const panel = id('update-lab');
      const expectResult = async (name, value) => {
        await page.waitForFunction(([name, value]) =>
          [...document.querySelectorAll('[data-testid="' + name + '"]')].some(el =>
            el.getClientRects().length && el.textContent === value), [name, value]);
      };
      await expectResult('ts-result', '1 → 4');
      await expectResult('rust-result', '1 → 2');
      await expectResult('rust-executor', 'Executor: Wasm');
      await expectResult('rust-constants', 'Baked through Rust: Rust v13 × 2');
      await capture();
      await id('toggle-live').click();
      await id('note').fill('Persistent note');
      await id('increment').click();
      await expectResult('counter', 'Counter: 2');
      await expectResult('live-status', 'Live probes paused');
      await id('run-ts').click();
      await expectResult('ts-result', '2 → 8');
      await expectResult('rust-result', '1 → 2');
      await id('run-rust').click();
      await expectResult('rust-result', '2 → 4');
      await panel.evaluate(el => { el.scrollTop = el.scrollHeight; });
      await capture();
      await id('toggle-live').click();
      await id('increment').click();
      await expectResult('ts-result', '3 → 12');
      await expectResult('rust-result', '3 → 6');
      assert.equal(await id('note').inputValue(), 'Persistent note');
      await id('reset').click();
      await expectResult('ts-result', '1 → 4');
      await expectResult('rust-result', '1 → 2');
      assert.equal(await id('note').inputValue(), 'Keep this note through a reload');
      await panel.evaluate(el => { el.scrollTop = 0; });
    } else if (sample === 'variable-type') {
      const pad = id('pad');
      const row = id('row-0');
      const style = prop => row.evaluate((el, prop) => getComputedStyle(el).getPropertyValue(prop), prop);
      const settled = () => page.evaluate(() => Promise.all(document.getAnimations()
        .filter(a => a instanceof CSSTransition).map(a => a.finished.catch(() => {}))));
      await page.evaluate(() => document.fonts.ready);
      assert(await page.evaluate(() => [...document.fonts].some(face =>
        face.status === 'loaded' && face.weight === '100 1000' && face.stretch === '25% 151%')));
      assert.equal(await pad.getAttribute('aria-valuetext'), 'Width 100%, weight 918');
      assert.equal(await style('font-weight'), '918');
      assert.equal(await style('animation-name'), 'none');
      assert((await row.textContent()).startsWith('CT EXACT'));
      await capture();
      const box = await pad.boundingBox();
      assert.equal(box.width, 164);
      assert.equal(box.height, 140);
      await page.mouse.move(box.x + 20, box.y + 20);
      await page.mouse.down();
      assert.equal(await pad.getAttribute('aria-valuetext'), 'Width 50%, weight 1000');
      assert.equal(await style('font-stretch'), '50%');
      await page.mouse.move(box.x + 168, box.y + 145);
      await page.mouse.up();
      assert.equal(await pad.getAttribute('aria-valuetext'), 'Width 150%, weight 100');
      await pad.press('Home');
      await pad.press('Shift+ArrowLeft');
      assert.equal(await pad.getAttribute('aria-valuetext'), 'Width 90%, weight 944');
      await page.mouse.move(50, 60);
      await page.mouse.down();
      await settled();
      assert.equal(await style('font-weight'), '1000');
      assert.equal(await style('font-variation-settings'), '"slnt" -10');
      await capture();
      await page.mouse.up();
      await settled();
      assert.equal(await style('font-weight'), '944');
      await page.setViewportSize({ width: 390, height: 844 });
      await id('row-12').waitFor();
      await page.setViewportSize({ width: 1024, height: 768 });
      await id('row-12').waitFor({ state: 'hidden' });
      await page.emulateMedia({ reducedMotion: 'no-preference' });
      await page.waitForFunction(() =>
        getComputedStyle(document.querySelector('[data-testid="row-0"]')).animationName.includes('slide'));
      assert.match(await id('row-1').evaluate(el => getComputedStyle(el).animationDirection), /reverse/);
      await page.emulateMedia({ reducedMotion: 'reduce' });
      await page.setViewportSize({ width, height: 720 });
      await page.waitForFunction(() =>
        getComputedStyle(document.querySelector('[data-testid="row-0"]')).animationName === 'none');
    } else if (sample === 'video-player') {
      const video = id('video');
      const player = await video.elementHandle();
      const ready = () => page.waitForFunction(el => el.readyState >= 2 && el.duration >= 9.9 && el.duration <= 10.1, player);
      await ready();
      assert(await video.evaluate(el => el.muted && el.loop && el.controls && el.playsInline));
      await page.waitForFunction(el => !el.paused && el.currentTime > 0, player);
      await id('toggle').click();
      await page.waitForFunction(el => el.paused, player);
      await id('rewind').click();
      await page.waitForFunction(el => !el.seeking && el.currentTime < 0.01, player);
      // The native controls have independent fade timers. Compare the
      // decoded video frame directly, and the rest of the page separately.
      const frame = await video.evaluate(el => {
        const canvas = document.createElement('canvas');
        canvas.width = el.videoWidth;
        canvas.height = el.videoHeight;
        canvas.getContext('2d').drawImage(el, 0, 0);
        return canvas.toDataURL();
      });
      assert(frame.length > 100);
      frames.push(Buffer.from(frame));
      await capture();
      await id('forward').click();
      await page.waitForFunction(el => el.currentTime > 9.9 && !el.seeking, player);
      await id('back').click();
      await page.waitForFunction(el => el.currentTime < 0.1 && !el.seeking, player);
      await id('note').fill('Still playing');
      await id('note').press('Enter');
      await page.waitForFunction(() => document.activeElement?.id === 'done');
      assert(await player.evaluate(el => el === document.querySelector('video')));
      await id('fullscreen').click();
      await page.waitForFunction(el => document.fullscreenElement === el && getComputedStyle(el).objectFit === 'cover', player);
      await page.evaluate(() => document.exitFullscreen());
      await page.waitForFunction(el => getComputedStyle(el).objectFit === 'contain', player);
      assert.equal(await id('note').inputValue(), 'Still playing');
      await id('source').selectOption({ index: 1 });
      await id('video-error').waitFor();
      await id('source').selectOption({ index: 0 });
      await ready();
      await id('video-error').waitFor({ state: 'hidden' });
      await video.evaluate(el => el.pause());
      await id('rewind').click();
      await page.waitForFunction(el => el.paused && !el.seeking && el.currentTime < 0.01, player);
    } else if (sample === 'carousel') {
      const cards = () => id('strip').locator('[data-testid^="card-"]').count();
      const bounds = name => id(name).boundingBox();
      await id('card-2').waitFor();
      assert((await cards()) < 100);
      const first = await bounds('card-2');
      assert.equal(first.width, 160);
      await capture();
      await id('eager').click();
      await id('card-1999').waitFor({ state: 'attached' });
      assert.equal(await cards(), 2000);
      assert.deepEqual(await bounds('card-2'), first);
      await capture();
      await id('eager').click();
      await id('card-1999').waitFor({ state: 'detached' });
      await id('far').click();
      await page.waitForFunction(() => document.querySelector('[data-testid="strip"]').scrollLeft >= 99000);
      if (variant === 'c23') {
        await id('card-680').waitFor();
        assert.equal((await bounds('card-680')).x, 96);
        await id('strip').evaluate(el => { el.scrollLeft = el.scrollWidth; });
        await id('card-24999').waitFor();
        assert((await cards()) < 100);
      }
      await id('feed-page').click();
      await id('card-0-1').waitFor();
      assert.equal((await bounds('post-0')).height, 173);
      assert.equal((await bounds('post-1')).height, 81);
      await capture();
      if (variant === 'c23') {
        await id('strip-0').evaluate(el => { el.scrollLeft = el.scrollWidth; });
        await id('card-0-199').waitFor();
        await id('feed').evaluate(el => { el.scrollTop = 850; });
        await id('inbox-7').evaluate(el => { el.scrollTop = el.scrollHeight; });
        await id('msg-7-119').waitFor();
        assert.equal((await bounds('msg-7-119')).height, 100);
        await id('feed-far').click();
        assert.equal(await id('feed').evaluate(el => el.scrollTop), 6000);
        await id('feed-top').click();
        await id('card-0-199').waitFor();
      }
      await id('feed-page').click();
      await id('strip').evaluate(el => { el.scrollLeft = 0; });
      await id('card-0').waitFor();
    } else if (sample === 'stream-fixture') {
      const live = count => page.waitForFunction(count => ['a', 'b', 'c'].every((name, i) =>
        document.querySelector('[data-testid="' + name + '"]').textContent === (i < count ? name + ' live' : '')), count);
      const framesAt = list => page.waitForFunction(list => list.every((n, i) => feeds.ex_stream_frames(i) === n), list);
      assert.equal(await id('spinner').evaluate(el => getComputedStyle(el).animationName), 'turn');
      await capture();
      await id('ios-split').click();
      await live(1);
      if (variant === 'c23') {
        await framesAt([2, 0, 0]);
        assert.equal(await page.evaluate(() => connections[0].url), 'http://127.0.0.1:4340/ios/stream.avcc?split=1024');
      }
      await id('duo').click();
      await live(3);
      if (variant === 'c23') {
        await framesAt([2, 2, 1]);
        assert.equal(await page.evaluate(() => feeds.ex_stream_timestamp(2)), 4294967304);
      }
      await capture();
      for (const mode of ['three-android', 'three-ios', 'android', 'ios']) {
        await id(mode).click();
        await live(mode.startsWith('three') ? 3 : 1);
        if (variant === 'c23') {
          const n = mode.includes('android') ? 1 : 2;
          await framesAt(mode.startsWith('three') ? [n, n, n] : [n, 0, 0]);
        }
      }
      await id('stop').click();
      await live(0);
      if (variant === 'c23') assert(await page.evaluate(() => connections.every(c => !c.active)));
    } else if (sample === 'textflow') {
      const checkFlow = async name => {
        const layout = await id(name).evaluate(el => ({
          text: el.textContent,
          positions: [...el.children].map(s => [s.style.left, s.style.top, s.textContent]),
        }));
        assert(layout.positions.length > 1, name);
        return layout;
      };
      const snapshot = async () => {
        await id('textflow').evaluate(el => el.scrollIntoView({ block: 'start' }));
        await capture();
      };
      const before = await checkFlow('drag-prose');
      assert.equal(await page.evaluate(() => getComputedStyle(document.documentElement).colorScheme), scheme);
      await snapshot();
      const circle = id('orb-1');
      const start = await circle.boundingBox();
      const x = start.x + start.width / 2, y = start.y + start.height / 2;
      await page.mouse.move(x, y);
      await page.mouse.down();
      await page.mouse.move(x + 60, y + 30, { steps: 4 });
      await page.mouse.up();
      assert(Math.abs((await circle.boundingBox()).x - start.x - 60) < 1);
      const after = await checkFlow('drag-prose');
      assert.notDeepEqual(after.positions, before.positions);
      assert.equal(after.text, before.text);
      await snapshot();
      for (const scene of ['orbs', 'dancer', 'ball', 'editorial', 'polygon']) {
        await id('scene-' + scene).click();
        if (scene === 'editorial') {
          await checkFlow('editorial-left');
          await checkFlow('editorial-right');
        } else await checkFlow(scene + '-prose');
        if (scene === 'dancer' || scene === 'polygon') {
          const shape = id(scene === 'dancer' ? 'dancer-skirt' : 'triangle');
          assert.match(await shape.evaluate(el => getComputedStyle(el).clipPath), /^path\(/);
        }
        if (scene === 'ball') {
          const initial = await id('ball').evaluate(el => el.style.left);
          await page.waitForFunction(x => document.querySelector('[data-testid="ball"]').style.left !== x, initial);
          await id('pause').click();
          const stopped = await id('ball').evaluate(el => el.style.left);
          await snapshot();
          assert.equal(await id('ball').evaluate(el => el.style.left), stopped);
          await id('pause').click();
        } else await snapshot();
      }
      await id('scene-article').click();
      for (const name of ['lede', 'second', 'third']) await checkFlow('article-' + name);
      const small = await id('article').boundingBox();
      await snapshot();
      await id('type-size').click();
      assert((await id('article').boundingBox()).height > small.height);
      await id('appearance').click();
      assert.equal(await page.evaluate(() => getComputedStyle(document.documentElement).colorScheme), 'dark');
    } else if (sample === 'geofence-fixture') {
      // packages/geofencing/web exposes status, but no browser fence service.
      await id('absent').waitFor();
      await page.waitForFunction(() => document.querySelector('[data-testid="status"]')?.textContent === 'status: false unknown');
      assert.equal(await id('absent').innerText(), 'Geofencing is not available here');
      assert.equal(await id('count').innerText(), 'fences: 0');
      assert.equal(await id('heard').innerText(), 'nothing yet');
      assert.equal(await id('arrivals').innerText(), 'arrivals: 0');
      for (const name of ['arrive-switch', 'add-one', 'explain']) assert(!await id(name).isVisible());
    } else if (sample === 'activity-fixture') {
      // The original exactActivities Web reader reports linked=false.
      const route = async name => {
        await id('route').waitFor();
        assert.equal(await id('route').innerText(), 'Route ' + name + ' · 0 presses');
        assert(!await id('start-departure').isVisible());
        assert(!await id('send').isVisible());
      };
      await route('home');
      await capture();
      await page.goto('https://exact.test/detail');
      await route('detail');
    } else if (sample === 'completion-storm') {
      const lanes = width < 600 ? 6 : 128;
      const awaitText = (name, value) => id(name).filter({ hasText: value }).waitFor();
      const start = async () => {
        await id('start-wave').click();
        await awaitText('pending-count', lanes + ' pending lanes');
      };
      const held = async count => {
        const deadline = Date.now() + 10000;
        for (;;) {
          const stats = await (await fetch(storm.control + '/api/stats')).json();
          if (count ? stats.held >= count : !stats.held) return stats;
          assert(Date.now() < deadline, JSON.stringify(stats));
          await Bun.sleep(20);
        }
      };
      await id('count-' + lanes).click();
      await start();
      await held(2);
      await id('inspect-fixture').click();
      await awaitText('fixture-counts', /· [1-9]\d* held/);
      await id('stress-input').fill('typing while held');
      await id('interact').click();
      await awaitText('stress-echo', 'typing while held');
      await awaitText('interaction-count', 'Still interactive: 1 click');
      await capture();
      await id('navigate-away').click();
      await id('away-screen').waitFor();
      assert(!await id('lane-0').isVisible());
      assert((await held(0)).abandoned >= 2);
      await start();
      await held(2);
      await id('release-all').click();
      await id('stress-input').fill('during settlement');
      await awaitText('pending-count', /^0 pending lanes$/);
      assert.equal(await id('valid-count').innerText(), lanes + ' valid successes in this wave');
      assert.equal(await id('stress-echo').innerText(), 'during settlement');
      await awaitText('result-0', 'VALID · wave 2 lane 0');
      await awaitText('result-' + (lanes - 1), 'VALID · wave 2 lane ' + (lanes - 1));
      await id('errors-50').click();
      await start();
      await id('release-wave').click();
      await awaitText('pending-count', /^0 pending lanes$/);
      const failed = Array.from({ length: lanes }, (_, i) => (i * 37) % 100).filter(n => n < 50).length;
      assert.equal(await id('valid-count').innerText(), (lanes - failed) + ' valid successes in this wave');
      assert.equal(await id('failed-count').innerText(), failed + ' failed or invalid replies in this wave');
      await awaitText('result-0', 'HTTP 503');
      await awaitText('result-1', 'Malformed fixture JSON');
      await awaitText('result-3', 'Transport Network');
      if (lanes > 6) await awaitText('result-6', 'Invalid wave, lane or payload');
    } else if (sample === 'contacts-calendar-fixture') {
      for (const name of ['contacts-status', 'calendar-status'])
        await id(name).filter({ hasText: 'unknown unknown' }).waitFor();
      for (const name of ['contacts', 'calendars', 'events', 'saved', 'edited'])
        assert.equal(await id(name).textContent(), '');
      assert.equal(await id('chosen').innerText(), 'none');
      await capture();
      await id('pick').click();
      if (width >= 600) {
        await id('chosen').filter({ hasText: 'Ana Silva, Zoë' }).waitFor();
        assert.deepEqual(await page.evaluate(() => window.picker),
          { properties: ['name', 'email'], options: { multiple: true }, activated: true });
      } else assert.equal(await id('chosen').innerText(), 'none');
      await id('save').click();
      await id('raise').click();
      assert.equal(await id('saved').textContent(), '');
      const download = page.waitForEvent('download');
      await id('edit').click();
      const file = await download;
      assert.equal(file.suggestedFilename(), 'Fixture event.ics');
      const event = readFileSync(await file.path(), 'utf8');
      for (const line of ['BEGIN:VCALENDAR', 'DTSTART:20260916T080000Z', 'DURATION:PT30M',
        'SUMMARY:Fixture event', 'DESCRIPTION:Written by the fixture.', 'END:VCALENDAR'])
        assert(event.split('\r\n').includes(line));
      await id('edited').filter({ hasText: 'unknown' }).waitFor();
    } else if (sample === 'map-demo') {
      const map = id('map');
      const marker = name => map.locator('[data-marker="' + name + '"]');
      const settled = async () => {
        const tiles = map.locator('img.tile');
        await tiles.first().waitFor();
        await tiles.evaluateAll(images => Promise.all(images.map(image => image.decode())));
      };
      await marker('chinatown').waitFor();
      await settled();
      assert.equal(await map.locator('[data-marker]').count(), 4);
      assert.equal(await map.locator('.credit').innerText(), '© OpenStreetMap contributors');
      assert.equal(await id('selected').innerText(), 'No store selected');
      assert.equal(await id('zoom').innerText(), 'Zoom: 15');
      await capture();
      await id('pick-coit').click();
      assert.equal(await id('selected').innerText(), 'Selected: coit');
      assert.equal(await id('picks').innerText(), 'Pins selected on the map: 0');
      await id('toggle-badges').click();
      assert.equal(await marker('coit').innerText(), '$18');
      await marker('chinatown').click();
      assert.equal(await id('selected').innerText(), 'Selected: chinatown');
      assert.equal(await id('picks').innerText(), 'Pins selected on the map: 1');
      await capture();
      await map.getByRole('button', { name: 'Zoom out' }).click();
      await id('zoom').filter({ hasText: 'Zoom: 14' }).waitFor();
      await id('toggle-badges').click();
      await settled();
      await marker('ferry').click();
      assert.equal(await id('selected').innerText(), 'Selected: ferry');
      assert.equal(await id('picks').innerText(), 'Pins selected on the map: 2');
    } else if (sample === 'unsaid') {
      const open = async name => {
        await id(name === 'next' ? 'button' : 'open-' + name).click();
        await page.waitForURL(origin + '/' + name);
        await id(name === 'rows' ? name : name + '-heading').waitFor();
      };
      const back = async () => {
        await page.goBack();
        await page.waitForURL(origin + '/');
        await id('heading').waitFor();
        assert.equal(await id('field').inputValue(), 'Keep this');
      };
      await capture();
      await id('field').fill('Keep this');
      await open('next');
      await capture();
      await back();
      await open('rows');
      await id('row-2').waitFor();
      assert(!await id('row-239').count());
      await capture();
      const scroll = (name, prop) => id(name).evaluate((el, key) => {
        el[key] = 75;
        return el[key];
      }, prop);
      assert.equal(await scroll('strip', 'scrollLeft'), 75);
      assert.equal(await scroll('nested', 'scrollTop'), 75);
      for (const n of [150, 60]) {
        await id('jump').click();
        const row = id('row-' + n);
        await row.waitFor();
        assert.equal((await row.boundingBox()).y, (await id('rows').boundingBox()).y);
        await row.click();
        assert.equal(await id('picked').innerText(), 'Pressed row ' + n);
      }
      await capture();
      await back();
      await open('form');
      await capture();
      for (const type of ['email', 'password', 'number', 'search'])
        assert.equal(await id('f-' + type).getAttribute('type'), type);
      await id('f-notes').fill('First line\nSecond line');
      await id('f-plain').fill('Hi');
      await id('f-lower').fill('ABC');
      await id('f-max').fill('1234567');
      assert.equal(await id('echo').innerText(), 'plain "Hi", lower "abc", five "12345"');
      for (const name of ['first', 'second', 'last']) await id('f-' + name).fill(name);
      await id('f-last').press('Enter');
      assert.equal(await id('sent').innerText(), 'Submitted: first / second / last');
      await back();
      await open('surfaces');
      await id('more').locator('img').evaluate(el => el.decode());
      await capture();
      await id('held').click();
      assert.equal(await id('chose').innerText(), 'Chose: the row');
      await id('more').click();
      await id('menu-rename').waitFor();
      await capture();
      await id('menu-rename').click();
      assert.equal(await id('chose').innerText(), 'Chose: Rename');
      await id('held').click({ button: 'right' });
      await id('menu-share').waitFor();
      assert.equal(await id('chose').innerText(), 'Held: the row');
      await id('menu-share').click();
      await id('ask').click();
      await id('confirm-cancel').click();
      await id('ask-field').fill('ask');
      await id('confirm-delete').click();
      assert.equal(await id('chose').innerText(), 'Chose: Delete');
      await id('ask-three').click();
      await id('three-save').waitFor();
      await capture();
      await id('three-save').click();
      await id('about-open').click();
      await id('about-done').waitFor();
      await capture();
      await id('about-done').click();
      await back();
      await open('colours');
      await capture();
      await id('author').click();
      assert.equal(await id('author').innerText(), "The platform's accent");
      await capture();
      for (const name of ['check', 'radio', 'switch']) assert(await id(name).isChecked());
      assert.equal(await id('range').inputValue(), '60');
      assert.equal(await id('progress').getAttribute('value'), '60');
      assert.equal(await id('link-mail').getAttribute('href'), 'mailto:someone@example.com');
      assert.equal(await id('link-phone').getAttribute('href'), 'tel:+15550100');
      for (const name of ['haptic', 'press-haptic', 'copy', 'share', 'open-url']) await id(name).click();
      assert.deepEqual(await page.evaluate(() => window.emitted), [
        ['vibrate', 12], ['vibrate', 12], ['copy', 'Copied from Unsaid'],
        ['share', { title: 'Unsaid', text: 'Shared from Unsaid', url: 'https://example.com/unsaid' }],
        ['open', 'https://example.com/', '_blank', 'noopener,noreferrer'],
      ]);
      await back();
    } else if (sample === 'messages-stress') {
      await messagesStress(page, id, capture, variant);
    } else if (sample === 'large-live-list') {
      await largeLiveList(page, id, capture, socket);
    } else if (sample === 'shared-elements') {
      await sharedElements(page, id, capture, variant);
    } else if (sample === 'canvas-gallery') {
      await canvasGallery(page, id, capture, variant);
    } else if (sample === 'reflow') {
      await reflow(page, id, capture);
    } else if (sample === 'typetour') {
      const visit = async (key, path) => {
        await id(key).waitFor();
        assert.equal(new URL(page.url()).pathname, path);
        await page.evaluate(() => document.fonts.ready);
        await capture();
      };
      await visit('lock-screen', '/');
      await id('lock-unlock').click();
      await visit('home-screen', '/home');
      await id('dock-settings').click();
      await visit('settings-screen', '/settings');
      await id('toggle-airplane').click();
      for (const [field, value] of [['date', '2030-10-17'], ['time', '11:43'], ['alarm', '2030-10-17T11:43']]) {
        await id(field).fill(value);
        await id(field).blur();
        assert.equal(await id(field).inputValue(), value);
      }
      await id('row-display').click();
      await visit('display-screen', '/settings/display');
      assert.equal(await id('appearance').inputValue(), 'system');
      await id('appearance').selectOption('dark');
      assert.equal(await id('appearance').inputValue(), 'dark');
      await id('appearance').selectOption('system');
      await id('text-size').press('ArrowRight');
      assert.equal(await id('text-size').inputValue(), '1.01');
      await id('text-size').press('ArrowLeft');
      await id('text-size').press('ArrowLeft');
      assert.equal(await id('text-size').inputValue(), '0.99');
      await id('text-size').press('ArrowRight');
      await id('display-screen').getByTestId('home-bar').click();
      await id('dock-messages').click();
      await visit('messages-list', '/messages');
      for (const thread of ['nico', 'crew', 'mom', 'james', 'builds', 'ortega']) {
        await id('conversation-' + thread).click();
        await visit('thread-screen', '/messages/' + thread);
        await id('thread-back').click();
      }
      await id('messages-list').getByTestId('home-bar').click();
      await id('app-typetour').click();
      await id('back-settings').click();
      await id('row-app-lock').click();
      await id('lock-screen').waitFor();
    } else if (sample === 'material') {
      assert.equal(await page.locator('#exact-root').innerText(), "Launch with x_plan naming a specimen's plan.");
    } else if (sample === 'navigation-bar') {
      const tabs = page.getByRole('tablist');
      await tabs.waitFor();
      assert.deepEqual(await tabs.getByRole('tab').allTextContents(), ['Home', 'Starred', 'Settings']);
      await tabs.locator('img').evaluateAll(images => Promise.all(images.map(image => image.decode())));
      const vertical = width >= 840;
      await page.waitForSelector(vertical ? '[data-exact-sidebar-tabs]' : '[data-exact-tab-bar]');
      const selected = async name => {
        const tab = tabs.getByRole('tab', { name, selected: true });
        await tab.waitFor();
        const target = await tab.getAttribute('aria-controls');
        assert.equal(target, 'panel-' + name.toLowerCase());
        assert.equal(await page.getByRole('tabpanel').count(), 1);
        assert.equal(await page.getByRole('tabpanel').getAttribute('id'), target);
      };
      await selected('Home');
      await capture();
      await tabs.getByRole('tab', { name: 'Starred' }).click();
      await page.waitForURL('https://exact.test/starred');
      await selected('Starred');
      await capture();
      await tabs.getByRole('tab', { name: 'Settings' }).click();
      await page.waitForURL('https://exact.test/settings');
      await selected('Settings');
    } else if (sample === 'top-app-bar' || sample === 'top-app-bar-up') {
      const library = page.getByRole('heading', { name: 'Library', level: 1 });
      await library.waitFor();
      assert.equal(await page.getByRole('button', { name: 'Back' }).count(), 0);
      if (sample === 'top-app-bar-up') {
        await capture();
        await id('push').click();
        await page.waitForURL('https://exact.test/detail');
        await page.getByRole('heading', { name: 'Detail', level: 1 }).waitFor();
        const back = page.getByRole('button', { name: 'Back to Library' });
        await back.waitFor();
        await capture();
        await back.click();
        await page.waitForURL('https://exact.test/');
        await library.waitFor();
        assert.equal(await id('push').isVisible(), true);
        await id('push').click();
        await page.waitForURL('https://exact.test/detail');
        await page.goBack();
        await library.waitFor();
        await page.goForward();
        await back.waitFor();
        await page.goBack();
        await library.waitFor();
      }
    } else if (sample === 'disabled') {
      assert(await id('specimen').isDisabled());
      assert.equal(await id('specimen').inputValue(), 'Moby-Dick');
      assert.equal((await id('specimen').boundingBox()).width, 280);
    } else if (sample === 'filled') {
      assert.equal(await id('label').innerText(), 'Save');
      assert.equal(await id('specimen').getAttribute('data-button-style'), 'filled');
    } else if (sample === 'checked') {
      assert(await page.getByRole('checkbox', { name: 'Done' }).isChecked());
    } else if (sample === 'checkbox-unchecked') {
      assert.equal(await page.getByRole('checkbox', { name: 'Done' }).isChecked(), false);
    } else if (sample.startsWith('radio-')) {
      assert.equal(await page.getByRole('radio', { name: 'Choice' }).isChecked(), sample === 'radio-selected');
      assert.equal(await id('specimen').getAttribute('name'), 'choice');
    } else if (sample === 'segmented-buttons') {
      const group = page.getByRole('radiogroup', { name: 'Choice' });
      assert.deepEqual(await group.getByRole('radio').allTextContents(), ['One', 'Two', 'Three']);
      assert(await group.getByRole('radio', { name: 'Two' }).isChecked());
    } else if (sample.startsWith('text-field-')) {
      assert.equal(await id('specimen').inputValue(), sample === 'text-field-empty' ? '' : 'Moby-Dick');
      assert.equal(await id('specimen').getAttribute('placeholder'), 'Title');
      if (sample.endsWith('-focused')) await id('specimen').focus();
    } else if (sample.includes('icon')) {
      const btn = page.getByRole('button', { name: 'Add' });
      const image = btn.locator('img[data-symbol-source="symbol:add"]');
      await image.evaluate(el => el.decode());
      if (sample === 'icon-toggle-checked') assert.equal(await btn.getAttribute('aria-pressed'), 'true');
      if (sample.endsWith('-icon')) assert.equal(await id('label').innerText(), 'Add');
    } else {
      const btn = page.getByRole('button', { name: 'Save' });
      assert.equal(await btn.isDisabled(), sample.endsWith('-disabled'));
      const styles = { tonal: 'tinted', filled: 'filled', text: 'plain', outlined: 'bordered' };
      assert.equal(await btn.getAttribute('data-button-style'), styles[sample.split('-')[0]]);
    }
    await capture();
    assert.deepEqual(errors, []);
    return frames;
  } finally {
    await page.close();
    if (storm) await storm.close();
  }
}

try {
  for (const [sample, path] of samples) {
    if (process.argv.length > 2 && !process.argv.slice(2).includes(sample)) continue;
    try {
      // Module Fixture's original data binding only ships on native hosts.
      // Variable Type and Textflow rely on optional original WASM modules.
      // Storm is checked against its real two-server fixture instead.
      const comparable = !['module-fixture', 'variable-type', 'textflow', 'completion-storm', 'reflow'].includes(sample);
      // Rust providers outside the plan require prebuilt reference pages
      // with the original coin series and Update Lab probe answers.
      const external = ['sparkline', 'update-lab', 'carousel', 'messages-stress', 'shared-elements'].includes(sample);
      if (!external && comparable && process.env.EXACT_BUILD_REFERENCE === '1') {
        if (!reference) throw new Error('Set EXACT_REFERENCE to a dedicated test directory');
        // Keep the production Rust compiler strictly on the reference side.
        // Minimal manifests isolate the screen from unrelated app data and shells.
        const stage = resolve('build/reference-input', sample);
        mkdirSync(stage, { recursive: true });
        copyFileSync('../' + path, resolve(stage, 'app.contract'));
        if (sample === 'activity-fixture')
          copyFileSync('../apps/activity-fixture/activities.contract', resolve(stage, 'activities.contract'));
        if (['map-demo', 'large-live-list', 'canvas-gallery'].includes(sample)) {
          copyFileSync('../package.json', resolve(stage, 'package.json'));
          if (!existsSync(resolve(stage, 'node_modules')))
            symlinkSync(resolve('../node_modules'), resolve(stage, 'node_modules'), 'dir');
        }
        if (['listen-fixture', 'stream-fixture', 'large-live-list', 'canvas-gallery'].includes(sample))
          copyFileSync('../apps/' + sample + '/app.ts', resolve(stage, 'app.ts'));
        if (sample === 'canvas-gallery') copyFileSync('../apps/' + sample + '/fixtures.ts', resolve(stage, 'fixtures.ts'));
        if (['motion-gallery', 'svg-gallery', 'video-player', 'typetour', 'canvas-gallery'].includes(sample))
          cpSync('../apps/' + sample + '/assets', resolve(stage, 'assets'), { recursive: true });
        const design = '../' + path.replace(/\.contract$/, '.forma');
        if (existsSync(design)) copyFileSync(design, resolve(stage, 'app.forma'));
        // The real Forma Host roster includes an Apple-only module. The
        // original web build warns in development and refuses production.
        const { modules, hatches, packages, env } = ['forma-host', 'map-demo', 'large-live-list'].includes(sample)
          ? JSON.parse(readFileSync('../' + path.replace(/\.contract$/, '.json'), 'utf8')) : {};
        writeFileSync(resolve(stage, 'app.json'), JSON.stringify({
          name: sample, app: { name: sample, id: 'com.exact.' + sample }, modules, hatches, packages, env,
        }));
        execFileSync(process.execPath, ['host/web-js/build.mjs', stage, '--out',
          resolve(reference, sample), '--render', 'none', ...(modules ? [] : ['--production'])],
        { cwd: process.env.EXACT_REFERENCE_ROOT || '..', stdio: 'inherit' });
      }
      const build = (url = '') => execFileSync('make', ['web', 'APP=../' + path],
        { stdio: 'inherit', env: { ...process.env, MESSAGE_SOCKET: url } });
      if (sample === 'large-live-list') {
        const { serveMessages } = await import('../../apps/large-live-list/socket.mjs');
        const socket = serveMessages({ test: true });
        try {
          build(socket.url);
          await exercise('build/web', sample, 760, 'light', 'socket', socket);
        } finally {
          socket.close();
          build();
        }
      } else build();
      for (const [width, scheme] of [[390, 'light'], [1024, 'dark']]) {
        const actual = await exercise('build/web', sample, width, scheme, 'c23');
        if (reference && comparable) {
          const expected = await exercise(resolve(reference, sample), sample, width, scheme, 'reference');
          assert.equal(expected.length, actual.length);
          for (let i = 0; i < actual.length; ++i) {
            if (sample === 'canvas-gallery') compareGallery(actual[i], expected[i]);
            else assert(actual[i].equals(expected[i]), 'Screenshot differs at ' + sample + '/' + width + '-' + scheme + ' frame ' + i);
          }
          console.log(sample === 'canvas-gallery' ? 'Canvas parity' : 'Identical frames', sample, width, scheme, actual.length);
        }
      }
      console.log('PASS', path);
    } catch (error) {
      ++failures;
      console.error('FAIL', path, error);
    }
  }
} finally {
  await browser.close();
}
if (failures) process.exitCode = 1;
