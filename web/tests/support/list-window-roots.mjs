import { expect } from 'bun:test';
import { once } from './differential.mjs';

// The root of the row and the style of its list. Each row takes 96 px.
const id = 'id=`row-${position - prepended}` testId=`row-${position - prepended}`';
const text = '\n                text `Row ${position - prepended}`\n';
const roots = new Map([
  ['-link-root', ['link href="/detail" height=96 ' + id + ':' + text, '']],
  ['-image-root', ['image "/row.svg" alt=`Row ${position - prepended}` width=60 height=96 ' + id + '\n', '']],
  ['-button-root', ['button press=pick(position) height=96 ' + id + ':' + text, '']],
  ['-margin-root', ['row height=80 margin-top=8 margin-bottom=8 ' + id + ':' + text, ' border-width=1 border-style="solid"']],
  ['-limit-root', ['row min-height=96 ' + id + ':' + text, '']],
]);
export const rootSelections = [...roots.keys()];

export function rootSource(source, selection) {
  if (!roots.has(selection)) return source;
  const [row, list] = roots.get(selection);
  source = once(source, source.slice(source.indexOf('row height=96 gap=8')), row);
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
}
