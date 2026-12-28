import {afterAll, beforeAll, beforeEach, describe, expect, test} from 'bun:test';
import {mkdtempSync, rmSync, writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
import {suiteBrowser} from '../../tools/browser/launch.mjs';
import {publishedPage, until, webPublisher} from './support/browser.mjs';

// 志 and 承 stand side by side, and their readings are far wider than they are.
const contract = `use { reading-text, ReadingRun, ReadingSpan } from "local/reading-text"

component App:
  state shown: string[] = []
  state picked: string[4] = []
  state width = 340
  state marked: string[] = []
  state color: option<string> = none
  state refused = ""
  derive sentence = [
    ReadingRun(id="tomorrow", base="明日", reading=some("あした"), spans=[]),
    ReadingRun(id="topic", base="は", reading=none, spans=[]),
    ReadingRun(id="tokyo", base="東京", reading=some("とうきょう"), spans=[
      ReadingSpan(id="capital", start=1, end=2),
      ReadingSpan(id="east", start=0, end=1),
    ]),
    ReadingRun(id="go", base="に行きます。", reading=none, spans=[]),
  ]
  derive more = [
    ReadingRun(id="today", base="今日", reading=some("きょう"), spans=[]),
    ReadingRun(id="will", base="志", reading=some("こころざし"), spans=[]),
    ReadingRun(id="hear", base="承", reading=some("うけたまわ"), spans=[]),
    ReadingRun(id="eat", base="食", reading=some("た"), spans=[]),
    ReadingRun(id="eats", base="べる。", reading=none, spans=[]),
  ]
  derive repeated = [
    ReadingRun(id="here", base="ここ", reading=none, spans=[ReadingSpan(id="twice", start=0, end=2)]),
  ]
  derive tea = [ReadingRun(id="tea", base="🍵茶", reading=some("ちゃ"), spans=(
    refused == "cut" ? [ReadingSpan(id="half", start=1, end=3)]
    : refused == "overlap" ? [ReadingSpan(id="all", start=0, end=3), ReadingSpan(id="leaf", start=2, end=3)]
    : refused == "inverted" ? [ReadingSpan(id="back", start=3, end=2)]
    : []
  ))]
  action reveal:
    shown = ["tomorrow", "tokyo", "today", "will", "hear", "eat"]
  action narrow:
    width = 90
  action open(id: string):
    picked = picked.concat([id])
  action mark(ids: string[]):
    marked = ids
  action paint:
    color = some("rgb(0, 128, 0)")
  action refuse(what: string):
    refused = what
  view:
    column width=width font-size=20:
      reading-text testId="sentence" runs=sentence revealed=shown highlighted=marked highlightColor=color scale=0.45 activated=open width="100%" min-height=1
      reading-text testId="more" runs=more revealed=shown highlighted=marked highlightColor=color width="100%" min-height=1
      reading-text testId="repeated" runs=repeated revealed=[] highlighted=[] activated=open width="100%" min-height=1
      if refused != "":
        reading-text runs=tea revealed=[] scale=(refused == "scale" ? 1.5 : 0.5) highlightColor=(refused.startsWith("color ") ? some(refused.slice(6)) : none) width="100%" min-height=1
      button "Reveal" press=reveal
      button "Narrow" press=narrow
      button "Mark span" press=mark(["capital"])
      button "Mark runs" press=mark(["capital", "tokyo", "topic", "today", "will", "nobody"])
      button "Paint" press=paint
      button "Unmark" press=mark([])
      for what in ["cut", "overlap", "inverted", "scale", "color loud", "color inherit", "color "] key=what:
        button ("Refuse " + what) press=refuse(what)
      text picked.join(" ") testId="picked"
`;

let root;
beforeAll(() => {
  root = mkdtempSync(join(tmpdir(), 'exact-reading-text-'));
  writeFileSync(join(root, 'app.json'), '{"app":{"id":"test.reading","name":"Reading"}}');
  writeFileSync(join(root, 'app.contract'), contract);
  const install = Bun.spawnSync([webPublisher(process.env.EXACT_BIN), 'module', 'install', 'reading-text'], {cwd: root});
  expect(install.exitCode, install.stdout.toString()).toBe(0);
});
afterAll(() => rmSync(root, {recursive: true, force: true}));

/** The em boxes of each base and reading, by line, and the text that is selected. */
const layout = page => page.evaluate(() => {
  const boxes = (node, keep) => {
    const texts = document.createTreeWalker(node, NodeFilter.SHOW_TEXT), found = [];
    while (texts.nextNode()) {
      if (!!texts.currentNode.parentElement.closest('rt') !== keep) continue;
      const range = document.createRange(), size = parseFloat(getComputedStyle(texts.currentNode.parentElement).fontSize);
      range.selectNodeContents(texts.currentNode);
      for (const {left, right, top, bottom} of range.getClientRects()) {
        // A font's ascent and descent reach past the em square that holds a character.
        const middle = (top + bottom) / 2;
        found.push({text: texts.currentNode.data, left, right, top: middle - size / 2, bottom: middle + size / 2});
      }
    }
    return found;
  };
  const views = [...document.querySelectorAll('p:has(> ruby)')];
  return {
    bases: views.flatMap(view => boxes(view, false)),
    readings: views.flatMap(view => boxes(view, true)),
    heights: views.map(view => view.getBoundingClientRect().height),
    scroll: scrollY,
    selected: getSelection().toString(),
  };
});

const overlap = (a, b) => Math.min(a.right, b.right) - Math.max(a.left, b.left) > 1 &&
  Math.min(a.bottom, b.bottom) - Math.max(a.top, b.top) > 1;

const engine = process.env.EXACT_WINDOW_BROWSER ?? 'chromium';
describe(engine, () => {
  let browser, page;
  const errors = [];
  beforeAll(async () => {
    browser = await suiteBrowser(engine);
    page = await publishedPage(root, join(root, 'site-' + engine), {newPage: () => browser.newPage({hasTouch: true})});
    // Below the test's own limit, which ends the browser for the tests after it.
    page.setDefaultTimeout(4000);
    page.on('console', async message => {
      // Firefox gives an error's text only as its value.
      if (message.type() === 'error') for (const value of message.args()) errors.push(await value.evaluate(error => String(error)));
    });
  }, 60000);
  beforeEach(async () => {
    await page.setViewportSize({width: 400, height: 700});
    await page.goto('https://app.test/');
    await page.locator('rt').nth(5).waitFor({state: 'attached'});
  });
  afterAll(() => browser?.close());

  const colors = page => page.evaluate(() => Object.fromEntries([...document.querySelectorAll('p:has(> ruby) span')]
    .map(node => [node.textContent, getComputedStyle(node).backgroundImage.match(/gradient\((.*?\)) /)?.[1]])
    .filter(([, color]) => color)));
  const picked = text => page.getByTestId('picked').and(page.getByText(text, {exact: true})).waitFor();
  const part = name => page.getByRole('button', {name, exact: true});
  // A click from script leaves the selection and the scroll position alone.
  const press = name => part(name).evaluate(button => button.click());
  const narrow = async () => {
    await press('Narrow');
    await page.waitForFunction(() => document.querySelector('p:has(> ruby)').getBoundingClientRect().width === 90);
  };
  const reveal = async () => {
    await press('Reveal');
    await page.waitForFunction(() => getComputedStyle(document.querySelector('rt')).visibility === 'visible');
  };
  /** Selects from the first sentence into the second, scrolls, and keeps a node to compare later. */
  const select = async () => {
    await page.setViewportSize({width: 400, height: 120});
    await page.evaluate(() => {
      const [first, second] = [...document.querySelectorAll('ruby > span')].filter(base => /明日|今日/.test(base.textContent));
      window.kept = first;
      getSelection().setBaseAndExtent(first.firstChild, 1, second.firstChild, 1);
      scrollTo(0, 40);
    });
  };
  const drag = async (from, to) => {
    await page.mouse.move(...from);
    await page.mouse.down();
    await page.mouse.move(...to, {steps: 8});
    await page.mouse.up();
  };

  test('a reveal keeps the lines, the selection and the scroll position', async () => {
    await narrow();
    await select();
    const hidden = await layout(page);
    expect(hidden.scroll).toBe(40);
    expect(hidden.bases.length).toBeGreaterThan(8);
    expect(await page.getByTestId('sentence').ariaSnapshot()).not.toContain('とうきょう');
    await reveal();
    expect(await layout(page)).toEqual(hidden);
    expect(await page.evaluate(() => kept === document.querySelector('ruby > span'))).toBe(true);
    expect(await page.getByTestId('sentence').ariaSnapshot()).toContain('とうきょう');
  });

  test('a highlight paints bases alone and keeps the lines, the selection and the scroll position', async () => {
    await narrow();
    await reveal();
    await select();
    const before = await layout(page);
    const spoken = await page.getByTestId('sentence').ariaSnapshot();
    const all = ['京', '東京', 'は', '今日', '志'];
    for (const [button, bases] of [['Mark span', ['京']], ['Mark runs', all], ['Paint', all], ['Unmark', []]]) {
      await press(button);
      const green = button === 'Paint';
      await until(async () => {
        const now = await colors(page);
        return Object.keys(now).sort().join() === [...bases].sort().join() && Object.values(now).every(color => (color === 'rgb(0, 128, 0)') === green);
      }, button);
      if (!green) for (const color of Object.values(await colors(page))) expect(color).toMatch(/[,/] 0\.25\)$/);
      expect(await layout(page)).toEqual(before);
      expect(await page.getByTestId('sentence').ariaSnapshot()).toBe(spoken);
      expect(await page.evaluate(() => kept === document.querySelector('ruby > span'))).toBe(true);
    }
  });

  test('a highlight fills the em boxes of its base and no other pixel', async () => {
    await narrow();
    await reveal();
    const {bases} = await layout(page);
    const named = bases.filter(base => ['東', '京', 'は', '今日', '志'].includes(base.text));
    const plain = await page.screenshot({clip: {x: 0, y: 0, width: 400, height: 400}});
    await press('Paint');
    await press('Mark runs');
    await page.waitForFunction(() => [...document.querySelectorAll('ruby > span')].some(base => getComputedStyle(base).backgroundImage !== 'none'));
    const marked = await page.screenshot({clip: {x: 0, y: 0, width: 400, height: 400}});
    const changed = await page.evaluate(async images => {
      const [a, b] = await Promise.all(images.map(async data => {
        const image = await createImageBitmap(await (await fetch('data:image/png;base64,' + data)).blob());
        const pen = new OffscreenCanvas(image.width, image.height).getContext('2d');
        pen.drawImage(image, 0, 0);
        return pen.getImageData(0, 0, image.width, image.height);
      }));
      const found = [];
      for (let i = 0; i < a.data.length; i += 4) {
        if ([0, 1, 2].some(c => a.data[i + c] !== b.data[i + c])) found.push([i / 4 % a.width, Math.floor(i / 4 / a.width)]);
      }
      return found;
    }, [plain.toString('base64'), marked.toString('base64')]);
    // An edge between two pixels can color the one outside.
    const covers = (base, [x, y]) => x >= base.left - 1 && x + 1 <= base.right + 1 && y >= base.top - 1 && y + 1 <= base.bottom + 1;
    expect(changed.filter(pixel => !named.some(base => covers(base, pixel)))).toEqual([]);
    for (const base of named) {
      const inside = changed.filter(pixel => covers(base, pixel));
      const [xs, ys] = [0, 1].map(axis => inside.map(pixel => pixel[axis]));
      for (const [edge, at] of [['left', Math.min(...xs)], ['right', Math.max(...xs) + 1], ['top', Math.min(...ys)], ['bottom', Math.max(...ys) + 1]]) {
        expect(Math.abs(at - base[edge]), edge + JSON.stringify(base)).toBeLessThanOrEqual(1);
      }
    }
  });

  test('a highlight takes the accent of the design in both color schemes', async () => {
    const design = join(root, 'app.forma');
    writeFileSync(design, 'forma plain\ntheme\n  AccentColor = light-dark(#ff0000, #0000ff)\n');
    try {
      const themed = await publishedPage(root, join(root, 'themed-' + engine), browser);
      for (const [colorScheme, want] of [['light', 'color(srgb 1 0 0 / 0.25)'], ['dark', 'color(srgb 0 0 1 / 0.25)']]) {
        await themed.emulateMedia({colorScheme});
        await themed.getByRole('button', {name: 'Mark span', exact: true}).click();
        await until(async () => (await colors(themed))['京'] === want, colorScheme + ' ' + want);
      }
      await themed.close();
    } finally {
      rmSync(design, {force: true});
    }
  });

  test('a reading stays clear of its neighbors and of the line above', async () => {
    await narrow();
    await reveal();
    const {bases, readings} = await layout(page);
    expect(readings.length).toBeGreaterThanOrEqual(6);
    for (const [i, reading] of readings.entries()) {
      for (const other of [...bases, ...readings.slice(i + 1)]) {
        expect(overlap(reading, other), JSON.stringify([reading, other])).toBe(false);
      }
    }
    const sizes = await page.locator('rt').evaluateAll(all => all.map(rt => parseFloat(getComputedStyle(rt).fontSize)));
    expect(sizes.map(size => size.toFixed(1))).toEqual(['9.0', '9.0', '10.0', '10.0', '10.0', '10.0']);
  });

  test('a click or a key sends the span, and a drag across it copies the base text once', async () => {
    // The person can have the sentence selected.
    await page.getByTestId('sentence').evaluate(node => getSelection().selectAllChildren(node));
    await part('京').click();
    await picked('capital');
    await part('東').press('Enter');
    await picked('capital east');

    const [from, to] = await page.evaluate(() => {
      const line = document.querySelector('p:has(> ruby)');
      const at = (node, end) => {
        const range = document.createRange();
        range.selectNodeContents(node);
        const box = [...range.getClientRects()].at(end ? -1 : 0);
        return [end ? box.right - 1 : box.left + 1, (box.top + box.bottom) / 2];
      };
      return [at(line.firstChild.firstChild, false), at(line.lastChild, true)];
    });
    await page.evaluate(() => getSelection().removeAllRanges());
    await drag(from, to);
    await page.keyboard.press('ControlOrMeta+c');
    await page.evaluate(() => document.body.append(document.createElement('textarea')));
    await page.locator('textarea').focus();
    await page.keyboard.press('ControlOrMeta+v');
    expect(await page.locator('textarea').inputValue()).toBe('明日は東京に行きます。');
    await page.locator('textarea').evaluate(field => field.remove());

    // A drag inside one span ends in a click on it.
    const box = await part('京').boundingBox();
    const middle = box.y + box.height / 2;
    await drag([box.x + 3, middle], [box.x + box.width - 3, middle]);
    expect(await page.evaluate(() => getSelection().toString())).toBe('京');
    await page.evaluate(() => getSelection().removeAllRanges());
    await part('東').press(' ');
    await picked('capital east east');
  });

  test('a drag over the second of two equal characters selects it and sends nothing', async () => {
    const box = await part('ここ').boundingBox();
    const middle = box.y + box.height / 2;
    await part('ここ').evaluate(node => getSelection().setBaseAndExtent(node.firstChild, 0, node.firstChild, 1));
    // From the end, because a press beside the selected character would drag that one away.
    await drag([box.x + box.width - 2, middle], [box.x + box.width / 2 + 2, middle]);
    expect(await page.evaluate(() => [getSelection().toString(), getSelection().getRangeAt(0).startOffset])).toEqual(['こ', 1]);
    await part('京').press('Enter');
    await picked('capital');
  });

  test('a tap sends the span', async () => {
    await part('京').tap();
    await picked('capital');
  });

  // Headless Chromium selects no text by touch, so this holds only that the press is no click.
  test.if(engine === 'chromium')('a long press sends nothing', async () => {
    const box = await part('京').boundingBox();
    const touch = await page.context().newCDPSession(page);
    await touch.send('Input.synthesizeTapGesture', {
      x: box.x + box.width / 2, y: box.y + box.height / 2, duration: 1000, gestureSourceType: 'touch',
    });
    await touch.detach();
    await part('東').press('Enter');
    await picked('east');
  });

  for (const [what, message] of [
    ['cut', 'Span "half" of run "tea" covers 1 to 3'],
    ['overlap', 'Span "leaf" of run "tea" covers 2 to 3'],
    ['inverted', 'Span "back" of run "tea" covers 3 to 2'],
    ['scale', 'Give scale a number above 0 and up to 1'],
    ['color loud', 'Give highlightColor a CSS color'],
    ['color inherit', 'Give highlightColor a CSS color'],
    ['color ', 'Give highlightColor a CSS color'],
  ]) {
    test(`a view is refused by name: ${what}`, async () => {
      errors.length = 0;
      await press('Refuse ' + what);
      await page.getByText('View unavailable. Retry').waitFor();
      await until(() => errors.length, 'error');
      expect(errors.join('\n')).toContain(message);
    });
  }
});
