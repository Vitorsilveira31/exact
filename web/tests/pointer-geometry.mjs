import {expect, test} from 'bun:test';
import {readFileSync} from 'node:fs';
import { registerReveals } from './support/reveals.mjs';
import { registerTruncation } from './support/truncation.mjs';

export function registerPointerGeometry(publish, visit, read, settled, build) {
test('element geometry resolves the pressed row even when its indicator is aria-hidden', async () => {
  const html = publish('geometry-rows', readFileSync(new URL('./fixtures/geometry-rows.contract', import.meta.url), 'utf8'), false);
  await visit(html, async (page, url) => {
    await page.goto(url.href);
    await page.getByText('Read').last().click();
    expect(await read(page, 'width')).toBe('160');
    await page.getByText('Read').first().click();
    expect(await read(page, 'width')).toBe('80');
  });
});

test('element geometry tracks border boxes, transformed frames and natural height', async () => {
  const html = publish('geometry', readFileSync(new URL('./fixtures/geometry.contract', import.meta.url), 'utf8'), false);
  await visit(html, async (page, url) => {
    await page.goto(url.href);
    await settled(page, 'size', '120x40');
    await page.getByText('Read').click();
    expect(await read(page, 'bounds')).toBe('60/80');
    expect(await page.locator('#pane:focus').count()).toBe(1);
    await page.getByText('Grow').click();
    await settled(page, 'size', '240x40');
    await page.getByText('Read').click();
    expect(await read(page, 'bounds')).toBe('120/96');
    expect(await page.locator('#pane:focus').count()).toBe(0);
    expect(await page.locator('#pane').evaluate(n => n.offsetHeight)).toBe(40);
    await page.getByText('Hide').click();
    await page.evaluate(() => new Promise(resolve => requestAnimationFrame(() => requestAnimationFrame(resolve))));
    expect(await read(page, 'samples')).toBe('2');
    await page.getByText('Read').click();
    expect(await read(page, 'bounds')).toBe('0/0');
  });
});

registerReveals(publish, visit, settled);
registerTruncation(publish, visit, settled, build);

test('a context menu can run an action without taking the browser menu', async () => {
  const html = publish('context-menu', `component App:
  state count = 0
  action note:
    count = count + 1
  view:
    column:
      text "Menu" contextmenu=note testId="menu"
      text count.toString() testId="count"
`, false);
  expect(html).not.toContain('function pointerPayload');
  expect(html).not.toContain('setPointerCapture');
  await visit(html, async (page, url) => {
    await page.goto(url.href);
    const menu = page.getByTestId('menu');
    await menu.click();
    expect(await read(page, 'count')).toBe('0');
    await menu.evaluate(n => n.addEventListener('contextmenu', e => {globalThis.menuEvent = e;}, {capture: true, once: true}));
    await menu.click({button: 'right'});
    expect(await read(page, 'count')).toBe('1');
    expect(await page.evaluate(() => globalThis.menuEvent.defaultPrevented)).toBe(false);
  });
});

test('captured pointers stay on the pressed row and finish once', async () => {
  const html = publish('pointer-rows', readFileSync(new URL('./fixtures/pointer-rows.contract', import.meta.url), 'utf8'), false);
  await visit(html, async (page, url) => {
    await page.goto(url.href);
    const row = page.getByRole('button').last();
    await page.evaluate(() => {
      document.addEventListener('contextmenu', e => { globalThis.menuEvent = e; }, {capture: true, once: true});
    });
    await row.click({button: 'right'});
    expect(await read(page, 'sample')).toBe('1/mouse/2');
    expect(await page.evaluate(() => globalThis.menuEvent.defaultPrevented)).toBe(true);
    const node = await row.elementHandle();
    const { x, y } = await row.boundingBox();
    const border = await row.evaluate(n => n.clientLeft);
    await page.mouse.move(x + border + 10, y + 20);
    expect(await read(page, 'sample')).toBe('mouse/0/10');
    await page.mouse.down();
    await page.keyboard.down('Shift');
    await page.mouse.move(x + border + 130, y + 20);
    await page.keyboard.up('Shift');
    await node.evaluate(n => n.dispatchEvent(new PointerEvent('pointermove', { pointerId: 23 })));
    expect(await read(page, 'sample')).toBe('mouse/1/130/shift');
    await page.mouse.move(x + 10, y + 20);
    await page.mouse.up();
    expect(await read(page, 'counts')).toBe('1/1/0');
    await row.click();
    expect(await read(page, 'counts')).toBe('2/2/1');
    await page.mouse.down();
    await page.mouse.move(x + 12, y + 20);
    await page.mouse.move(x + 14, y + 20);
    expect(await node.evaluate(n => n.hasPointerCapture(1))).toBe(true);
    await node.evaluate(n => n.releasePointerCapture(1));
    await page.mouse.move(x + 18, y + 20);
    expect(await read(page, 'counts')).toBe('3/3/1');
    await page.mouse.up();
    expect(await read(page, 'counts')).toBe('3/3/1');
    await row.press('Space');
    expect(await read(page, 'counts')).toBe('3/3/2');
    await page.mouse.down();
    await node.evaluate(n => n.dispatchEvent(new PointerEvent('pointercancel', { pointerId: 1 })));
    await page.mouse.up();
    expect(await read(page, 'counts')).toBe('4/4/2');
    await page.mouse.down();
    await page.getByText('Remove').evaluate(n => n.click());
    await page.mouse.up();
    expect(await node.evaluate(n => n.isConnected)).toBe(false);
    await row.click();
    expect(await read(page, 'counts')).toBe('6/5/3');

    const hold = await page.getByRole('button', { name: 'Hold' }).boundingBox();
    const cdp = await page.context().newCDPSession(page);
    const point = { x: hold.x + 40, y: hold.y + 20 };
    for (const [type, counts] of [['touchCancel', '7/6/3'], ['touchEnd', '8/7/4']]) {
      await cdp.send('Input.dispatchTouchEvent', { type: 'touchStart', touchPoints: [point] });
      await cdp.send('Input.dispatchTouchEvent', { type, touchPoints: [] });
      expect(await read(page, 'counts')).toBe(counts);
    }
  });
});

}
