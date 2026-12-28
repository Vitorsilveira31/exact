import {expect, test} from 'bun:test';
import {resolve} from 'node:path';
import {publishedPage, withBrowserApp} from './support/browser.mjs';

test('a pointer batch keeps the corner once, then lift and cancellation separate strokes', async () => {
  await withBrowserApp('strokes', async (site, browser) => {
    const app = resolve(import.meta.dir, '../../apple/tool/tests/gestures/strokes');
    const page = await publishedPage(app, site, browser);
    const pad = page.getByTestId('pad');
    // Keep the browser's capture and release. Supply the pen history that an automated mouse lacks.
    await pad.evaluate(node => {
      const box = node.getBoundingClientRect();
      let first = true;
      node.addEventListener('pointermove', e => {
        if (!e.buttons) return;
        const x = box.left + node.clientLeft + 20, y = box.top + node.clientTop;
        const history = first ? [
          {clientX: x, clientY: y + 10, timeStamp: 9},
          {clientX: x, clientY: y + 70, timeStamp: 10},
          {clientX: x, clientY: y + 70, timeStamp: 10.5},
          {clientX: e.clientX, clientY: e.clientY, timeStamp: 11},
        ] : [];
        first = false;
        Object.defineProperty(e, 'getCoalescedEvents', {value: () => history});
      }, true);
    });
    const {x: left, y: top} = await pad.boundingBox();
    const x = left + 6, y = top + 6;
    const points = async () => (await page.getByTestId('points').textContent())
      .split('/').map(row => row.split(',').map(Number));
    await page.mouse.move(x + 20, y + 10);
    await page.mouse.down();
    await page.mouse.move(x + 90, y + 70);
    await page.mouse.up();
    const first = await points();
    expect(first.map(([x,y]) => [x,y])).toEqual([[20,10],[20,70],[90,70]]);
    expect(first.slice(1,3).map(p => p[2])).toEqual([10,11]);
    await page.mouse.move(x + 95, y + 10);
    await page.mouse.down();
    // The first move leaves the pad before it can capture the pointer.
    await page.mouse.move(x + 320, y + 10);
    expect(await page.getByTestId('status').textContent()).toBe('1 saved, 2 pending');
    await page.mouse.up();
    expect((await points()).map(([x,y]) => [x,y])).toEqual([[95,10],[320,10]]);
    await page.mouse.move(x + 110, y + 10);
    await page.mouse.down();
    await page.mouse.move(x + 110, y + 80);
    expect(await page.getByTestId('status').textContent()).toBe('2 saved, 2 pending');
    await pad.evaluate(node => node.dispatchEvent(new PointerEvent('pointercancel',
      {bubbles: true, isPrimary: true, pointerId: 1})));
    await page.mouse.up();
    expect(await page.getByTestId('status').textContent()).toBe('2 saved, 0 pending');
  });
}, 30000);

test('menus, cancellations and lost capture have no samples, even on a fallback lift', async () => {
  await withBrowserApp('pointer-end', async (app, browser) => {
    await Bun.write(resolve(app, 'app.json'), JSON.stringify({app: {id: 'org.exact.press', name: 'Press'}}));
    await Bun.write(resolve(app, 'app.contract'), `component Pad:
  state result = ""
  action report(tag: string, e: PointerEvent):
    result = \`\${tag}:\${e.samples.length}\`
  view:
    column padding=30:
      view testId="pad" width=100 height=80 pointerdown=report("down") pointermove=report("move") pointerup=report("up") pointercancel=report("cancel") contextmenu=report("menu")
      view testId="fallback" width=100 height=80 pointerdown=report("down") pointerup=report("up")
      text result testId="result"
`);
    const page = await publishedPage(app, resolve(app, 'site'), browser);
    const result = () => page.getByTestId('result').textContent();
    const pad = page.getByTestId('pad');
    const dispatch = (target, type) => target.evaluate((node, type) =>
      node.dispatchEvent(new PointerEvent(type, {bubbles: true, isPrimary: true, pointerId: 1})), type);
    await dispatch(pad, 'contextmenu');
    expect(await result()).toBe('menu:0');
    for (const [target, type, expected] of [
      [pad, 'pointercancel', 'cancel:0'],
      [pad, 'lostpointercapture', 'cancel:0'],
      [page.getByTestId('fallback'), 'pointercancel', 'up:0'],
    ]) {
      await target.hover();
      await page.mouse.down();
      expect(await result()).toBe('down:1');
      await dispatch(target, type);
      await page.mouse.up();
      expect(await result()).toBe(expected);
    }
    await pad.click();
    expect(await result()).toBe('up:1');
  });
}, 30000);
