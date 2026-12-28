import {expect, setDefaultTimeout, test} from 'bun:test';
import {copyFileSync, mkdirSync, mkdtempSync, rmSync, writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
import {suiteBrowser} from '../../tools/browser/launch.mjs';
import {publishedPage} from './support/browser.mjs';

setDefaultTimeout(60_000);
const app = `component App:
  state words = ["one", "two", "three"]
  state log = "log"
  action swiped(word: string, event: ToggleEvent):
    log = \`\${log} \${word}:\${event.newState}\`
  action note(word: string):
    log = \`\${log} \${word}\`
  action archive(word: string):
    log = \`\${log} archive-\${word}\`
    words = words.filter(w => w != word)
  action swap:
    words = ["two", "one", "three"]
  view:
    column width=320:
      text log testId="log" height=40
      button "Swap" testId="swap" press=swap
      for word in words key=word:
        scroll swipeContent="word" swipeTrailing=SwipeActions(ids=["archive"]) toggle=swiped(word) testId=word:
          button id="word" width="100%" height=52 flex-shrink=0 press=note(word):
            text word
          button id="archive" press=archive(word) width="5rem" flex-shrink=0:
            text "Archive"
`;

async function withPage(app, run, engine) {
  const folder = mkdtempSync(join(tmpdir(), 'exact-swipe-row-'));
  let browser;
  try {
    const source = join(folder, 'app');
    mkdirSync(source);
    copyFileSync(new URL('../../apps/hello/app.json', import.meta.url), join(source, 'app.json'));
    writeFileSync(join(source, 'app.contract'), app);
    browser = await suiteBrowser(engine);
    const page = await publishedPage(source, join(folder, 'site'), browser);
    const errors = [];
    page.on('pageerror', error => errors.push(error.message));
    await page.setViewportSize({width: 360, height: 640});
    await run(page);
    expect(errors).toEqual([]);
  } finally {
    await browser?.close();
    rmSync(folder, {recursive: true, force: true});
  }
}

function shows(page, text) {
  return page.waitForFunction(text => document.querySelector('[data-testid=log]').textContent === text, text)
    .catch(async () => expect(await page.getByTestId('log').textContent()).toBe(text));
}

async function openFirst(page) {
  await page.getByTestId('one').hover();
  await page.mouse.wheel(80, 0);
  await shows(page, 'log one:open');
}

test('only a primary tap below the page closes a row, even without scrollend on an instant close', () => withPage(app, async page => {
  await openFirst(page);
  await page.emulateMedia({reducedMotion: 'reduce'});
  await page.mouse.click(180, 600, {button: 'right'});
  expect(await page.getByTestId('one').evaluate(el => el.scrollLeft)).toBe(80);
  await page.evaluate(() => window.addEventListener('scrollend', e => e.stopPropagation(), true));
  await page.mouse.click(180, 600);
  await shows(page, 'log one:open one:closed');
}));

const pair = app.replace('ids=["archive"]', 'ids=["archive", "pin"]')
  .replace('scroll swipeContent', 'scroll direction="rtl" swipeContent')
  .replace('          button id="archive"', `          button "Pin" id="pin" press=note("pin") width="5rem" flex-shrink=0 scroll-snap-align="end"
          button id="archive" scroll-snap-align=(word == "one" ? "start" : "end")`);

test('a right-to-left swipe opens both actions and a reduced-motion tap picks the one under the finger', () => withPage(pair, async page => {
  await page.emulateMedia({reducedMotion: 'reduce'});
  const row = page.getByTestId('one');
  await row.hover();
  await page.mouse.wheel(-110, 0);
  await shows(page, 'log one:open');
  expect(await row.evaluate(el => el.scrollLeft)).toBe(-160);
  const {x, y} = await row.getByText('Pin').boundingBox();
  const cdp = await page.context().newCDPSession(page);
  await cdp.send('Input.dispatchTouchEvent', {type: 'touchStart', touchPoints: [{x: x + 20, y: y + 10}]});
  await cdp.send('Input.dispatchTouchEvent', {type: 'touchEnd', touchPoints: []});
  await shows(page, 'log one:open pin one:closed');
}, 'chromium'));

test('a row closes when focus leaves without a new target', () => withPage(app, async page => {
  const action = page.getByTestId('one').getByRole('button', {name: 'Archive'});
  await action.focus();
  await shows(page, 'log one:open');
  await action.blur();
  await shows(page, 'log one:open one:closed');
}));

test('Enter on a button outside the row presses it and closes the row', () => withPage(app, async page => {
  await page.getByRole('button', {name: 'two', exact: true}).focus();
  await openFirst(page);
  await page.keyboard.press('Enter');
  await shows(page, 'log one:open two one:closed');
}));

test('reversing a close keeps just the first row open', () => withPage(app, async page => {
  await openFirst(page);
  // Interrupt the smooth close at its first scroll, before the browser sends scrollend.
  await page.evaluate(() => {
    const [one, two] = document.querySelectorAll('[data-exact-swipe]');
    one.addEventListener('scroll', () => one.scrollTo({left: 80, behavior: 'instant'}), {once: true});
    two.scrollTo({left: 80, behavior: 'instant'});
  });
  await shows(page, 'log one:open two:open two:closed');
  expect(await page.locator('[data-exact-swipe]').evaluateAll(rows => rows.map(row => row.scrollLeft))).toEqual([80, 0, 0]);
}));

// The browser scrolls a row only for a finger, which this protocol gives.
test('a row opens and closes its trailing actions once for each rest', () => withPage(app + '      box height=2000\n', async page => {
  const cdp = await page.context().newCDPSession(page);
  // Lift a resting finger. A fling can open the row even after a short drag.
  let timestamp = Date.now() / 1000;
  const touch = (type, ...touchPoints) => {
    timestamp += type === 'touchEnd' ? 0.2 : 0.04;
    return cdp.send('Input.dispatchTouchEvent', {type, touchPoints, timestamp});
  };
  const drag = async (id, dx, dy = 0) => {
    const box = await page.getByTestId(id).boundingBox(), x = box.x + 200, y = box.y + 26;
    await touch('touchStart', {x, y});
    for (let step = 1; step <= 8; step++) {
      await touch('touchMove', {x: x + dx * step / 8, y: y + dy * step / 8});
      await page.evaluate(() => new Promise(requestAnimationFrame));
    }
    await touch('touchEnd');
  };
  const tap = async (x, y) => { await touch('touchStart', {x, y}); await touch('touchEnd'); };
  const left = id => page.getByTestId(id).evaluate(el => el.scrollLeft);
  let expected = 'log';
  // A later press of another control is in the log after everything that came before it.
  const says = async words => {
    expected += words;
    await shows(page, expected);
  };
  const rests = (id, at) => page.waitForFunction(([id, at]) => Math.abs(document.querySelector(`[data-testid=${id}]`).scrollLeft - at) < 1, [id, at]);

  // A short drag goes back, and a drag up scrolls the page.
  await page.getByTestId('one').evaluate(el => el.addEventListener('scrollend', () => { el.rested = true; }, {once: true}));
  await drag('one', -30);
  await page.waitForFunction(() => document.querySelector('[data-testid=one]').rested);
  expect(await left('one')).toBe(0);
  await drag('one', 0, -120);
  await page.waitForFunction(() => scrollY > 50);
  expect(await left('one')).toBe(0);
  await page.evaluate(() => scrollTo(0, 0));

  await drag('one', -120);
  await says(' one:open');
  expect(await left('one')).toBe(80);
  // Scrolling the page leaves the row open.
  await drag('two', 0, -60);
  await page.waitForFunction(() => scrollY > 20);
  expect(await left('one')).toBe(80);
  await page.evaluate(() => scrollTo(0, 0));
  await tap(180, 600);
  await says(' one:closed');
  await rests('one', 0);

  // Another row takes over.
  await drag('one', -120);
  await says(' one:open');
  await drag('two', -120);
  await rests('one', 0);
  await rests('two', 80);
  await page.waitForFunction(() => /two:open/.test(document.querySelector('[data-testid=log]').textContent));
  const both = (await page.getByTestId('log').textContent()).slice(expected.length).trim().split(' ').sort();
  expect(both).toEqual(['one:closed', 'two:open']);
  expected = await page.getByTestId('log').textContent();

  // The open row moves, so its element starts again at its content.
  await page.getByTestId('swap').evaluate(button => button.click());
  await page.waitForFunction(() => document.querySelector('[data-testid=two]').getBoundingClientRect().top < document.querySelector('[data-testid=one]').getBoundingClientRect().top);
  if (await left('two')) await tap(180, 600);
  await says(' two:closed');

  // A choice runs once. Its row has left, and says that it closed.
  await drag('one', -120);
  await says(' one:open');
  const button = await page.getByTestId('one').getByText('Archive').boundingBox();
  await tap(button.x + 20, button.y + 10);
  await says(' archive-one one:closed');

  // The keyboard reaches an action, and leaving the row closes it.
  await page.getByTestId('two').getByRole('button', {name: 'Archive'}).focus();
  await says(' two:open');
  await page.getByTestId('swap').focus();
  await says(' two:closed');
  // A tap on closed rows only presses.
  const box = await page.getByTestId('two').boundingBox();
  await tap(box.x + 100, box.y + 26);
  await says(' two');
}, 'chromium'));

const windowed = `component App:
  state log = "log"
  action swiped(n: number, event: ToggleEvent):
    log = \`\${log} \${n}:\${event.newState}\`
  action pin:
    log = "pinned"
  view:
    column width=320:
      text log testId="log" height=40
      list virtualized=true height=200 estimated-item-height=50 listStyle="none" testId="list":
        for n in range(200) key=n:
          column:
            scroll swipeContent="row" swipeTrailing=SwipeActions(ids=["pin"]) toggle=swiped(n) testId=\`row-\${n}\`:
              text \`Row \${n}\` id="row" width="100%" height=50 flex-shrink=0
              button "Pin" id="pin" press=pin width="5rem" flex-shrink=0
`;

for (const engine of ['chromium', 'firefox']) test(engine + ': a windowed row that leaves while open says that it closed', () => withPage(windowed, async page => {
  const log = page.getByTestId('log'), row = page.getByTestId('row-1');
  const says = text => shows(page, text);
  await row.hover();
  await page.mouse.wheel(80, 0);
  await says('log 1:open');
  await page.getByTestId('list').evaluate(list => { list.scrollTop = 5000; });
  await says('log 1:open 1:closed');
  // No row that shows now took over the scroll of the one that left.
  expect(await page.evaluate(() => [...document.querySelectorAll('[data-exact-swipe]')].filter(row => row.scrollLeft).length)).toBe(0);
  await page.getByTestId('list').evaluate(list => { list.scrollTop = 0; });
  await row.hover();
  await page.mouse.wheel(80, 0);
  await says('log 1:open 1:closed 1:open');
  await log.click();
  await says('log 1:open 1:closed 1:open 1:closed');
}, engine));
