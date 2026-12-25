/** `scroll-start="end"` on a sideways `scroll`, as each browser shows it. */
import { afterAll, beforeAll, expect, test } from 'bun:test';
import { mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join, resolve } from 'node:path';
import { suiteBrowser } from '../../tools/browser/launch.mjs';
import { tool } from '../../tools/browser/paths.mjs';

const root = resolve(import.meta.dir, '../..');
const cli = process.env.EXACT_LIST_WINDOW_CLI ?? tool(root, 'exact', ['-p', 'exact-cli', '--bin', 'exact']);
const engine = process.env.EXACT_WINDOW_BROWSER ?? 'chromium';

// Twelve weeks of 50 pixels in a 200-pixel box: month labels above a grid.
const chart = (weeks, attrs = '', box = 'width=200') => `routes nav:
  chart "/"
  detail "/detail"

component App:
  state weeks = ${weeks}
  state count = 4
  state room = 600
  action more:
    count = count + 1
  action week:
    weeks = weeks + 1
  action load:
    weeks = 12
  action few:
    weeks = 2
  action narrow:
    room = 200
  view:
    main navigationKey=\`\${top(nav).id}\` width="100%" height="100%" ${attrs}:
      for e in stack(nav) key=e.id:
        column navigationKey=\`\${e.id}\` position="absolute" inset=0:
          row gap=8:
            button "More" press=more testId="more"
            button "Week" press=week testId="week"
            button "Load" press=load testId="load"
            button "Few" press=few testId="few"
            button "Narrow" press=narrow testId="narrow"
            link href="/detail" testId="open":
              text "Open"
            link href="/" testId="again":
              text "Again"
          if e.name == "detail":
            text "Detail" testId="detail"
          else:
            text \`\${count} done\`
            scroll overflow-x="scroll" overflow-y="hidden" scroll-start="end" height=100 ${box} testId="chart":
              column width=weeks * 50:
                row:
                  for i in range(weeks) key=i:
                    text \`M\${i}\` width=50 height=20 flex-shrink=0
                row:
                  for i in range(weeks) key=i:
                    view width=50 height=40 flex-shrink=0 testId=\`week-\${i}\`
`;
// A page without a session.
const still = `component App:
  view:
    column:
      scroll overflow-x="scroll" overflow-y="hidden" scroll-start="end" width=200 height=100 testId="chart":
        row width=600:
          for i in range(12) key=i:
            view width=50 height=40 flex-shrink=0 testId=\`week-\${i}\`
`;
const apps = {
  chart: chart(12),
  rtl: chart(12, 'direction="rtl"'),
  smooth: chart(12, '', 'width=200 scroll-behavior="smooth"'),
  roomy: chart(12, '', 'width=room'),
  late: chart(0),
  still,
};
let work, browser, server;
const pages = new Map();

function build(name, mode) {
  const key = name + '-' + mode;
  if (pages.has(key)) return;
  const app = join(work, key), out = join(app, 'out');
  mkdirSync(app);
  writeFileSync(join(app, 'app.contract'), apps[name]);
  writeFileSync(join(app, 'app.json'), '{"app":{"name":"Chart","id":"org.example.chart"}}');
  const args = [cli, '--static-web', 'build', app, '--out', out, '--json'];
  if (mode === 'development') args.push('--dev');
  const result = Bun.spawnSync(args, { cwd: root });
  expect(result.exitCode, key + result.stdout + result.stderr).toBe(0);
  const routes = name === 'still' ? [''] : ['', 'detail'];
  pages.set(key, routes.map(route => readFileSync(join(out, route, 'index.html'), 'utf8')));
}

beforeAll(async () => {
  work = mkdtempSync(join(tmpdir(), 'scroll-start-'));
  browser = await suiteBrowser(engine);
  server = Bun.serve({ hostname: '127.0.0.1', port: 0, fetch(req) {
    const key = req.headers.get('cookie')?.match(/(?:^|; )app=([^;]+)/)?.[1];
    const detail = new URL(req.url).pathname === '/detail';
    return new Response(pages.get(key)?.[Number(detail)], { headers: { 'content-type': 'text/html' } });
  } });
}, 120000);
afterAll(async () => {
  await browser?.close();
  server?.stop(true);
  if (work) rmSync(work, { recursive: true, force: true });
});

const frames = page => page.evaluate(() => new Promise(done => {
  let n = 6;
  const step = () => n-- ? requestAnimationFrame(step) : done();
  step();
}));
const press = async (page, id) => { await page.evaluate(id => document.querySelector(`[data-testid=${id}]`).click(), id); await frames(page); };
const read = page => page.evaluate(() => window.readChart());
const scrollTo = async (page, x) => {
  await page.evaluate(x => document.querySelector('[data-testid=chart]').scrollTo({ left: x, behavior: 'instant' }), x);
  await frames(page);
};
function probe() {
  // The weeks that are fully on screen. A page beneath another one is hidden.
  window.readChart = () => {
    const box = document.querySelector('[data-testid=chart]');
    if (!box || getComputedStyle(box).visibility === 'hidden') return null;
    const port = box.getBoundingClientRect();
    return Array.from(box.querySelectorAll('[data-testid^=week-]')).filter(node => {
      const { left, right } = node.getBoundingClientRect();
      return left >= port.left - 1 && right <= port.right + 1;
    }).map(node => Number(node.dataset.testid.slice(5)));
  };
  window.seen = [];
  // A message posted from a frame callback arrives after that frame is on screen.
  const { port1, port2 } = new MessageChannel();
  port1.onmessage = () => {
    const now = window.readChart();
    if (now?.length) window.seen.push(now);
    next();
  };
  const next = () => requestAnimationFrame(() => port2.postMessage(0));
  next();
}
async function open(name, mode, run) {
  build(name, mode);
  const page = await browser.newPage({ viewport: { width: 420, height: 600 } });
  const errors = [];
  page.on('pageerror', error => errors.push(error.message));
  try {
    await page.addInitScript(probe);
    await page.context().addCookies([{ name: 'app', value: name + '-' + mode, url: server.url.href }]);
    await page.goto(server.url.href);
    await frames(page);
    await run(page);
    expect(errors).toEqual([]);
  } finally {
    await page.context().close();
  }
}
const newest = [8, 9, 10, 11];
const always = async (page, weeks) => {
  const seen = await page.evaluate(() => window.seen);
  expect(seen.length).toBeGreaterThan(0);
  expect(seen.filter(now => now.join() !== weeks.join()), 'other weeks on screen').toEqual([]);
};

for (const mode of ['release', 'development']) for (const name of ['chart', 'rtl', 'smooth']) {
  test(`${name} ${mode}: the first weeks shown are the newest`, () => open(name, mode, async page => {
    expect(await read(page)).toEqual(newest);
    await always(page, newest);
  }));
}
test('a page without a session opens there too', () => open('still', 'release', async page => {
  expect(await read(page)).toEqual(newest);
  await always(page, newest);
}));
test('a reader of an older week stays there', () => open('chart', 'release', async page => {
  await scrollTo(page, 150);
  for (const id of ['more', 'week', 'more']) {
    await press(page, id);
    expect(await read(page), id).toEqual([3, 4, 5, 6]);
  }
}));
test('weeks that load after the page open at the newest, once', () => open('late', 'release', async page => {
  expect(await read(page)).toEqual([]);
  await press(page, 'load');
  await always(page, newest);
  await scrollTo(page, 0);
  await press(page, 'week');
  expect(await read(page)).toEqual([0, 1, 2, 3]);
}));
test('a chart that shrinks until nothing scrolls opens at the newest again', () => open('chart', 'release', async page => {
  await scrollTo(page, 150);
  await press(page, 'few');
  expect(await read(page)).toEqual([0, 1]);
  await press(page, 'load');
  expect(await read(page)).toEqual(newest);
}));
test('a box that gets too narrow for its chart opens at the newest', () => open('roomy', 'release', async page => {
  expect(await read(page)).toHaveLength(12);
  await press(page, 'narrow');
  expect(await read(page)).toEqual(newest);
}));
test('Back restores the reader’s place, and a new visit opens at the newest', async () => {
  for (const [x, weeks] of [[150, [3, 4, 5, 6]], [0, [0, 1, 2, 3]]]) await open('chart', 'release', async page => {
    await scrollTo(page, x);
    await page.getByTestId('open').click();
    await page.getByTestId('detail').waitFor();
    await page.goBack();
    await frames(page);
    expect(await read(page)).toEqual(weeks);
    await page.getByTestId('open').click();
    await page.getByTestId('detail').waitFor();
    await page.evaluate(() => { window.seen.length = 0; });
    await page.locator('[data-testid=again]:visible').last().click();
    await frames(page);
    expect(await read(page)).toEqual(newest);
    await always(page, newest);
  });
});
