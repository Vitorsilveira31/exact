import { afterAll, beforeAll, expect, test } from 'bun:test';
import { mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, join } from 'node:path';
import { suiteBrowser } from '../../tools/browser/launch.mjs';
import { staticPublication } from '../serve/static-publication.mjs';
import { webContentType } from '../serve/serve.mjs';
import { webPublisher } from './support/browser.mjs';

const cli = webPublisher(process.env.EXACT_WEB_PUBLISHER);
let browser, work;

beforeAll(async () => {
  browser = await suiteBrowser();
  work = mkdtempSync(join(tmpdir(), 'exact-page-facts-'));
});
afterAll(async () => {
  await browser?.close();
  if (work) rmSync(work, { recursive: true, force: true });
});

function publish(name, files, flags = []) {
  const app = join(work, name), out = app + '-out';
  for (const [path, text] of Object.entries(files)) {
    mkdirSync(dirname(join(app, path)), { recursive: true });
    writeFileSync(join(app, path), text);
  }
  const result = Bun.spawnSync([cli, '--static-web', 'build', app, '--out', out, '--json', ...flags]);
  expect(result.exitCode, result.stdout.toString() + result.stderr.toString()).toBe(0);
  writeFileSync(out + '.json', result.stdout);
  const serve = staticPublication(out);
  const server = Bun.serve({ hostname: '127.0.0.1', port: 0, async fetch(request) {
    const { found, status } = await serve(new URL(request.url).pathname);
    if (!found) return new Response(null, { status });
    return new Response(found.body, { status, headers: { 'content-type': webContentType(found.route) } });
  } });
  return { server, html: readFileSync(join(out, 'index.html'), 'utf8') };
}

const manifest = extra => JSON.stringify({ name: 'Facts', app: { id: 'dev.exact.facts', name: 'Facts' }, ...extra });
const VIEWPORT = `type Seen = { scale: number, offsetTop: number, offsetLeft: number, height: number, width: number }
type Facts = { anyPointer: string[], anyHover: string, hover: string, visualViewport: Seen }
component App:
  resource view = exactViewport() as shape Facts
  view:
    column:
      text view.anyPointer.join(",") testId="pointers"
      text (view.anyPointer.includes("coarse") ? "44" : "28") testId="size"
      text \`\${view.anyHover} \${view.hover}\` testId="hover"
      text \`\${view.visualViewport.width} \${view.visualViewport.height} \${view.visualViewport.offsetLeft} \${view.visualViewport.offsetTop} \${view.visualViewport.scale}\` testId="visual"
      box height=2000
`;
const text = (page, id) => page.getByTestId(id).textContent();

for (const flags of [[], ['--dev']]) {
  const mode = flags.length ? 'development' : 'release';

  test(`${mode}: the pointers present and the visual viewport follow the page`, async () => {
    const { server } = publish('viewport' + mode, { 'app.contract': VIEWPORT, 'app.json': manifest() }, flags);
    const context = await browser.newContext({ viewport: { width: 700, height: 500 } });
    const page = await context.newPage(), errors = [];
    page.on('pageerror', error => errors.push(error.message));
    const cdp = await context.newCDPSession(page);
    try {
      // Chrome's touch emulation takes the mouse away. This page keeps one beside the touch screen.
      await page.addInitScript(() => {
        const native = matchMedia.bind(window);
        globalThis.matchMedia = query => native(query === '(any-pointer: fine)' ? 'all' : query);
      });
      await page.goto(server.url.href);
      const seen = (id, value) => page.waitForFunction(([id, value]) =>
        document.querySelector(`[data-testid=${id}]`).textContent === value, [id, value]);
      const touch = enabled => cdp.send('Emulation.setTouchEmulationEnabled', { enabled, maxTouchPoints: 1 });
      await seen('pointers', 'fine');
      expect(await text(page, 'size')).toBe('28');
      expect(await text(page, 'hover')).toBe('hover hover');
      await touch(true);
      await seen('pointers', 'coarse,fine');
      expect(await text(page, 'size')).toBe('44');
      await seen('hover', 'none none');
      await touch(false);
      await seen('pointers', 'fine');
      await seen('hover', 'hover hover');

      expect(await text(page, 'visual')).toBe('700 500 0 0 1');
      await cdp.send('Emulation.setPageScaleFactor', { pageScaleFactor: 2 });
      await seen('visual', '350 250 0 0 2');
      const updates = await page.evaluate(async () => {
        const shown = document.querySelector('[data-testid=visual]'), values = [];
        const observer = new MutationObserver(() => values.push(shown.textContent));
        observer.observe(shown, { childList: true, characterData: true, subtree: true });
        let scale = 2;
        Object.defineProperty(visualViewport, 'scale', { get: () => scale });
        for (let i = 1; i <= 10; i++) {
          scale = 2 + i;
          visualViewport.dispatchEvent(new Event(i % 2 ? 'resize' : 'scroll'));
        }
        for (let i = 0; i < 3; i++) await new Promise(requestAnimationFrame);
        observer.disconnect();
        return values;
      });
      expect(updates).toEqual(['350 250 0 0 12']);
      expect(errors).toEqual([]);
    } finally {
      await context.close();
      server.stop(true);
    }
  }, 60_000);

  test(`${mode}: the position of the screen arrives with the size it gives the page`, async () => {
    const screen = (fields, shown) => `type Screen = { ${fields} }
component App:
  resource screen = exactViewport() as shape Screen
  view:
    text \`${shown}\` testId="screen"
`;
    const files = source => ({ 'app.contract': source, 'app.json': manifest() });
    const { server } = publish('screen-' + mode, files(screen(
      'orientationType: string, orientationAngle: number, width: number, height: number',
      '${screen.orientationType} ${screen.orientationAngle} ${screen.width} ${screen.height}',
    )), flags);
    const size = publish('size-' + mode, files(screen('width: number', '${screen.width}')), flags);
    const context = await browser.newContext({ viewport: { width: 390, height: 844 } });
    const page = await context.newPage(), errors = [];
    page.on('pageerror', error => errors.push(error.message));
    const cdp = await context.newCDPSession(page);
    const turn = (type, angle, width, height) => cdp.send('Emulation.setDeviceMetricsOverride', {
      width, height, deviceScaleFactor: 1, mobile: true, screenWidth: width, screenHeight: height,
      screenOrientation: { type, angle },
    });
    // Each answer that the page shows, in order.
    const watch = () => page.evaluate(() => {
      const shown = document.querySelector('[data-testid=screen]');
      globalThis.seen = [];
      new MutationObserver(() => seen.push(shown.textContent))
        .observe(shown, { childList: true, characterData: true, subtree: true });
    });
    const shows = value => page.waitForFunction(value =>
      document.querySelector('[data-testid=screen]').textContent === value, value);
    const frames = () => page.evaluate(async () => {
      for (let i = 0; i < 3; i++) await new Promise(requestAnimationFrame);
      return seen;
    });
    const turns = [
      ['landscapePrimary', 90, 844, 390, 'landscape-primary 90 844 390'],
      // Half a turn keeps the size.
      ['landscapeSecondary', 270, 844, 390, 'landscape-secondary 270 844 390'],
      ['portraitSecondary', 180, 390, 844, 'portrait-secondary 180 390 844'],
      ['portraitPrimary', 0, 390, 844, 'portrait-primary 0 390 844'],
    ];
    try {
      await turn('portraitPrimary', 0, 390, 844);
      await page.goto(server.url.href);
      await shows('portrait-primary 0 390 844');
      await watch();
      for (const [type, angle, width, height, text] of turns) {
        await turn(type, angle, width, height);
        await shows(text);
      }
      expect(await frames()).toEqual(turns.map(turn => turn[4]));

      // A restored page can miss a half turn while it was frozen.
      await page.evaluate(() => {
        Object.defineProperties(screen.orientation, {
          type: { value: 'portrait-secondary' }, angle: { value: 180 },
        });
        dispatchEvent(new PageTransitionEvent('pageshow', { persisted: true }));
      });
      expect((await frames()).at(-1)).toBe('portrait-secondary 180 390 844');

      // The page that reads only its width listens to the size alone.
      await page.addInitScript(() => {
        const listen = ScreenOrientation.prototype.addEventListener;
        ScreenOrientation.prototype.addEventListener = function (...args) {
          if (this === screen.orientation) globalThis.listened = true;
          return listen.apply(this, args);
        };
      });
      await page.goto(server.url.href);
      await shows('portrait-primary 0 390 844');
      expect(await page.evaluate(() => globalThis.listened)).toBe(true);
      await page.goto(size.server.url.href);
      await shows('390');
      await watch();
      for (const [type, angle, width, height] of turns.slice(0, 3)) await turn(type, angle, width, height);
      await shows('390');
      expect(await page.evaluate(() => globalThis.listened)).toBe(undefined);
      expect(size.html).not.toContain('orientation');

      await page.addInitScript(() => Object.defineProperty(screen, 'orientation', { value: undefined }));
      await turn('landscapePrimary', 90, 844, 390);
      await page.goto(server.url.href);
      expect(errors).toEqual([]);
      await shows('landscape-primary 0 844 390');
      await turn('portraitPrimary', 0, 390, 844);
      await shows('portrait-primary 0 390 844');
      expect(errors).toEqual([]);
    } finally {
      await context.close();
      server.stop(true);
      size.server.stop(true);
    }
  }, 60_000);

  test(`${mode}: the direction is the document's, on the first paint and after a language change`, async () => {
    const source = `component App:
  resource clock = exactTime()
  action english:
    setLocale("en")
  view:
    column:
      text t("title") testId="title"
      text (clock.direction == "rtl" ? "←" : "→") testId="arrow"
      text clock.direction testId="direction"
      button "English" press=english testId="english"
`;
    const tables = { 'strings/en.json': '{"title":"Title"}', 'strings/ar.json': '{"title":"عنوان"}' };
    const read = page => page.evaluate(() => [document.documentElement.dir || 'ltr',
      ...['direction', 'arrow', 'title'].map(id => document.querySelector(`[data-testid=${id}]`).textContent)]);
    for (const base of ['ar', 'en']) {
      const { server } = publish(`direction-${base}-${mode}`, {
        ...tables, 'app.contract': source, 'app.json': manifest({ strings: { base } }),
      }, flags);
      try {
        const still = await browser.newContext({ javaScriptEnabled: false });
        const paper = await still.newPage();
        await paper.goto(server.url.href);
        expect(await read(paper), base).toEqual(base === 'ar'
          ? ['rtl', 'rtl', '←', 'عنوان'] : ['ltr', 'ltr', '→', 'Title']);
        await still.close();
        const context = await browser.newContext({ locale: 'ar-EG' });
        const page = await context.newPage();
        await page.goto(server.url.href);
        await page.getByText('عنوان', { exact: true }).waitFor();
        expect(await read(page), base).toEqual(['rtl', 'rtl', '←', 'عنوان']);
        await page.getByTestId('english').click();
        await page.getByText('Title', { exact: true }).waitFor();
        expect(await read(page), base).toEqual(['ltr', 'ltr', '→', 'Title']);
        await context.close();
      } finally {
        server.stop(true);
      }
    }
  }, 60_000);

  test(`${mode}: a page that shows no translated text still has the direction of its reader`, async () => {
    const tables = { 'strings/en.json': '{}', 'strings/fr.json': '{}', 'strings/ar.json': '{}' };
    const { server } = publish('untranslated-' + mode, {
      ...tables, 'app.json': manifest({ strings: { base: 'en' } }), 'app.contract': `component App:
  resource clock = exactTime()
  view:
    text (clock.direction == "rtl" ? "←" : "→") testId="arrow"
`,
    }, flags);
    const context = await browser.newContext({ locale: 'ar-EG' });
    const page = await context.newPage();
    const shows = (arrow, dir) => page.waitForFunction(([arrow, dir]) =>
      document.querySelector('[data-testid=arrow]').textContent === arrow
        && getComputedStyle(document.documentElement).direction === dir, [arrow, dir]);
    try {
      await page.goto(server.url.href);
      await shows('←', 'rtl');
      // The words stay English.
      expect(await page.locator('html').getAttribute('lang')).toBe('en');
      for (const [tag, arrow, dir] of [['fr', '→', 'ltr'], ['ar', '←', 'rtl'], ['de', '→', 'ltr']]) {
        await page.evaluate(tag => {
          Object.defineProperty(navigator, 'languages', { value: [tag], configurable: true });
          dispatchEvent(new Event('languagechange'));
        }, tag);
        await shows(arrow, dir);
      }
    } finally {
      await context.close();
      server.stop(true);
    }
  }, 60_000);

  test(`${mode}: a clock that opens later has the direction of a right-to-left base`, async () => {
    const { server } = publish('gated-' + mode, {
      'strings/ar.json': '{}', 'app.json': manifest({ strings: { base: 'ar' } }), 'app.contract': `component App:
  state open = false
  resource clock = exactTime() when open
  action show:
    open = true
  view:
    column:
      button "Show" press=show testId="show"
      if open:
        text clock.direction testId="direction"
`,
    }, flags);
    const page = await browser.newPage();
    try {
      await page.goto(server.url.href);
      await page.getByTestId('show').click();
      expect(await text(page, 'direction')).toBe('rtl');
    } finally {
      await page.close();
      server.stop(true);
    }
  }, 60_000);

  test(`${mode}: a component reads the language of its place, and the page's after a choice`, async () => {
    // No text of a table is on the page, so only the actions read the language.
    const { server } = publish('languages-' + mode, {
      'strings/en.json': '{}', 'strings/de.json': '{}', 'app.json': manifest({ lang: 'en-GB' }), 'app.contract': `component App:
  action german:
    setLocale("de")
  view:
    column:
      Quote()
      column lang="fr":
        Quote()
      button "German" press=german

component Quote:
  state seen = ""
  derive own = localId("own")
  action look:
    seen = \`\${langOf(own)} \${langOf("none")}\`
  view:
    column id=own:
      button "Look" press=look
      text seen testId="seen"
`,
    }, flags);
    const page = await browser.newPage({ locale: 'en' });
    const look = async () => {
      for (const button of await page.getByText('Look').all()) await button.click();
      return page.getByTestId('seen').allTextContents();
    };
    try {
      await page.goto(server.url.href);
      expect(await look()).toEqual(['en-GB en-GB', 'fr en-GB']);
      await page.getByText('German').click();
      await page.waitForFunction(() => document.documentElement.lang === 'de');
      expect(await look()).toEqual(['de de', 'fr de']);
    } finally {
      await page.close();
      server.stop(true);
    }
  }, 60_000);
}
