import { expect } from 'bun:test';
import { once } from './differential.mjs';

// The root of the row and the style of its list. Each row takes 96 px.
const id = 'id=`row-${position - prepended}` testId=`row-${position - prepended}`';
const text = '\n                text `Row ${position - prepended}`\n';
const roots = new Map([
  ['-link-root', ['link href="/detail" height=96 ' + id + ':' + text, '']],
  ['-image-root', ['image "/row.svg" alt=`Row ${position - prepended}` width=60 height=96 ' + id + '\n', '']],
  ['-late-image-root', ['image `/row.svg?row=${position - prepended}` alt="" width=60 ' + id + '\n', '']],
  ['-retried-image-root', ['image `/row.svg?row=${position - prepended}&rows=${count}` alt="" width=60 ' + id + '\n', '']],
  ['-clipped-image-root', ['row height=(position - prepended == 1 ? 0 : 96) overflow="hidden" ' + id + ':\n' +
    '                image `/row.svg?row=${position - prepended}` alt="" width=60 height=96\n', '']],
  ['-hidden-image-root', ['row height=(position - prepended == 1 ? "auto" : "96px") ' + id + ':\n' +
    '                image `/row.svg?row=${position - prepended}` alt="" loading="lazy" display=(position - prepended == 1 ? "none" : "block")\n', '']],
  ['-button-root', ['button press=pick(position) height=96 ' + id + ':' + text, '']],
  ['-margin-root-baked', ['row height=80 margin-top=8 margin-bottom=8 ' + id + ':' + text, ' border-width=1 border-style="solid"']],
  ['-limit-root', ['row min-height=96 ' + id + ':' + text, '']],
]);
export const rootSelections = [...roots.keys()];
const reportKey = new Set(['-link-root', '-button-root', '-image-root']);

export function rootSource(source, selection) {
  if (!roots.has(selection)) return source;
  const [row, list] = roots.get(selection);
  source = once(source, source.slice(source.indexOf('row height=96 gap=8')), row);
  if (reportKey.has(selection)) {
    source = once(source, '  action fill', `  state first = "none"
  action moved(x: number, y: number, e: ScrollEvent):
    match e.firstVisibleKey:
      some(key):
        first = key
      none:
        first = "none"
  action fill`);
    source = once(source, '            text `${edges}`', '            text first testId="first"\n            text `${edges}`');
    source = once(source, ' reachend=reached', ' scroll=moved reachend=reached');
  }
  return once(source, ' testId="list":', list + ' testId="list":');
}

export function registerRoots(test, withPage, { fill, frames, mounted, scroll }) {
  for (const selection of rootSelections) for (const port of ['document', 'element']) for (const mode of ['release', 'development']) {
    test(port + ' ' + mode + selection + ' mounts one row on each line near the viewport', () => withPage(port, mode, async page => {
      await fill(page, 84);
      await scroll(page, port, 960);
      await frames(page);
      const near = await mounted(page);
      expect(near).toContain(10);
      expect(near.length, 'rows near the viewport').toBeLessThan(14);
      if (reportKey.has(selection)) expect(await page.getByTestId('first').textContent()).toBe('10');
      const { width, rows } = await page.evaluate(() => ({
        width: document.querySelector('[data-testid=list]').clientWidth,
        rows: Array.from(document.querySelectorAll('[data-testid^=row-]'), row => {
          const { top, width } = row.getBoundingClientRect();
          return { top, width };
        }),
      }));
      for (const [i, row] of rows.slice(1).entries()) expect(row.top - rows[i].top, 'the next row starts below').toBeCloseTo(96, 0);
      if (selection === '-link-root') expect(rows[0].width, 'a link fills its row').toBeCloseTo(width, 0);
    }, selection));
  }
  for (const mode of ['release', 'development']) {
    test(mode + '-hidden-image-root gives no space to a row whose image is hidden', () => withPage('element', mode, async page => {
      await page.route('**/row.svg?row=*', () => {});
      await fill(page, 84);
      await frames(page);
      expect(await mounted(page), 'row 1 takes no space before any image loads').toEqual([0, 1, 2, 3, 4, 5, 6, 7]);
    }, '-hidden-image-root'));
  }
  for (const mode of ['release', 'development']) for (const selection of ['-late-image-root', '-clipped-image-root']) {
    test(mode + selection + ' keeps the estimate of a row until its image loads or fails', () => withPage('element', mode, async page => {
      const held = Promise.withResolvers();
      await page.route('**/row.svg?row=*', async route => {
        await held.promise;
        if (selection === '-late-image-root' && route.request().url().endsWith('?row=1')) return route.abort();
        return route.continue();
      });
      await fill(page, 84);
      await frames(page);
      expect(await mounted(page), 'rows that wait for their images').toEqual([0, 1, 2, 3, 4, 5, 6]);
      held.resolve();
      // Row 1 takes no space, because its image failed or its own height hides it.
      await page.waitForFunction(() => {
        const [first, , third] = Array.from(document.querySelectorAll('[data-testid^=row-]'), row => row.getBoundingClientRect().top);
        return Math.round(third - first) === 96;
      });
      await frames(page);
      expect(await mounted(page), 'rows after the images').toEqual([0, 1, 2, 3, 4, 5, 6, 7]);
    }, selection));
  }
  for (const mode of ['release', 'development']) {
    test(mode + '-retried-image-root shows its first rows when their images load after all failed', () => withPage('element', mode, async page => {
      // More failures than pixels in the port must still allow the first key to recover.
      await page.addStyleTag({ content: '[data-testid=list]{height:48px!important}' });
      const failed = new Set(), all = Promise.withResolvers();
      await page.route('**/row.svg?row=*', route => {
        const { searchParams } = new URL(route.request().url()), row = searchParams.get('row');
        if (searchParams.get('rows') !== '84' && Number(row) < 20) return route.continue();
        if (failed.add(row).size === 84) all.resolve();
        return route.abort();
      });
      await fill(page, 84);
      await all.promise;
      await page.waitForFunction(() => document.querySelector('[data-k=window-rail]').offsetHeight === 0);
      const empty = await mounted(page);
      // Only the first 20 addresses recover. All their rows have left the window.
      await page.evaluate(() => document.querySelector('[data-testid=append]').click());
      await page.waitForFunction(() => document.querySelector('[data-testid=row-0]')?.offsetHeight === 96, null, { timeout: 5000 });
      await frames(page);
      expect(await mounted(page)).toEqual([0, 1, 2]);
      expect(empty.length, 'failed images stay within the mounted band').toBeLessThan(5);
    }, '-retried-image-root'));
  }
}
