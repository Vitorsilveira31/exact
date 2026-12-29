import {afterAll, beforeAll, expect, test} from 'bun:test';
import {mkdtempSync, readFileSync, rmSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join, resolve} from 'node:path';
import {suiteBrowser} from '../../tools/browser/launch.mjs';

let sites;
beforeAll(async () => {
  sites = mkdtempSync(join(tmpdir(), 'exact-disabled-buttons-'));
  const built = Bun.spawn(['cargo', 'test', '-q', '--locked', '-p', 'exact-static-web', '--test', 'all', 'disabled_buttons::'], {
    cwd: resolve(import.meta.dir, '../..'), env: {...process.env, EXACT_DISABLED_BUTTONS: sites}, stdout: 'inherit', stderr: 'inherit'
  });
  expect(await built.exited).toBe(0);
}, 900000);
afterAll(() => rmSync(sites, {recursive: true, force: true}));

// A button dims while it is disabled unless its author gave it a look of its own for that. In the
// second app one rule dims them all.
const pages = {
  each: {Filled: '0.45', 'Own colour': '1', 'Own opacity': '0.8', Kept: '1', Native: '1', Grouped: '0.45', Never: '1'},
  alike: {Filled: '0.45', Grouped: '0.45', Kept: '1', Never: '1'}
};

for (const engine of ['chromium', 'webkit', 'firefox']) for (const mode of ['release', 'development']) {
  test(`${engine} ${mode} dims a disabled button that draws its own background`, async () => {
    const browser = await suiteBrowser(engine);
    try {
      for (const [name, disabled] of Object.entries(pages)) {
        const enabled = Object.fromEntries(Object.keys(disabled).map(name => [name, '1']));
        const page = await browser.newPage();
        await page.setContent(readFileSync(join(sites, `${name}-${mode}.html`), 'utf8'));
        const looks = () => page.evaluate(names => Object.fromEntries(names.map(name => {
          const button = [...document.querySelectorAll('button')].find(n => n.textContent.trim() === name);
          return [name, getComputedStyle(button).opacity];
        })), Object.keys(disabled));
        expect(await looks()).toEqual(disabled);
        await page.getByLabel('Name').fill('A');
        expect(await looks()).toEqual(enabled);
        await page.getByLabel('Name').fill('');
        expect(await looks()).toEqual(disabled);
      }
    } finally { await browser.close(); }
  }, 60000);
}

// A button with room around its caption centres it, as HTML does, or follows its `text-align`.
const captions = {
  Hug: 'center', Width: 'center', Full: 'center', Tall: 'center', Square: 'center', Start: 'left', Center: 'center',
  End: 'right', Left: 'left', Right: 'right', Turns: 'right', Shared: 'center', Again: 'center',
  Stretched: 'center', One: 'center', Two: 'center', Cell: 'center', Sides: 'center', Send: 'center',
  Grows: 'center', Beside: 'center', 'Tall row': 'center', Symbol: 'center', 'Symbol end': 'right',
  'Symbol right': 'right', 'Symbol turns': 'right', 'May turn': 'center', Fits: 'center', Folds: 'right', 'Rtl folds': 'right', 'Rtl changes': 'center',
  'Symbol above': 'center', 'Above end': 'right', 'Good10 minutes': 'center', 'Postpone1 day': 'center',
  Rtl: 'center', 'Rtl start': 'right', 'Rtl left': 'left', 'Rtl symbol end': 'left'
};

for (const engine of ['chromium', 'webkit', 'firefox']) for (const mode of ['release', 'development']) {
  test(`${engine} ${mode} places the caption of a button with room`, async () => {
    const browser = await suiteBrowser(engine);
    try {
      const page = await browser.newPage();
      await page.setContent(readFileSync(join(sites, `captions-${mode}.html`), 'utf8'));
      const places = () => page.evaluate(() => Object.fromEntries([...document.querySelectorAll('button')].filter(button => button.offsetParent).map(button => {
        const texts = document.createTreeWalker(button, NodeFilter.SHOW_TEXT), boxes = [];
        while (texts.nextNode()) {
          const range = document.createRange();
          range.selectNodeContents(texts.currentNode);
          boxes.push(...range.getClientRects());
        }
        boxes.push(...[...button.querySelectorAll('svg')].map(svg => svg.getBoundingClientRect()));
        const box = button.getBoundingClientRect(), style = getComputedStyle(button);
        // The room that the padding and the border leave free on each side.
        const room = (side, edge) => edge - parseFloat(style[`padding${side}`]) - parseFloat(style[`border${side}Width`]);
        const above = room('Top', Math.min(...boxes.map(b => b.top)) - box.top);
        const below = room('Bottom', box.bottom - Math.max(...boxes.map(b => b.bottom)));
        // A column has its symbol and each text on a line of its own.
        const lines = style.flexDirection === 'column' ? boxes.map(b => [b]) : [boxes];
        if (button.textContent.trim().toLowerCase().includes('folds') && lines.length === 1) {
          const [a, b] = boxes;
          const gap = Math.max(a.left - b.right, b.left - a.right);
          if (Math.abs(gap - 6) > 1) throw new Error('symbol gap ' + gap);
        }
        const places = new Set(lines.map(line => {
          const left = room('Left', Math.min(...line.map(b => b.left)) - box.left);
          const right = room('Right', box.right - Math.max(...line.map(b => b.right)));
          return Math.abs(left - right) <= 2 ? 'center' : left <= 1 ? 'left' : right <= 1 ? 'right' : `${left} ${right}`;
        }));
        if (Math.abs(above - below) > 3) places.add(`${above} above, ${below} below`);
        return [button.textContent.trim(), [...places].join(', ')];
      })));
      expect(await places()).toEqual(captions);
      // The script takes over the published page and leaves each symbol its paths.
      expect(await page.locator('button svg').count()).toBe(13);
      expect(await page.locator('button svg path').count()).toBe(13);
      await page.getByText('Hug', {exact: true}).click();
      expect(await places()).toEqual({...captions, Turns: 'left', 'Symbol turns': 'left', 'May turn': 'right', Shows: 'right', 'Rtl changes': 'left'});
    } finally { await browser.close(); }
  }, 60000);
}
