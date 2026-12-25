import { expect, test } from 'bun:test';

export function largePageTests(publish, inBrowsers, fixtures) {
  test('a mode change reaches every element of a large page', async () => {
    await publish('large_page_publications');
    await inBrowsers(async (browser, engine) => {
      for (const kind of ['window', 'pin']) for (const dev of [false, true]) {
        const page = await browser.newPage();
        try {
          const errors = [];
          page.on('pageerror', error => errors.push(error.message));
          await page.goto(new URL(`large-${kind}-${dev}/`, fixtures().server.url).href);
          const read = () => page.evaluate(() => {
            const node = id => document.querySelector(`[data-testid=${id}]`);
            const inner = getComputedStyle(node('inner'));
            return [node('count').textContent, inner.rowGap, inner.color, getComputedStyle(node('deep')).paddingTop];
          });
          const readings = [await read()];
          for (const id of ['add', 'flip', 'add']) {
            await page.getByTestId(id).click();
            readings.push(await read());
          }
          console.log(engine, kind, dev, 'large page', JSON.stringify(readings));
          expect(errors).toEqual([]);
          const compact = ['4px', 'rgb(17, 34, 51)', '4px'], roomy = ['8px', 'rgb(170, 187, 204)', '8px'];
          expect(readings).toEqual([['0', ...compact], ['1', ...compact], ['1', ...roomy], ['2', ...roomy]]);
        } finally {
          await page.close();
        }
      }
    });
  }, 120000);
}
