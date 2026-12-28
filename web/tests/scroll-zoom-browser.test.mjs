/** `-exact-max-zoom` on a `scroll`, as each browser zooms and scrolls it. */
import { afterAll, beforeAll, expect, test } from 'bun:test';
import { mkdirSync, mkdtempSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { suiteBrowser } from '../../tools/browser/launch.mjs';
import { publishedPage, until } from './support/browser.mjs';

const engine = process.env.EXACT_WINDOW_BROWSER ?? 'chromium';
const teal = 'data:image/gif;base64,R0lGODlhAQABAIAAAACAgAAAACwAAAAAAQABAAACAkQBADs=';
const navy = 'data:image/gif;base64,R0lGODlhAQABAIAAAAAAgAAAACwAAAAAAQABAAACAkQBADs=';
const app = (main = '', scroll = '') => `component App:
  state photo = "${teal}"
  state most = 4
  state shown = true
  action next:
    photo = "${navy}"
  action less:
    most = 2
  action toggle:
    shown = !shown
  view:
    column width=300 ${main}:
      button "Next" press=next testId="next"
      button "Less" press=less testId="less"
      button "Toggle" press=toggle testId="toggle"
      if shown:
        scroll height=200 -exact-max-zoom=most ${scroll} testId="box":
          image photo width="100%" height="100%" object-fit="contain" alt="Photo" testId="photo"
      scroll height=100 -exact-max-zoom=3 testId="short":
        column width=100 height=40 testId="small":
          button "In" press=next testId="in"
`;
const sources = {
  live: app(),
  rtl: app('direction="rtl"'),
  still: app('', 'touch-action="manipulation"'),
  // Two photos in a row that pages.
  row: `component App:
  view:
    scroll width=300 height=200 overflow-x="scroll" overflow-y="hidden" display="flex" flex-direction="row" scroll-snap-type="x mandatory" testId="pager":
      for i in range(2) key=i:
        scroll width=300 height=200 flex-shrink=0 scroll-snap-align="start" -exact-max-zoom=4 testId=\`box\${i}\`:
          image "${teal}" width="100%" height="100%" alt="Photo"
`,
};
let work, browser;
beforeAll(async () => {
  work = mkdtempSync(join(tmpdir(), 'scroll-zoom-'));
  browser = await suiteBrowser(engine);
}, 120000);
afterAll(async () => {
  await browser?.close();
  if (work) rmSync(work, { recursive: true, force: true });
});

/** Runs `run` with the page, and with what a finger or a wheel does at a point of the port of `id`. */
async function open(name, run, reduced = false) {
  const dir = mkdtempSync(join(work, name)), source = join(dir, 'app');
  mkdirSync(source);
  writeFileSync(join(source, 'app.contract'), sources[name]);
  writeFileSync(join(source, 'app.json'), '{"app":{"name":"Zoom","id":"org.example.zoom"}}');
  const page = await publishedPage(source, join(dir, 'out'), browser);
  const errors = [];
  page.on('pageerror', error => errors.push(error.message));
  await page.emulateMedia({ reducedMotion: reduced ? 'reduce' : 'no-preference' });
  try {
    await page.evaluate(() => {
      const box = id => document.querySelector(`[data-testid=${id}]`);
      window.settle = () => new Promise(done => requestAnimationFrame(() => requestAnimationFrame(done)));
      const at = (id, x, y) => {
        const port = box(id).getBoundingClientRect();
        return { clientX: port.left + x, clientY: port.top + y, bubbles: true, cancelable: true };
      };
      /** The child's edges in the port, the size of the port and its extent. */
      window.frame = id => {
        const port = box(id).getBoundingClientRect(), child = box(id).firstElementChild.getBoundingClientRect();
        return Object.fromEntries(Object.entries({
          left: child.left - port.left, top: child.top - port.top, width: child.width, height: child.height,
          across: box(id).scrollWidth, down: box(id).scrollHeight,
        }).map(([key, value]) => [key, Math.round(value)]));
      };
      window.wheel = (id, x, y, deltaY, ctrlKey = true) => {
        // Some engines leave the modifiers of a constructed wheel event out.
        const event = new WheelEvent('wheel', { ...at(id, x, y), deltaY, ctrlKey });
        box(id).firstElementChild.dispatchEvent(event);
        return event.defaultPrevented;
      };
      window.fingers = (id, name, points) => {
        const event = new Event(name, { bubbles: true, cancelable: true });
        const touches = points.map(([x, y]) => at(id, x, y));
        box(id).firstElementChild.dispatchEvent(Object.assign(event, { touches }));
        return event.defaultPrevented;
      };
      window.tap = (id, x, y, on = box(id).firstElementChild) => {
        for (const name of ['pointerdown', 'pointerup'])
          on.dispatchEvent(new PointerEvent(name, { ...at(id, x, y), pointerType: 'touch', isPrimary: true }));
      };
    });
    await run(page);
    expect(errors).toEqual([]);
  } finally {
    await page.close();
  }
}
const frame = (page, id = 'box') => page.evaluate(id => window.frame(id), id);
const wheel = (page, ...args) => page.evaluate(args => window.wheel(...args), args);
const press = (page, id) => page.evaluate(id => document.querySelector(`[data-testid=${id}]`).click(), id);
const doubleTap = (page, x, y, id = 'box') => page.evaluate(args => {
  window.tap(...args);
  window.tap(...args);
}, [id, x, y]);
const rest = { left: 0, top: 0, width: 300, height: 200, across: 300, down: 200 };
const near = (a, b) => expect(Math.abs(a - b), `${a} is not ${b}`).toBeLessThanOrEqual(1);

test('Control with the wheel zooms about the pointer, up to the maximum', () => open('live', async page => {
  expect(await frame(page)).toEqual(rest);
  expect(await wheel(page, 'box', 75, 50, -100, false), 'a plain wheel scrolls').toBe(false);
  expect(await wheel(page, 'box', 75, 50, -10)).toBe(true);
  const one = await frame(page);
  near(one.width, 332);
  near(one.left, 75 - 75 * one.width / 300);
  near(one.top, 50 - 50 * one.height / 200);
  near(one.across, one.width);
  for (let i = 0; i < 12; i++) await wheel(page, 'box', 75, 50, -100);
  const most = await frame(page);
  expect([most.width, most.height, most.across, most.down]).toEqual([1200, 800, 1200, 800]);
  near(most.left, -225);
  near(most.top, -150);
  // The browser scrolls to each edge.
  await page.evaluate(() => document.querySelector('[data-testid=box]').scrollTo(9999, 9999));
  const end = await frame(page);
  near(end.left + end.width, 300);
  near(end.top + end.height, 200);
  for (let i = 0; i < 12; i++) await wheel(page, 'box', 300, 200, 100);
  expect(await frame(page)).toEqual(rest);
}));

test('zooming away from a clamped edge starts at the edge', () => open('live', async page => {
  expect(await page.evaluate(() => {
    wheel('box', 0, 0, -25);
    wheel('box', 0, 0, -25);
    // The zoom out asks for -0.44 pixels on both axes. The port stops at zero.
    wheel('box', 2, 2, 25);
    wheel('box', 2, 2, -25);
    const box = document.querySelector('[data-testid=box]');
    return [box.scrollLeft, box.scrollTop];
  })).toEqual([1, 1]);
}));

test('a resize ends the fractional wheel movement', () => open('live', async page => {
  expect(await page.evaluate(async () => {
    const box = document.querySelector('[data-testid=box]');
    box.firstElementChild.style.objectFit = 'fill';
    wheel('box', 1, 0, -25);
    box.style.height = '240px';
    await window.settle();
    // Each tick alone moves less than half a pixel horizontally.
    wheel('box', 1, 0, -25);
    return box.scrollLeft;
  })).toBe(0);
}));

test('a pinch keeps the content under the fingers', () => open('live', async page => {
  const fingers = (name, ...points) => page.evaluate(args => window.fingers(...args), ['box', name, points]);
  await fingers('touchstart', [100, 100]);
  expect(await fingers('touchmove', [110, 100]), 'one finger scrolls').toBe(false);
  await fingers('touchstart', [100, 100], [140, 100]);
  expect(await fingers('touchmove', [100, 100], [140, 100])).toBe(true);
  await fingers('touchmove', [80, 100], [160, 100]);
  const twice = await frame(page);
  expect([twice.width, twice.left, twice.top]).toEqual([600, -120, -100]);
  // Both fingers move without a change of their distance.
  await fingers('touchmove', [60, 90], [140, 90]);
  const moved = await frame(page);
  expect([moved.width, moved.left, moved.top]).toEqual([600, -140, -110]);
  await fingers('touchend');
  expect(await fingers('touchmove', [10, 10])).toBe(false);
}));

test('a double tap zooms to the point, and back', () => open('live', async page => {
  await doubleTap(page, 60, 50);
  // The animation passes sizes in between.
  await until(async () => { const { width } = await frame(page); return width > 300 && width < 600; }, 'animation');
  await until(async () => (await frame(page)).width === 600, 'zoom');
  const zoomed = await frame(page);
  expect([zoomed.left, zoomed.top]).toEqual([-60, -50]);
  await doubleTap(page, 200, 100);
  await until(async () => (await frame(page)).width === 300, 'return');
  expect(await frame(page)).toEqual(rest);
  // Two taps on a button press it.
  await page.evaluate(() => {
    const button = document.querySelector('[data-testid=in]');
    for (let i = 0; i < 2; i++) window.tap('short', 150, 50, button);
  });
  await page.waitForTimeout(50);
  expect((await frame(page, 'short')).width).toBe(100);
}));

test('Reduce Motion zooms at once, and manipulation turns the double tap off', async () => {
  await open('live', async page => {
    await doubleTap(page, 60, 50);
    expect((await frame(page)).width).toBe(600);
  }, true);
  await open('still', async page => {
    await doubleTap(page, 60, 50);
    expect(await frame(page)).toEqual(rest);
    await wheel(page, 'box', 60, 50, -100);
    expect((await frame(page)).width).toBeGreaterThan(300);
  }, true);
});

test('a small child stays in the middle until it outgrows the box', () => open('live', async page => {
  expect(await frame(page, 'short')).toEqual({ left: 100, top: 30, width: 100, height: 40, across: 300, down: 100 });
  await wheel(page, 'short', 150, 50, -25);
  await wheel(page, 'short', 150, 50, -25);
  const zoomed = await frame(page, 'short');
  near(zoomed.left, (300 - zoomed.width) / 2);
  near(zoomed.top, (100 - zoomed.height) / 2);
  expect(zoomed.down).toBe(100);
}));

test('a new source, a new box and a lower maximum are followed', () => open('live', async page => {
  for (let i = 0; i < 12; i++) await wheel(page, 'box', 0, 0, -100);
  await press(page, 'less');
  await until(async () => (await frame(page)).width === 600, 'the lower maximum');
  await press(page, 'next');
  await until(async () => (await frame(page)).width === 300, 'the new source');
  expect(await frame(page)).toEqual(rest);
  await press(page, 'toggle');
  await until(() => page.evaluate(() => !document.querySelector('[data-testid=box]')), 'the box to go');
  await press(page, 'toggle');
  await until(() => page.evaluate(() => !!document.querySelector('[data-testid=box]')), 'the box to return');
  await wheel(page, 'box', 0, 0, -10);
  near((await frame(page)).width, 332);
}));

test('a page from right to left scrolls to both edges', () => open('rtl', async page => {
  expect(await frame(page)).toEqual(rest);
  for (let i = 0; i < 12; i++) await wheel(page, 'box', 75, 50, -100);
  const most = await frame(page);
  expect([most.width, most.across]).toEqual([1200, 1200]);
  near(most.left, -225);
  const across = async left => {
    await page.evaluate(left => document.querySelector('[data-testid=box]').scrollTo(left, 0), left);
    return frame(page);
  };
  near((await across(-9999)).left, 0);
  near((await across(0)).left, -900);
}));

test('a zoomed photo scrolls to its edge before the row pages', () => open('row', async page => {
  const offsets = () => page.evaluate(() => ['pager', 'box0'].map(id => Math.round(document.querySelector(`[data-testid=${id}]`).scrollLeft)));
  for (let i = 0; i < 3; i++) await wheel(page, 'box0', 0, 0, -100);
  const { width } = await frame(page, 'box0');
  await page.mouse.move(150, 100);
  await page.mouse.wheel(100, 0);
  await until(async () => (await offsets())[1] > 0, 'the photo to scroll');
  expect((await offsets())[0]).toBe(0);
  await page.evaluate(() => document.querySelector('[data-testid=box0]').scrollTo(9999, 0));
  near((await offsets())[1], width - 300);
  // Leave the photo to end the wheel gesture before starting one at the edge.
  await page.mouse.move(400, 300);
  await page.mouse.move(150, 100);
  await page.mouse.wheel(300, 0);
  await until(async () => (await offsets())[0] === 300, 'the next photo');
}));

test('the centre of a contained photo follows a turn in either direction', () => open('live', async page => {
  const turn = (width, height) => page.evaluate(([width, height]) => {
    const box = document.querySelector('[data-testid=box]');
    box.style.width = width + 'px';
    box.style.height = height + 'px';
    return window.settle().then(() => window.frame('box'));
  }, [width, height]);
  await until(() => page.evaluate(() => document.querySelector('[data-testid=photo]').naturalWidth > 0), 'photo dimensions');
  await doubleTap(page, 120, 90);
  const portrait = await turn(200, 300);
  // The square stays 200 wide as the two 50px margins move from the sides to the ends.
  near(portrait.left, -70);
  near(portrait.top, -140);
  const back = await turn(300, 200);
  near(back.left, -120);
  near(back.top, -90);
}, true));

for (const kind of ['svg', 'fractional', 'zero height']) {
  test(`a pan survives resizing the child (${kind})`, () => open('live', async page => {
    await page.evaluate(kind => {
      const box = document.querySelector('[data-testid=box]');
      const child = kind === 'svg' ? document.createElementNS('http://www.w3.org/2000/svg', 'svg')
        : document.createElement('div');
      child.style.cssText = 'display:block;width:100%;height:100%';
      if (kind === 'fractional') {
        box.style.width = '300.4px';
        child.style.width = '300.6px';
      }
      box.replaceChildren(child);
      return window.settle();
    }, kind);
    await doubleTap(page, 150, 100);
    const result = await page.evaluate(async kind => {
      const box = document.querySelector('[data-testid=box]'), child = box.firstElementChild;
      box.scrollTo(90, 60);
      await window.settle();
      if (kind === 'zero height') {
        child.style.height = '0px';
        await window.settle();
        child.style.height = '100%';
      }
      child.style.width = '100%';
      box.style.width = '200px';
      box.style.height = '300px';
      await window.settle();
      return window.frame('box');
    }, kind);
    near(result.left, -60);
    near(result.top, -90);
  }, true));
}
