// `truncationchange` against the lines that a browser draws.
import { join } from 'node:path';
import { expect, test } from 'bun:test';
import { suiteBrowser } from '../../../tools/browser/launch.mjs';

const source = `component App:
  state meaning = "one two three four"
  state reports = ""
  state path = ""
  state wide = false
  state small = false
  state shown = true
  action cut(truncated: bool):
    reports = \`\${reports}\${truncated},\`
  action ended(truncated: bool):
    path = \`\${path}\${truncated},\`
  action lengthen:
    meaning = "one two three four five six seven"
  action widen:
    wide = !wide
  action shrink:
    small = !small
  action hide:
    shown = !shown
  view:
    column:
      if shown:
        text meaning testId="meaning" font-family="monospace" font-size=(small ? 8 : 16) line-height=(small ? 2 : 1) width=(wide ? 400 : 120) height=44 padding=6 box-sizing="border-box" line-clamp=2 truncationchange=cut
      text "lessons/01" testId="path" font-family="monospace" font-size=16 width=(wide ? 400 : 60) white-space="nowrap" overflow="hidden" text-overflow="ellipsis" truncationchange=ended
      text reports testId="reports"
      text path testId="path-reports"
      button "Lengthen" press=lengthen
      button "Widen" press=widen
      button "Shrink" press=shrink
      button "Hide" press=hide
`;

const hidden = `component App:
  state reports = ""
  state mounted = true
  state shown = false
  action record(cut: bool):
    reports = \`\${reports}\${cut},\`
  action show:
    shown = true
  action toggle:
    mounted = !mounted
  view:
    column:
      if mounted:
        column display=(shown ? "block" : "none"):
          p "one two three four" testId="label" width=110 font-size=16 font-family="monospace" line-height=1.25 white-space="pre" overflow="hidden" text-overflow="ellipsis" truncationchange=record
      text reports testId="log"
      button "Show" press=show
      button "Toggle" press=toggle
`;

async function hiddenLabel(page, url, settled) {
  await page.addInitScript(() => {
    const watching = new Set();
    window.watching = () => watching.size;
    // An initially hidden box can mount without a resize or any later DOM mutation.
    const afterMount = run => (...args) => { if (window.mounted) run(...args); };
    window.ResizeObserver = class extends ResizeObserver {
      constructor(run) { super(afterMount(run)); }
    };
    window.MutationObserver = class extends MutationObserver {
      constructor(run) { super(afterMount(run)); }
      observe(node, options) {
        if (node === document.documentElement && options.subtree) watching.add(this);
        super.observe(node, options);
      }
      disconnect() {
        watching.delete(this);
        super.disconnect();
      }
    };
  });
  await page.goto(url.href);
  const press = name => page.getByRole('button', {name}).click();
  let log = 'false,';
  await page.evaluate(() => new Promise(resolve => requestAnimationFrame(() => resolve())));
  expect(await page.getByTestId('log').textContent()).toBe(log);
  await page.evaluate(() => { window.mounted = true; });
  await press('Show');
  log += 'true,';
  await settled(page, 'log', log);
  for (const [css, cut] of [
    ['white-space:nowrap!important;overflow:visible!important', false],
    ['overflow:hidden!important', true],
    ['white-space:normal!important;display:-webkit-box!important;-webkit-box-orient:vertical;-webkit-line-clamp:2;height:40px', false],
    ['height:20px', true],
    ['display:block!important;width:60px!important;height:80px', false],
    ['display:-webkit-box!important', true],
  ]) {
    await page.addStyleTag({content: `[data-testid=label]{${css}}`});
    log += `${cut},`;
    await settled(page, 'log', log);
  }
  await press('Toggle');
  await page.getByTestId('label').waitFor({state: 'detached'});
  expect(await page.evaluate(() => window.watching())).toBe(0);
  await press('Toggle');
  await settled(page, 'log', log + 'true,');
  await page.getByTestId('label').dispatchEvent('exact-retire', {bubbles: true});
  expect(await page.evaluate(() => window.watching())).toBe(0);
}

// Match the measured and shaped cases in one_line_tests.rs and the authored test.
const cases = [
  [60, 'line-clamp=2', true],
  [60, 'line-clamp=2 line-height=0.5', true],
  [110, 'line-clamp=2', false],
  [110, 'line-clamp=2 white-space="nowrap"', false],
  [110, 'line-clamp=2 white-space="pre" text-overflow="ellipsis" testId="visible"', false],
  [110, 'line-clamp=2 white-space="nowrap" overflow="hidden" text-overflow="clip"', false],
  [110, 'line-clamp=2 white-space="pre" overflow="hidden" text-overflow="ellipsis"', true],
  [0, 'white-space="nowrap" overflow="hidden" text-overflow="ellipsis"', false],
];
const labels = `component App:
${cases.map((_, i) => `  state report${i} = ""
  action record${i}(cut: bool):
    report${i} = cut.toString()`).join('\n')}
  view:
    column:
${cases.map(([width, style], i) => `      text "one two three four" width=${width} height=80 flex-shrink=0 font-size=16 font-family="monospace" ${style} truncationchange=record${i}
      text report${i} testId="report-${i}"`).join('\n')}
`;

const fontLabel = `component App:
  state reports = ""
  action record(cut: bool):
    reports = \`\${reports}\${cut},\`
  view:
    column:
      text "iiiiiiiiiiiiiiiiiiiiiiii" testId="label" font-family="Card, monospace" width=200 height=60 font-size=28 white-space="nowrap" overflow="hidden" text-overflow="ellipsis" truncationchange=record
      text reports testId="log"
`;

// At 12px a line, the card has room for 9 lines when it is 120px high and for 17 at 220px.
const card = `component App:
  state high = 120
  state measured = 0
  state reports = ""
  derive lines = floor((measured - 10) / 12)
  action resized(w: number, h: number):
    measured = h
  action record(cut: bool):
    reports = \`\${reports}\${cut},\`
  action toggle:
    high = high == 120 ? 220 : 120
  view:
    column:
      column width=200 height=high flex-shrink=0 resize=resized:
        text "1\\n2\\n3\\n4\\n5\\n6\\n7\\n8\\n9\\n10\\n11\\n12" testId="question" white-space="pre-line" font-size=10 line-height=1.2 line-clamp=max(9, min(17, lines)) truncationchange=record
      text reports testId="reports"
      button "Resize" press=toggle
`;

const frames = page => page.evaluate(() => new Promise(done =>
  requestAnimationFrame(() => requestAnimationFrame(() => done()))));

async function lateFont(page, url, settled) {
  // WebKit can resolve ready without dispatching loadingdone.
  await page.addInitScript(() => document.fonts.addEventListener('loadingdone', e => e.stopImmediatePropagation()));
  await page.goto(url.href);
  await settled(page, 'log', 'true,');
  await frames(page);
  await page.route('**/card.ttf', route => route.fulfill({path: join(import.meta.dir, '../fixtures/InterVariable.ttf')}));
  await page.evaluate(async () => {
    const face = new FontFace('Card', 'url(/card.ttf)');
    document.fonts.add(face);
    await face.load();
    await document.fonts.ready;
  });
  await frames(page);
  expect(await page.getByTestId('label').evaluate(n => n.scrollWidth <= n.clientWidth)).toBe(true);
  expect(await page.getByTestId('log').textContent()).toBe('true,false,');
}

export function registerTruncation(publish, visit, settled, build) {
  test('truncationchange sees new words inside a shadow root', async () => {
    const {out} = build('shadow-cut', source, false, {}, ['--embed']);
    await visit('<div id="host"></div>', async (page, url) => {
      await page.goto(url.href);
      await page.evaluate(async () => (await import('/index.js')).mount(document.querySelector('#host')));
      const reports = page.getByTestId('reports');
      await frames(page);
      expect(await reports.textContent()).toBe('false,');
      await page.getByRole('button', {name:'Lengthen'}).click();
      await frames(page);
      expect(await reports.textContent()).toBe('false,true,');
    }, path => path === '/index.js' ? new Response(Bun.file(join(out, 'index.js'))) : null);
  });
  for (const engine of ['chromium', 'firefox', 'webkit']) {
    test(`truncationchange measures lines in a tall box in ${engine}`, async () => {
      const browser = await suiteBrowser(engine);
      try {
        await visit(publish('cut-lines-' + engine, labels, false), async (page, url) => {
          await page.goto(url.href);
          // The clamp supplies overflow:hidden. Let the preformatted line overflow visibly.
          await page.addStyleTag({content: '[data-testid=visible]{overflow:visible!important}'});
          await frames(page);
          const reports = await page.locator('[data-testid^="report-"]').allTextContents();
          expect(reports).toEqual(cases.map(row => String(row[2])));
        }, undefined, browser);
      } finally {
        await browser.close();
      }
    });
    test(`a line clamp follows the measured height in ${engine}`, async () => {
      const browser = await suiteBrowser(engine);
      try {
        await visit(publish('cut-card-' + engine, card, false), async (page, url) => {
          await page.goto(url.href);
          const question = () => page.getByTestId('question').evaluate(n =>
            [getComputedStyle(n).webkitLineClamp, n.offsetHeight]);
          let reports = '';
          for (const [cut, ...shown] of [[true, '9', 108], [false, '17', 144], [true, '9', 108]]) {
            if (reports) await page.getByRole('button', {name: 'Resize'}).click();
            reports += `${cut},`;
            await settled(page, 'reports', reports);
            expect(await question()).toEqual(shown);
          }
        }, undefined, browser);
      } finally {
        await browser.close();
      }
    });
    test(`truncationchange follows a late font in ${engine}`, async () => {
      const browser = await suiteBrowser(engine);
      try {
        await visit(publish('cut-font-' + engine, fontLabel, false), (page, url) => lateFont(page, url, settled), undefined, browser);
      } finally {
        await browser.close();
      }
    });
    test(`a text says when words are cut from a box that keeps its size in ${engine}`, async () => {
      const html = publish(`truncation-${engine}`, source, false);
      const browser = await suiteBrowser(engine);
      try {
        await visit(html, async (page, url) => {
          await page.goto(url.href);
          const box = () => page.getByTestId('meaning').evaluate(n => [n.offsetWidth, n.offsetHeight]);
          const press = name => page.getByRole('button', { name }).click();
          await settled(page, 'reports', 'false,');
          await settled(page, 'path-reports', 'true,');
          expect(await box()).toEqual([120, 44]);
          await press('Lengthen');
          await settled(page, 'reports', 'false,true,');
          expect(await box()).toEqual([120, 44]);
          await press('Widen');
          await settled(page, 'reports', 'false,true,false,');
          await settled(page, 'path-reports', 'true,false,');
          await press('Widen');
          await settled(page, 'reports', 'false,true,false,true,');
          await press('Shrink');
          await settled(page, 'reports', 'false,true,false,true,false,');
          expect(await box()).toEqual([120, 44]);
          await press('Hide');
          await press('Hide');
          await settled(page, 'reports', 'false,true,false,true,false,false,');
        }, undefined, browser);
        const hiddenPage = publish(`hidden-${engine}`, hidden, false);
        await visit(hiddenPage, (page, url) => hiddenLabel(page, url, settled), undefined, browser);
      } finally {
        await browser.close();
      }
    });
  }
}
