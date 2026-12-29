/** `placeholder` and `fadeDuration` on an `image`, as each browser paints them. */
import { afterAll, beforeAll, expect, test } from 'bun:test';
import { mkdirSync, mkdtempSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { suiteBrowser } from '../../tools/browser/launch.mjs';
import { until, webPublisher } from './support/browser.mjs';

const engine = process.env.EXACT_WINDOW_BROWSER ?? 'chromium';
const RED = [255, 0, 0], GREEN = [0, 128, 0], BLUE = [0, 0, 255], NAVY = [0, 0, 128], WHITE = [255, 255, 255];
const pair = (left, right, size = 1) => `<svg xmlns="http://www.w3.org/2000/svg" width="${4 * size}" height="${2 * size}" viewBox="0 0 4 2" shape-rendering="crispEdges">${left ? `<path fill="rgb(${left})" d="M0 0h2v2H0z"/>` : ''}<path fill="rgb(${right})" d="M2 0h2v2H2z"/></svg>`;
const pictures = {
  '/small': pair(RED, GREEN),
  '/late': '<svg xmlns="http://www.w3.org/2000/svg" width="4" height="2" shape-rendering="crispEdges"><path fill="rgb(0,128,0)" d="M0 0h3v2H0z"/><path fill="red" d="M3 0h1v2H3z"/></svg>',
  '/photo': pair(BLUE, NAVY, 100),
  '/other': pair(NAVY, BLUE, 100),
  '/clear': pair(null, NAVY, 100),
};
const app = more => `component App:
  state photo = "/photos/photo"
  state shown = true
  state loads = 0
  state errors = 0
  state time = 0
  action slow:
    time = 100000
  action loaded:
    loads = loads + 1
  action failed(message: string):
    errors = errors + 1
  action other:
    photo = "/photos/other"
  action broken:
    photo = "/photos/broken"
  action clear:
    photo = "/photos/clear"
  action toggle:
    shown = !shown
  view:
    column background-color="white":
      if shown:
        image photo width=100 height=100 alt="Photo" testId="photo" load=loaded error=failed ${more}
      text \`\${loads} loads, \${errors} errors\` testId="counts"
      button "Other" press=other testId="other"
      button "Broken" press=broken testId="broken"
      button "Clear" press=clear testId="clear"
      button "Toggle" press=toggle testId="toggle"
      button "Slow" press=slow testId="slow"
`;
const STAND_IN = 'placeholder="/photos/small"';
const LONG = 'fadeDuration=100000';
let work, browser;
beforeAll(async () => {
  work = mkdtempSync(join(tmpdir(), 'image-fade-'));
  browser = await suiteBrowser(engine);
}, 120000);
afterAll(async () => {
  await browser?.close();
  if (work) rmSync(work, { recursive: true, force: true });
});

/** Opens the app with a server that holds each picture until `reply` names it. */
async function open(more, run, { reduced = false, contract = app(more), holds = true, prepare } = {}) {
  const dir = mkdtempSync(join(work, 'app-')), source = join(dir, 'app');
  mkdirSync(source);
  writeFileSync(join(source, 'app.contract'), contract);
  writeFileSync(join(source, 'app.json'), '{"app":{"name":"Fade","id":"org.example.fade"}}');
  const site = join(dir, 'out');
  const build = Bun.spawnSync([webPublisher(process.env.EXACT_BIN), '--static-web', 'build', source, '--out', site]);
  if (build.exitCode !== 0) throw new Error(build.stdout.toString() + build.stderr.toString());
  const held = new Map(), asked = [];
  // A browser that a test intercepts requests in keeps no pictures, so this is a server.
  const server = Bun.serve({ hostname: '127.0.0.1', port: 0, fetch(request) {
    const { pathname } = new URL(request.url);
    if (!pathname.startsWith('/photos')) return new Response(Bun.file(join(site, pathname === '/' ? 'index.html' : pathname)));
    const name = pathname.slice('/photos'.length);
    asked.push(name);
    if (!holds) return new Response(pictures['/small'], { headers: { 'content-type': 'image/svg+xml' } });
    return new Promise(answer => held.set(name, answer));
  } });
  const page = await browser.newPage();
  page.setDefaultTimeout(5000);
  await page.emulateMedia({ reducedMotion: reduced ? 'reduce' : 'no-preference' });
  const errors = [];
  page.on('pageerror', error => errors.push(error.message));
  if (prepare) await page.addInitScript(prepare);
  // The page counts as loaded only after its pictures.
  await page.goto(server.url.href, { waitUntil: 'domcontentloaded' });
  const box = page.getByTestId('photo');
  /** A browser may ask again for a picture that it must not store, so the script may not depend on a second reply. */
  const reply = async (name, cache = 'no-store') => {
    await until(() => held.has(name), `request for ${name}`);
    held.get(name)(new Response(pictures[name], { status: pictures[name] ? 200 : 404, headers: { 'content-type': 'image/svg+xml', 'cache-control': cache } }));
    held.delete(name);
  };
  /** The colours of the image at these points, a quarter and three quarters across unless told otherwise. */
  const colours = async (across = [25, 75], down = 50) => {
    const png = (await box.screenshot({ animations: 'allow' })).toString('base64');
    return page.evaluate(async ({ source, across, down }) => {
      const shot = new Image();
      shot.src = `data:image/png;base64,${source}`;
      await shot.decode();
      const canvas = document.createElement('canvas');
      [canvas.width, canvas.height] = [shot.width, shot.height];
      const pen = canvas.getContext('2d');
      pen.drawImage(shot, 0, 0);
      return across.map(x => [...pen.getImageData(x, down, 1, 1).data].slice(0, 3));
    }, { source: png, across, down });
  };
  /** Waits until the image has these colours, each part within 2 of the wanted one. */
  const paints = async wanted => {
    let seen;
    for (let tries = 0; tries < 40; tries++) {
      seen = await colours();
      if (seen.flat().every((value, i) => Math.abs(value - wanted.flat()[i]) <= 2)) return;
    }
    expect(seen).toEqual(wanted);
  };
  const counts = () => page.getByTestId('counts').textContent();
  /** Waits for the fade and stops it in the middle. */
  const half = () => until(() => box.evaluate(node => {
    const fade = node.getAnimations().find(a => a.playState === 'running');
    if (!fade) return false;
    fade.pause();
    fade.currentTime = 50000;
    return true;
  }), 'fade');
  const press = name => page.getByTestId(name).click();
  try { await run({ page, box, reply, colours, paints, counts, half, press, asked }); }
  finally {
    await page.close();
    for (const answer of held.values()) answer(new Response());
    await server.stop(true);
  }
  expect(errors).toEqual([]);
}

test('the stand-in comes first, and the picture takes its place', () => open(STAND_IN, async at => {
  await at.reply('/small');
  await at.paints([RED, GREEN]);
  expect(await at.counts()).toBe('0 loads, 0 errors');
  await at.reply('/photo');
  await at.paints([BLUE, NAVY]);
  expect(await at.counts()).toBe('1 loads, 0 errors');
  // The element is as it was.
  expect(await at.box.evaluate(node => node.getAnimations().length)).toBe(0);
  expect(await at.box.evaluate(node => getComputedStyle(node).backgroundImage)).toBe('none');
  expect(at.asked.toSorted()).toEqual(['/photo', '/small']);
}), 20000);

test('the stand-in has the box, the fit and the padding of the picture', () => open(`${STAND_IN} object-fit="contain" padding-left=20 background-color="navy"`, async at => {
  // A picture twice as wide as high leaves room above it, and none of it is on the padding.
  const wanted = (left, right) => [[NAVY, NAVY], [left, right], [NAVY, right]];
  const rows = async () => [await at.colours([25, 75], 10), await at.colours([25, 75]), await at.colours([10, 90])];
  await at.reply('/small');
  await at.paints([RED, GREEN]);
  expect(await rows()).toEqual(wanted(RED, GREEN));
  await at.reply('/photo');
  await at.paints([BLUE, NAVY]);
  expect(await rows()).toEqual(wanted(BLUE, NAVY));
}), 20000);

test('the picture fades in over the stand-in', () => open(`${STAND_IN} ${LONG} object-fit="fill"`, async at => {
  await at.reply('/small');
  await at.paints([RED, GREEN]);
  await Bun.sleep(60);
  await at.reply('/photo');
  if (engine === 'firefox') return at.paints([BLUE, NAVY]);
  await at.half();
  // Each part is half of the one and half of the other, so the image never lets the page through.
  await at.paints([[128, 0, 128], [0, 64, 64]]);
  await at.box.evaluate(node => node.getAnimations().forEach(a => a.effect.getTiming().duration === 100000 && a.finish()));
  await at.paints([BLUE, NAVY]);
  expect(await at.box.evaluate(node => node.getAnimations().length)).toBe(0);
  expect(at.asked.toSorted()).toEqual(['/photo', '/small']);
}), 20000);

test('another source ends the fade of the last one', () => open(`${STAND_IN} ${LONG} object-fit="fill"`, async at => {
  await at.reply('/small', 'max-age=60');
  await at.paints([RED, GREEN]);
  await Bun.sleep(60);
  await at.reply('/photo');
  if (engine !== 'firefox') await at.half();
  await at.press('other');
  await until(() => at.asked.includes('/other'), 'request for the other picture');
  await at.paints([RED, GREEN]);
  await Bun.sleep(60);
  await at.reply('/other');
  if (engine === 'firefox') return at.paints([NAVY, BLUE]);
  await at.half();
  await at.paints([[128, 0, 64], [0, 64, 128]]);
}), 20000);

test('a picture without a stand-in fades in too', () => open(`${LONG} object-fit="fill"`, async at => {
  await at.paints([WHITE, WHITE]);
  await Bun.sleep(60);
  await at.reply('/photo');
  await at.half();
  await at.paints([[127, 127, 255], [127, 127, 191]]);
  expect(at.asked).toEqual(['/photo']);
}), 20000);

test('a picture in memory has no stand-in and no fade', () => open(`${STAND_IN} ${LONG} object-fit="fill"`, async at => {
  await at.reply('/small', 'max-age=60');
  await at.reply('/photo', 'max-age=60');
  await until(async () => await at.counts() === '1 loads, 0 errors', 'load');
  await at.press('toggle');
  await at.box.waitFor({ state: 'detached' });
  await at.press('toggle');
  await at.box.waitFor();
  expect(await at.box.evaluate(node => node.getAnimations().length)).toBe(0);
  expect(await at.colours()).toEqual([BLUE, NAVY]);
  expect(at.asked.toSorted()).toEqual(['/photo', '/small']);
}), 20000);

test('a picture that arrives within 50 ms has no fade', () => open(`${LONG} object-fit="fill"`, async at => {
  const animations = () => at.box.evaluate(node => node.getAnimations().length);
  // The page's clock moves only here, so a slow machine cannot make the picture late.
  const passes = ms => at.page.evaluate(ms => window.passes(ms), ms);
  await until(animations, 'wait for the picture');
  await passes(49);
  await at.reply('/photo');
  await at.paints([BLUE, NAVY]);
  expect(await animations()).toBe(0);
  expect(at.asked).toEqual(['/photo']);
  // One millisecond more, and the next picture fades.
  await at.press('other');
  await until(animations, 'wait for the other picture');
  await passes(50);
  await at.reply('/other');
  await at.half();
  await at.paints([[127, 127, 191], [127, 127, 255]]);
}, { prepare: () => {
  let time = 0;
  performance.now = () => time;
  window.passes = ms => { time += ms; };
} }), 20000);

test('Reduce Motion shows the picture without the fade', () => open(`${STAND_IN} ${LONG} object-fit="fill"`, async at => {
  await at.reply('/small');
  await at.paints([RED, GREEN]);
  await Bun.sleep(60);
  await at.reply('/photo');
  await at.paints([BLUE, NAVY]);
}, { reduced: true }), 20000);

test('a source that fails keeps the stand-in and reports it once', () => open(`${STAND_IN} fadeDuration=250 object-fit="fill"`, async at => {
  await at.reply('/small', 'max-age=60');
  await at.reply('/photo');
  await at.paints([BLUE, NAVY]);
  await at.press('broken');
  await at.reply('/broken');
  await until(async () => await at.counts() === '1 loads, 1 errors', 'error');
  await at.paints([RED, GREEN]);
  await at.press('other');
  await at.reply('/other');
  await at.paints([NAVY, BLUE]);
  expect(await at.counts()).toBe('2 loads, 1 errors');
}), 20000);

test('without a stand-in, a source that fails leaves the image to the browser', () => open(`${LONG} object-fit="fill"`, async at => {
  const look = () => at.box.evaluate(node => [node.getAnimations().length, getComputedStyle(node).objectPosition, getComputedStyle(node).backgroundImage]);
  await at.press('broken');
  await at.reply('/broken');
  await until(async () => await at.counts() === '0 loads, 1 errors', 'error');
  expect(await look()).toEqual([0, '50% 50%', 'none']);
  // A stand-in that is set after the failure still shows.
  await at.box.evaluate(node => { node.dataset.exactImagePlaceholder = '/photos/small'; });
  await at.reply('/small');
  await at.paints([RED, GREEN]);
}), 20000);

for (const [fit, above, end] of [['contain', WHITE, RED], ['cover', null, GREEN], ['none', WHITE, RED]]) {
  test(`the stand-in keeps its place with ${fit} after a failure`, () => open(`${STAND_IN} object-fit="${fit}"`, async at => {
    const shows = async (left, right) => {
      await at.paints([left, right]);
      expect(await at.colours([25, 75], 10)).toEqual(above ? [above, above] : [left, right]);
    };
    await at.reply('/small');
    await shows(RED, GREEN);
    await at.press('broken');
    await at.reply('/broken');
    await until(async () => await at.counts() === '0 loads, 1 errors', 'error');
    await shows(RED, GREEN);
    // So does one that is set after the failure. A copy in its own size would be red right of the middle.
    await at.box.evaluate(node => { node.dataset.exactImagePlaceholder = '/photos/late'; });
    await at.reply('/late');
    await at.paints([GREEN, end]);
    expect(await at.colours([51])).toEqual([GREEN]);
  }), 20000);
}

test('a fade that is set while the image waits counts', () => open(`${STAND_IN} fadeDuration=time object-fit="fill"`, async at => {
  await at.reply('/small');
  await at.press('slow');
  await at.paints([RED, GREEN]);
  await Bun.sleep(60);
  await at.reply('/photo');
  if (engine === 'firefox') return at.paints([BLUE, NAVY]);
  await at.half();
  await at.paints([[128, 0, 128], [0, 64, 64]]);
}), 20000);

test('an image that changes its source while it waits shows only the new picture', () => open(`${STAND_IN} fadeDuration=250 object-fit="fill"`, async at => {
  await at.press('other');
  await at.reply('/other');
  await at.paints([NAVY, BLUE]);
  await at.reply('/small');
  await Bun.sleep(400);
  expect(await at.colours()).toEqual([NAVY, BLUE]);
}), 20000);

test('nothing of the stand-in stays behind a clear picture', () => open(`${STAND_IN} object-fit="fill"`, async at => {
  await at.reply('/small');
  await at.press('clear');
  await at.paints([RED, GREEN]);
  await at.reply('/clear');
  await at.paints([WHITE, NAVY]);
}), 20000);

test('a row far from the screen asks for neither picture', () => open('', async at => {
  await until(() => at.asked.includes('/photo-0'), 'first row');
  await Bun.sleep(300);
  expect(at.asked.filter(name => name.endsWith('-199'))).toEqual([]);
  await at.page.getByTestId('row-199').scrollIntoViewIfNeeded();
  await until(() => at.asked.includes('/photo-199'), 'last row');
}, { holds: false, contract: `component App:
  view:
    column:
      for i in range(200) key=i:
        image \`/photos/photo-\${i}\` placeholder=\`/photos/small-\${i}\` fadeDuration=250 width=100 height=100 alt="" testId=\`row-\${i}\`
` }), 20000);
