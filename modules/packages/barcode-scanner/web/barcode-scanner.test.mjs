import {afterAll, beforeAll, expect, test} from 'bun:test';
import {appendFileSync, cpSync, mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {extname, join, resolve} from 'node:path';
import {prepareZXingModule, writeBarcode} from 'zxing-wasm/writer';
import {suiteBrowser} from '../../../../tools/browser/launch.mjs';
import {staticPublication, webContentType} from '../../../../web/serve/serve.mjs';
import {policyOf} from '../../../../web/tests/route-loading/publication-host.mjs';
import {webPublisher} from '../../../../web/tests/support/browser.mjs';

const cli = webPublisher(process.env.EXACT_WEB_PUBLISHER);
const engines = ['chromium', ...(process.platform === 'darwin' ? ['webkit', 'firefox'] : [])];
const zxing = resolve(import.meta.dir, '../../../../node_modules/zxing-wasm');
prepareZXingModule({overrides: {wasmBinary: readFileSync(join(zxing, 'dist/writer/zxing_writer.wasm'))}});

const manifest = {
  app: {id: 'dev.exact.scan', name: 'Scan'},
  packages: ['@exact/barcode-scanner'],
  grants: ['media.camera'],
};
const source = `use barcode-scanner, getSupportedFormats, BarcodeFormat, BarcodePoint, DetectedBarcode, ScannerRefusal from "@exact/barcode-scanner"

fn across(corner: BarcodePoint?) -> number = match corner { case some(p) => p.x, case none => -1 }

component App:
  state open = false
  state lit = false
  state kinds = 0
  state front = false
  resource known = getSupportedFormats() as shape BarcodeFormat[]
  state codes = ""
  state refused = ""
  action scan:
    open = !open
    refused = ""
  action light:
    lit = !lit
  action turn:
    front = !front
  action kind:
    kinds = kinds + 1
  action found(code: DetectedBarcode):
    codes = \`\${codes}\${code.format} \${code.rawValue} \${code.boundingBox.x} \${code.boundingBox.y} \${code.boundingBox.width} \${code.boundingBox.height} \${across(code.cornerPoints.at(0))} \${across(code.cornerPoints.at(1))}\\n\`
  action refuse(refusal: ScannerRefusal):
    refused = \`\${refusal.reason}: \${refusal.message}\`
  view:
    column gap=12:
      button "Scan" press=scan
      button "Light" press=light
      button "Kind" press=kind
      button "Turn" press=turn
      if kinds < 2:
        barcode-scanner active=open facing=(front ? "user" : "environment") torch=lit formats=(kinds == 0 ? ["qr_code"] : ["ean_13"]) detect=found unavailable=refuse width=320 height=320 padding=10 border-width=2 border-style="solid"
      if kinds >= 2:
        barcode-scanner active=open detect=found unavailable=refuse width=320 height=320
      text codes testId="codes"
      text refused testId="refused"
      for name in known key=name:
        text name testId="known"
      box height=2000
`;

let work, site, server, asked, lost, hold = 0;
beforeAll(() => {
  work = mkdtempSync(join(tmpdir(), 'exact-scanner-'));
  site = publish('app', source, manifest);
  server = Bun.serve({
    hostname: '127.0.0.1', port: 0,
    async fetch(request) {
      const path = new URL(request.url).pathname, name = path === '/' ? '/index.html' : path;
      asked.push(name);
      if (name.endsWith('/decoder.mjs')) await pause(hold);
      const file = Bun.file(join(site, name));
      if (lost && name.endsWith(lost) || !await file.exists()) return new Response('', {status: 404});
      const headers = {'content-type': webContentType(name)};
      if (extname(name) === '.html') {
        headers['content-security-policy'] = policyOf(await file.text()).replace("worker-src 'none'", "worker-src 'self'");
      }
      return new Response(file, {headers});
    },
  });
}, 60000);
afterAll(() => {
  server?.stop(true);
  rmSync(work, {recursive: true, force: true});
});

function build(name, text, settings, sdk = true) {
  const app = join(work, name), out = join(work, name + '-site');
  mkdirSync(join(app, 'node_modules'), {recursive: true});
  writeFileSync(join(app, 'app.json'), JSON.stringify(settings));
  writeFileSync(join(app, 'app.contract'), text);
  if (sdk) cpSync(zxing, join(app, 'node_modules/zxing-wasm'), {recursive: true});
  const built = Bun.spawnSync([cli, '--static-web', 'build', app, '--out', out, '--json']);
  writeFileSync(out + '.json', built.stdout);
  return {out, code: built.exitCode, text: built.stdout.toString()};
}

function publish(...app) {
  const built = build(...app);
  expect(built.code, built.text.slice(0, 1200)).toBe(0);
  return built.out;
}

const drawn = new Map();
/** A code of 8 pixels a module, or 4 for the wide ones, without a margin. */
async function code(format, text, x, y) {
  const key = format + text;
  if (!drawn.has(key)) {
    const scale = format === 'QRCode' ? 8 : 4;
    const {error, image} = await writeBarcode(text, {format, scale, addQuietZones: false});
    if (error) throw Error(error);
    drawn.set(key, Buffer.from(await image.arrayBuffer()).toString('base64'));
  }
  return {png: drawn.get(key), x, y};
}

/**
 * The camera is a canvas of 1280 by 720 pixels, so the test chooses what it sees. `faces` lists the
 * cameras of the device. A device with none of them has a webcam that does not say where it looks.
 */
function camera(settings) {
  const camera = globalThis.camera = {asks: [], light: [], tracks: [], ...settings};
  const canvas = document.createElement('canvas');
  canvas.width = 1280;
  canvas.height = 720;
  const context = canvas.getContext('2d');
  let codes = [];
  const draw = () => {
    context.fillStyle = '#fff';
    context.fillRect(0, 0, 1280, 720);
    for (const {image, x, y} of codes) context.drawImage(image, x, y);
  };
  camera.turn = () => {
    [canvas.width, canvas.height] = [canvas.height, canvas.width];
    draw();
  };
  camera.show = async next => {
    codes = await Promise.all(next.map(async ({png, x, y}) => {
      const image = new Image();
      image.src = 'data:image/png;base64,' + png;
      await image.decode();
      return {image, x, y};
    }));
    draw();
  };
  draw();
  setInterval(draw, 40);
  // WebKit can drop a property of `navigator.mediaDevices` itself.
  MediaDevices.prototype.getUserMedia = async options => {
    camera.asks.push(options.video.facingMode);
    if (camera.refuse) throw new DOMException('A name inside the browser', camera.refuse);
    const stream = canvas.captureStream(25), [track] = stream.getVideoTracks();
    const {faces = []} = camera, wanted = options.video.facingMode;
    const facingMode = faces.includes(wanted) ? wanted : faces[0];
    track.getSettings = camera.mute ? undefined : () => ({facingMode});
    camera.others = camera.tracks.filter(track => track.readyState === 'live').length;
    track.getCapabilities = () => ({torch: true});
    track.applyConstraints = async wanted => void camera.light.push(JSON.stringify(wanted));
    camera.tracks.push(track);
    return stream;
  };
  if (camera.detector) {
    globalThis.BarcodeDetector = class {
      static getSupportedFormats = async () => camera.detector.formats;
      constructor({formats}) { camera.wanted = formats; }
      async detect(video) {
        const wide = camera.reading = video.videoWidth === 1280;
        await new Promise(done => setTimeout(done, camera.detector.takes));
        return wide ? camera.detector.codes : [];
      }
    };
  } else delete globalThis.BarcodeDetector;
}

async function open(engine, settings = {}) {
  asked = [];
  const browser = await suiteBrowser(engine);
  const page = await browser.newPage({viewport: {width: 700, height: 800}});
  page.setDefaultTimeout(15000);
  const errors = [];
  page.on('pageerror', error => errors.push(String(error)));
  await page.addInitScript(camera, settings);
  await page.goto(server.url.href);
  await page.locator('exact-barcode-scanner video').waitFor();
  const press = name => page.getByRole('button', {name}).click();
  const read = async () => (await page.getByTestId('codes').textContent()).trim().split('\n').filter(Boolean);
  return {
    page, press, read, errors,
    async codes(count) {
      await page.waitForFunction(n => document.querySelector('[data-testid=codes]').textContent.split('\n').length > n, count);
      return read();
    },
    refused: text => page.waitForFunction(t => document.querySelector('[data-testid=refused]').textContent === t, text),
    show: async (...codes) => page.evaluate(next => camera.show(next), await Promise.all(codes)),
    live: () => page.evaluate(() => camera.tracks.filter(track => track.readyState === 'live').length),
    hide: hidden => page.evaluate(hidden => {
      Object.defineProperty(document, 'hidden', {configurable: true, get: () => hidden});
      document.dispatchEvent(new Event('visibilitychange'));
    }, hidden),
    until: count => page.waitForFunction(n => camera.tracks.filter(track => track.readyState === 'live').length === n, count),
  };
}

const split = `use barcode-scanner from "@exact/barcode-scanner"

routes nav:
  home "/" split Home width=360 minWidth=700:
    ticket "/ticket" Ticket
  notfound Missing
component App:
  action show:
    nav = push(nav, "/ticket")
  provide:
    show = show
  view:
    main position="relative" height=600:
      outlet
component Home:
  inject:
    show: action
  view:
    column:
      barcode-scanner formats=["qr_code"] width=320 height=320
      button "Ticket" press=show
component Ticket:
  view:
    text "A ticket"
component Missing:
  props:
    url: string
  view:
    text url
`;

const loaded = () => asked.filter(path => path.includes('/barcode-scanner/') && !path.includes('/local/'));
const pause = ms => new Promise(done => setTimeout(done, ms));

test.each(engines)('%s: the decoder reports each code once until it was gone for a second', async engine => {
  const {page, press, read, codes, show, until, live, errors} = await open(engine);
  // The view shows the middle 720 pixels, so the third code lies outside it.
  const one = code('QRCode', 'TICKET-1', 400, 100), two = code('QRCode', 'TICKET-2', 700, 400);
  await show(one, two, code('QRCode', 'OUTSIDE', 40, 300));
  await pause(300);
  expect(await page.evaluate(() => camera.asks)).toEqual([]);
  expect(loaded()).toEqual([]);
  await press('Scan');
  const found = (await codes(2)).sort();
  expect(await page.evaluate(() => camera.asks)).toEqual(['environment']);
  expect(loaded().map(path => path.split('/').pop())).toEqual(['decoder.mjs', 'zxing_reader.wasm']);
  for (const [i, [x, y]] of [[400, 100], [700, 400]].entries()) {
    const [format, text, ...numbers] = found[i].split(' ');
    expect([format, text]).toEqual(['qr_code', 'TICKET-' + (i + 1)]);
    const scale = 320 / 720, side = 168 * scale, left = 12 + (x - 280) * scale;
    for (const [j, wanted] of [left, 12 + y * scale, side, side, left, left + side].entries()) {
      expect(Math.abs(Number(numbers[j]) - wanted), found[i]).toBeLessThan(2);
    }
  }
  await show(two);
  await pause(400);
  await show(one, two);
  await pause(1500);
  expect(await read()).toHaveLength(2);
  await show(two);
  await pause(1500);
  await show(one, two);
  expect((await codes(3))[2]).toContain('TICKET-1');
  await press('Scan');
  await until(0);
  expect(await page.evaluate(() => document.querySelector('video').srcObject)).toBe(null);
  await press('Scan');
  await codes(5);
  expect(await live()).toBe(1);
  expect(errors).toEqual([]);
}, 90000);

test.each(engines)('%s: a covered page stops its camera, and the list beside a detail keeps it', async engine => {
  site = publish('split', split, manifest);
  try {
    const {page, press, until, live, errors} = await open(engine);
    for (const width of [600, 900]) {
      await page.setViewportSize({width, height: 800});
      await until(1);
      await press('Ticket');
      await page.getByText('A ticket').waitFor();
      if (width === 600) await until(0);
      else {
        await pause(300);
        expect(await live()).toBe(1);
      }
      await page.goBack();
      await until(1);
    }
    expect(errors).toEqual([]);
  } finally {
    site = join(work, 'app-site');
  }
}, 60000);

test.each(engines)('%s: the camera stops wherever nobody sees the view', async engine => {
  const {page, press, live, until, hide, errors} = await open(engine);
  await press('Scan');
  await until(1);
  const cover = on => page.evaluate(on => {
    document.querySelector('exact-barcode-scanner').parentElement.inert = on;
  }, on);
  const scroll = y => page.evaluate(y => scrollTo(0, y), y);
  for (const [away, back] of [[() => hide(true), () => hide(false)], [() => cover(true), () => cover(false)], [() => scroll(1500), () => scroll(0)]]) {
    await away();
    await until(0);
    await back();
    await until(1);
  }
  // Every start asks anew, and a stop during the question ends the stream that arrives later.
  await page.evaluate(() => {
    const ask = MediaDevices.prototype.getUserMedia;
    MediaDevices.prototype.getUserMedia = async options => {
      await new Promise(done => { camera.answer = done; });
      return ask(options);
    };
  });
  await press('Scan');
  await until(0);
  await press('Scan');
  await page.waitForFunction(() => camera.answer);
  await press('Scan');
  const before = await page.evaluate(() => { camera.answer(); return camera.tracks.length; });
  await page.waitForFunction(n => camera.tracks.length > n, before);
  await until(0);
  expect(await live()).toBe(0);
  expect(errors).toEqual([]);
}, 60000);

test.each(engines)('%s: the view switches the camera and shows the front one as a mirror', async engine => {
  const {page, press, codes, read, show, until, live, errors} = await open(engine, {faces: ['environment', 'user']});
  // Only the left half of the view shows the code, and its mirror is in the right half.
  const one = code('QRCode', 'TICKET-1', 300, 100);
  const scale = 320 / 720, side = 168 * scale, left = 12 + 20 * scale, right = 12 + 320 - 20 * scale - side;
  const near = (found, x) => {
    const numbers = found.split(' ').slice(2).map(Number);
    for (const [i, wanted] of [x, 12 + 100 * scale, side, side, x, x + side].entries()) {
      expect(Math.abs(numbers[i] - wanted), found).toBeLessThan(2);
    }
  };
  const mirrored = () => page.evaluate(() => getComputedStyle(document.querySelector('video')).transform);
  await show(one);
  await press('Scan');
  near((await codes(1))[0], left);
  expect(await mirrored()).toBe('none');
  await page.evaluate(() => { globalThis.video = document.querySelector('video'); });
  await press('Turn');
  near((await codes(2))[1], right);
  expect(await mirrored()).toBe('matrix(-1, 0, 0, 1, 0, 0)');
  await press('Turn');
  near((await codes(3))[2], left);
  expect(await mirrored()).toBe('none');
  expect(await page.evaluate(() => [camera.asks, camera.others, video === document.querySelector('video')]))
    .toEqual([['environment', 'user', 'environment'], 0, true]);
  expect(await live()).toBe(1);
  // A camera that is off stays off, and the next start asks for the new one.
  await press('Scan');
  await until(0);
  await press('Turn');
  await pause(300);
  expect(await live()).toBe(0);
  await press('Scan');
  near((await codes(4))[3], right);
  expect(await read()).toHaveLength(4);
  expect(errors).toEqual([]);
}, 90000);

test('a device with one camera uses it, and only a camera that can face the person is a mirror', async () => {
  for (const [faces, mirrors] of [[['environment'], [false, false]], [['user'], [false, true]], [[], [false, true]]]) {
    const {page, press, codes, show} = await open('chromium', {faces});
    await show(code('QRCode', 'TICKET-1', 300, 100));
    await press('Scan');
    for (const [i, mirror] of mirrors.entries()) {
      if (i) await press('Turn');
      await codes(i + 1);
      expect(await page.evaluate(() => document.querySelector('video').style.transform !== ''), `${faces} ${i}`).toBe(mirror);
    }
    expect(await page.evaluate(() => camera.asks)).toEqual(['environment', 'user']);
  }
}, 60000);

test('a mirror goes with its camera, and only an outline of four corners is turned', async () => {
  const detector = {takes: 0, formats: ['qr_code', 'ean_13'], codes: [
    {rawValue: 'A', format: 'qr_code', cornerPoints: [{x: 540, y: 310}, {x: 740, y: 310}, {x: 640, y: 410}]},
  ]};
  const {page, press, codes, refused} = await open('chromium', {detector, mute: true});
  const mirrored = () => page.evaluate(() => document.querySelector('video').style.transform);
  await press('Turn');
  await press('Scan');
  const [x, , , , first, second] = (await codes(1))[0].split(' ').slice(2).map(Number);
  expect(first).toBeGreaterThan(second);
  expect(second).toBeCloseTo(x);
  expect(await mirrored()).toBe('scaleX(-1)');
  await page.evaluate(() => { camera.refuse = 'NotReadableError'; });
  await press('Turn');
  await refused('failed: The camera did not start. Another app may be using it.');
  expect(await mirrored()).toBe('');
}, 60000);

const texts = {
  aztec: ['Aztec', 'Aztec 1'], codabar: ['Codabar', 'A12345B'], code_39: ['Code39', 'EXACT 39'],
  code_93: ['Code93', 'EXACT 93'], code_128: ['Code128', 'Exact-128'], data_matrix: ['DataMatrix', 'Matrix'],
  ean_8: ['EAN8', '96385074'], ean_13: ['EAN13', '4006381333931'], itf: ['ITF', '00012345678905'],
  pdf417: ['PDF417', 'PDF text'], qr_code: ['QRCode', 'QR text'], upc_a: ['UPCA', '036000291452'], upc_e: ['UPCE', '01234565'],
};

test.each(engines)('%s: the decoder names every format and gives its printed text', async engine => {
  const {page, press, codes, show, read} = await open(engine);
  await page.getByTestId('known').first().waitFor();
  expect((await page.getByTestId('known').allTextContents()).sort()).toEqual(Object.keys(texts).sort());
  expect(await page.evaluate(() => camera.asks)).toEqual([]);
  await show(code('UPCA', '036000291452', 400, 300), code('QRCode', 'NOT ASKED FOR', 560, 80));
  // The formats change while the first picture waits for its decoder.
  hold = 1000;
  await press('Scan');
  while (!loaded().length) await pause(20);
  hold = 0;
  await press('Kind');
  // A code that is also UPC-A keeps the name the app asked for.
  expect((await codes(1))[0]).toStartWith('ean_13 0036000291452 ');
  expect(await read()).toHaveLength(1);
  await show();
  await press('Kind');
  let count = 1;
  for (const [format, [name, text]] of Object.entries(texts)) {
    await show(code(name, text, 400, 260));
    expect((await codes(++count)).at(-1)).toStartWith(`${format} ${text} `);
  }
}, 90000);

test('a detector of the browser that knows the formats needs no decoder', async () => {
  // In view whichever way the phone is held.
  const cornerPoints = [{x: 540, y: 310}, {x: 740, y: 310}, {x: 740, y: 410}, {x: 540, y: 410}];
  const detector = {takes: 0, formats: ['qr_code', 'ean_13'], codes: [{rawValue: '0036000291452', format: 'ean_13', cornerPoints}, {rawValue: 'A', format: 'qr_code', cornerPoints}]};
  const {page, press, read, codes, show} = await open('chromium', {detector});
  await press('Scan');
  expect((await codes(1))[0]).toStartWith('qr_code A ');
  // On a slow device a code stays in the picture although each reading takes longer than its absence may.
  await page.evaluate(() => { camera.detector.takes = 1200; });
  await pause(4000);
  expect(await read()).toHaveLength(1);
  await page.evaluate(() => { camera.detector.takes = 0; });
  await press('Kind');
  expect((await codes(2))[1]).toStartWith('ean_13 0036000291452 ');
  expect(await page.evaluate(() => camera.wanted)).toEqual(['ean_13']);
  expect(loaded()).toEqual([]);
  // The phone turns while a picture is read: its corners say nothing about the new picture.
  await press('Scan');
  await page.waitForFunction(() => !document.querySelector('video').srcObject);
  await page.evaluate(() => { camera.detector.takes = 1000; camera.reading = false; });
  await press('Scan');
  await page.waitForFunction(() => camera.reading);
  await page.evaluate(() => camera.turn());
  await page.waitForFunction(() => document.querySelector('video').videoWidth === 720);
  await pause(1500);
  expect(await read()).toHaveLength(2);
  await page.evaluate(() => { camera.turn(); camera.detector.takes = 0; });
  await codes(3);
  // The next view asks for formats that this detector does not know.
  await show(code('Codabar', 'A12345B', 400, 260));
  await press('Kind');
  expect((await codes(4))[3]).toStartWith('codabar A12345B ');
}, 60000);

test.each(engines)('%s: a camera that was refused waits for the app to try again', async engine => {
  const {page, press, refused, until, hide, errors} = await open(engine, {refuse: 'NotAllowedError'});
  const asks = () => page.evaluate(() => camera.asks);
  const denied = 'denied: Allow the camera for this page in the browser to scan a code.';
  const leave = async () => {
    await hide(true);
    await hide(false);
    await page.evaluate(() => scrollTo(0, 1500));
    await pause(300);
    await page.evaluate(() => scrollTo(0, 0));
    await pause(300);
  };
  await press('Scan');
  await refused(denied);
  await leave();
  expect(await asks()).toEqual(['environment']);
  // Another camera is a new question, and so is a new start.
  await press('Turn');
  await page.waitForFunction(() => camera.asks.length === 2);
  await leave();
  expect(await asks()).toEqual(['environment', 'user']);
  await page.evaluate(() => { camera.refuse = null; });
  await press('Scan');
  await press('Scan');
  await until(1);
  await hide(true);
  await until(0);
  await hide(false);
  await until(1);
  expect(await asks()).toEqual(['environment', 'user', 'user', 'user']);
  // A start while the tab is hidden waits for the tab.
  await page.evaluate(() => { camera.refuse = 'NotAllowedError'; });
  await press('Turn');
  await refused(denied);
  await page.evaluate(() => { camera.refuse = null; });
  await press('Scan');
  await hide(true);
  await press('Scan');
  await pause(300);
  expect(await asks()).toHaveLength(5);
  await hide(false);
  await until(1);
  expect(errors).toEqual([]);
}, 60000);

test('a camera that cannot run gives a reason and a sentence to show', async () => {
  const {page, press, refused, until, show, codes} = await open('chromium', {refuse: 'NotAllowedError'});
  await press('Scan');
  await refused('denied: Allow the camera for this page in the browser to scan a code.');
  for (const [name, text] of [['NotFoundError', 'missing: This device has no camera.'],
    ['NotReadableError', 'failed: The camera did not start. Another app may be using it.']]) {
    await page.evaluate(name => { camera.refuse = name; }, name);
    await press('Scan');
    await press('Scan');
    await refused(text);
  }
  await page.evaluate(() => { camera.refuse = null; });
  await press('Light');
  await press('Scan');
  await press('Scan');
  await until(1);
  const lit = '{"advanced":[{"torch":true}]}';
  await page.waitForFunction(() => camera.light.length === 1);
  await press('Light');
  await page.waitForFunction(() => camera.light.length === 2);
  // The torch does not choose a camera again.
  expect(await page.evaluate(() => camera.light)).toEqual([lit, lit.replace('true', 'false')]);
  await show(code('QRCode', 'TICKET-1', 400, 100));
  await codes(1);
  await page.evaluate(() => camera.tracks.at(-1).dispatchEvent(new Event('ended')));
  await refused('failed: The camera stopped.');
  await until(0);
  await page.waitForFunction(() => !document.querySelector('video').srcObject);
  await pause(500);
  expect(page.workers()).toHaveLength(0);
  // The worker fails before the first picture, then while one waits, and then for want of its second file.
  await page.evaluate(() => {
    const copy = createImageBitmap;
    globalThis.createImageBitmap = async video => {
      await new Promise(done => setTimeout(done, camera.copying));
      return copy(video);
    };
  });
  for (const [file, holds, copying] of [['decoder.mjs', 0, 1000], ['decoder.mjs', 1000, 0], ['zxing_reader.wasm', 0, 0]]) {
    lost = file;
    hold = holds;
    await page.evaluate(copying => { camera.copying = copying; }, copying);
    await press('Scan');
    await until(0);
    await page.waitForFunction(() => document.querySelector('[data-testid=refused]').textContent === '');
    await press('Scan');
    await refused('failed: The code reader did not load.');
  }
  lost = null;
  hold = 0;
}, 60000);

/** A film of one frame, which the fake camera of Chromium plays again and again. */
async function film(...codes) {
  const light = Buffer.alloc(1280 * 720, 235);
  for (const [text, left, top] of codes) {
    const {symbol} = await writeBarcode(text, {format: 'QRCode', addQuietZones: false});
    for (let y = 0; y < symbol.height * 8; y++) {
      for (let x = 0; x < symbol.width * 8; x++) {
        const module = symbol.data[(y >> 3) * symbol.width + (x >> 3)];
        light[(top + y) * 1280 + left + x] = module ? 235 : 16;
      }
    }
  }
  const file = join(work, 'film.y4m');
  const colour = Buffer.alloc(1280 * 720 / 2, 128);
  writeFileSync(file, Buffer.concat([Buffer.from('YUV4MPEG2 W1280 H720 F10:1 Ip A1:1 C420jpeg\nFRAME\n'), light, colour]));
  return file;
}

test('Chromium reads the film of its own camera, and an insecure page says what to do', async () => {
  asked = [];
  const file = await film(['TICKET-1', 400, 100], ['TICKET-2', 700, 400]);
  const browser = await suiteBrowser('chromium', {args: ['--use-fake-device-for-media-stream', '--use-fake-ui-for-media-stream',
    '--use-file-for-fake-video-capture=' + file, '--host-resolver-rules=MAP scan.example 127.0.0.1']});
  const page = await browser.newPage();
  const codes = page.getByTestId('codes');
  const scan = async () => {
    await page.goto(server.url.href);
    await page.getByRole('button', {name: 'Scan'}).click();
    await page.waitForFunction(() => document.querySelector('[data-testid=codes]').textContent.split('\n').length === 3);
    expect(await codes.textContent()).toContain('TICKET-1');
    expect(await codes.textContent()).toContain('TICKET-2');
  };
  await scan();
  // On some systems Chromium brings a detector.
  const builtin = await page.evaluate(() => typeof BarcodeDetector === 'function');
  expect(loaded().length > 0).toBe(!builtin);
  await page.addInitScript(() => { delete globalThis.BarcodeDetector; });
  await scan();
  expect(loaded().length).toBeGreaterThan(0);
  // A page with a resource does not start over plain HTTP.
  const plain = source.replace(/ {2}resource known.*\n/, '').replace(/ {6}for name in known[^]*?testId="known"\n/, '');
  site = publish('plain', plain, manifest);
  try {
    await page.goto(`http://scan.example:${server.port}/`);
    await page.getByRole('button', {name: 'Scan'}).click();
    await page.waitForFunction(() => document.querySelector('[data-testid=refused]').textContent === 'failed: Open this page over HTTPS to scan a code.');
  } finally {
    site = join(work, 'app-site');
  }
}, 60000);

test('an app that only lists the formats needs no camera, grant or decoder', async () => {
  const listed = publish('listed', `use getSupportedFormats, BarcodeFormat from "@exact/barcode-scanner"
component App:
  resource known = getSupportedFormats() as shape BarcodeFormat[]
  view:
    text \`\${known.length} formats\` testId="count"
`, {...manifest, grants: undefined}, false);
  const files = [...new Bun.Glob('**/*').scanSync(listed)];
  expect(files.filter(file => /decoder|wasm/.test(file))).toEqual([]);
  site = listed;
  try {
    const browser = await suiteBrowser('chromium');
    const page = await browser.newPage();
    asked = [];
    await page.goto(server.url.href);
    await page.getByText('13 formats').waitFor();
  } finally {
    site = join(work, 'app-site');
  }
}, 60000);

test('a site that opens offline can leave the decoder for its first use', async () => {
  const settings = {...manifest, host: {web: {offline: {except: ['@exact/barcode-scanner']}}}};
  const one = publish('offline', source, settings), sdk = join(work, 'offline-next/node_modules/zxing-wasm');
  // Another release of the decoder: an empty custom section changes the bytes and so the address.
  cpSync(zxing, sdk, {recursive: true});
  appendFileSync(join(sdk, 'dist/reader/zxing_reader.wasm'), Buffer.from([0, 2, 1, 0x78]));
  const two = publish('offline-next', source, settings, false);
  const list = out => JSON.parse(/,later=(\[.*?\]);/.exec(readFileSync(join(out, 'exact-offline.js'), 'utf8'))[1]);
  const later = [one, two].map(list);
  for (const paths of later) expect(paths.map(path => path.split('/').pop())).toEqual(['decoder.mjs', 'zxing_reader.wasm']);
  expect(later[0].filter(path => later[1].includes(path))).toEqual([]);
  const larger = publish('offline-file', source, {...manifest,
    host: {web: {offline: {except: ['@exact/barcode-scanner/zxing_reader.wasm']}}}});
  expect(list(larger)).toEqual(later[0].filter(path => path.endsWith('.wasm')));

  // The site cannot open without the script that a package starts with, or one that it imports.
  const reminds = `use setAppBadge, scheduleLocal from "@exact/notifications"
component App:
  action remind:
    setAppBadge(count=1)
    scheduleLocal(id="due", title="Due", body="Today")
  view:
    button "Remind" press=remind
`;
  for (const [name, why] of [
    ['@exact/notifications/both.mjs', 'without @exact/notifications/both.mjs, a script that its module starts with'],
    ['@exact/notifications/badge.mjs', 'without @exact/notifications/badge.mjs, a script that its module starts with'],
    ['@exact/barcode-scanner', 'publishes no such file or folder'],
  ]) {
    const refused = build('entry', reminds, {...settings, packages: ['@exact/notifications'], grants: ['notifications.deliver'],
      host: {web: {offline: {except: [name]}}}}, false);
    expect([refused.code, refused.text]).toEqual([1, expect.stringContaining(why)]);
  }

  const before = site;
  site = one;
  try {
    const {page, press, refused, show, codes} = await open('chromium');
    const stored = name => page.evaluate(async name =>
      (await (await caches.open('exact-offline')).keys()).some(({url}) => new URL(url).pathname.endsWith(name)), name);
    await page.evaluate(() => navigator.serviceWorker.ready);
    expect([loaded(), await stored('/index.html'), await stored('/decoder.mjs')]).toEqual([[], true, false]);

    const code1 = code('QRCode', 'TICKET-1', 400, 100);
    await page.context().setOffline(true);
    await page.reload();
    await press('Scan');
    await refused('failed: The code reader did not load.');
    await page.context().setOffline(false);
    await page.reload();
    await press('Scan');
    await show(code1);
    await codes(1);
    expect(loaded().map(path => path.slice(1))).toEqual(later[0]);
    while (!await stored('/decoder.mjs') || !await stored('/zxing_reader.wasm')) await pause(50);

    await page.context().setOffline(true);
    await page.reload();
    await press('Scan');
    await show(code1);
    expect((await codes(1))[0]).toStartWith('qr_code TICKET-1 ');
  } finally {
    site = before;
  }
}, 60000);

test('the build asks for the decoder and records a policy that admits its worker', async () => {
  const missing = build('bare', source, manifest, false);
  expect(missing.code).not.toBe(0);
  expect(missing.text).toContain('npm install zxing-wasm@3');
  // The folder above the app has the package, which another checkout of the app may lack.
  cpSync(zxing, join(work, 'above/node_modules/zxing-wasm'), {recursive: true});
  const above = build('above/app', source, manifest, false);
  expect(above.code).not.toBe(0);
  expect(above.text).toContain('is outside the app');
  const reader = publish('reader', source.replace('text refused', 'text refused markup="markdown"'), {...manifest, web_live_markdown: true});
  const {found} = await staticPublication(reader)('/');
  expect(found.policy).toContain("; worker-src 'self';");
}, 60000);
