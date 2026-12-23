import { expect } from 'bun:test';
import { once } from './differential.mjs';

// Rows near the scroll target take 96 px. Some image cases collapse row 1.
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
  ['-child-margin-root-baked', ['link href="/detail" aria-label="Open" ' + id + ':\n' +
    '                view height=80 margin-block=8\n', '']],
  ['-markdown-root', ['text "[Open](/detail)" markup="markdown" user-select="none" min-height=96 ' + id + '\n', '']],
  ['-shared-root', ['row min-height=96 ' + id + ':\n                Card(n=position, pick=pick)\n', '']],
  ['-limit-root', ['row min-height=96 ' + id + ':' + text, '']],
]);
const retry = 'image `/row.svg?row=${position}&try=${picked}` alt="" loading="eager" width=60';
const nested = 'view display="block" min-height=0 ' + id + ':\n                ' + retry + ' display="block"';
const variants = new Map([
  ['-nested-retry', nested],
  ['-throwing-retry', nested + '\n                for n in range(position == 0 && count > 84 && picked != 1 ? -1 : 0) key=n:\n                  text n.toString()'],
  ['-remount-retry', retry + ' ' + id],
  ['-visit-retry', retry.replace('&try=', '&visit=${top(nav).name}&try=') + ' ' + id],
  ['-queued-retry', retry + ' ' + id],
  ['-sized-images', 'row min-height=96 ' + id + ':\n                image `/row.svg?row=${position}` alt="" width=60 height=48 loading="eager"'],
]);
export const rootSelections = [...roots.keys(), ...variants.keys()];
const reportKey = new Set(['-link-root', '-button-root', '-image-root']);

export function rootSource(source, selection) {
  if (variants.has(selection)) {
    const list = source.slice(source.indexOf('          list virtualized'), source.indexOf('row height=96 gap=8'));
    source = source.slice(0, source.indexOf(list)) + list + variants.get(selection) + '\n';
    if (selection === '-sized-images') {
      return source + list.replace('testId="list"', 'testId="second"') + 'row min-height=96:\n                text position.toString()\n';
    }
    source = once(source, 'button press=divide(0) testId="refuse"', 'button press=pick(1) testId="retry"');
    if (selection === '-nested-retry') {
      source = once(source, 'for position in', 'for position, index in');
      source = once(source, 'row=${position}', 'row=${index}');
    }
    if (selection === '-nested-retry' || selection === '-throwing-retry') return once(source, 'key=position - prepended', 'key=position');
    if (selection === '-remount-retry') {
      source = once(source, 'text "Details" testId="detail"', 'button "Retry" press=pick(1) testId="detail"');
      return once(source, 'button press=append', 'link "Open" href="/detail" testId="open"\n            button press=append');
    }
    if (selection === '-visit-retry') {
      const body = source.slice(source.indexOf('      else:\n        column'));
      source = once(source, body, body.split('\n').slice(1).map(line => line.slice(2)).join('\n'));
      source = once(source, '          button press=append', '          link "Open" href="/detail" testId="open"\n          button press=append');
    }
    return source;
  }
  if (!roots.has(selection)) return source;
  const [row, list] = roots.get(selection);
  source = once(source, source.slice(source.indexOf('row height=96 gap=8')), row);
  if (selection === '-button-root' || selection === '-shared-root') {
    source = once(source, 'text `${edges}` testId="edges"', 'text `${edges}` testId="edges"\n            text `${picked}` testId="selected"');
  }
  if (selection === '-shared-root') {
    source = once(source, '            text `${picked}`', '            Card(n=-1, pick=pick)\n            Card(n=-2, pick=pick)\n            text `${picked}`');
    source += `
component Card(n: number, pick: action(number)):
  view:
    button press=pick(n):
      text n.toString() user-select="none"
`;
  }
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

export function registerRoots(test, withPage, { changeDocument, fill, frames, mounted, scroll }) {
  for (const selection of roots.keys()) for (const port of ['document', 'element']) for (const mode of ['release', 'development']) {
    test(port + ' ' + mode + selection + ' mounts one row on each line near the viewport', () => withPage(port, mode, async page => {
      if (!selection.endsWith('-baked')) await fill(page, 84);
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
  for (const port of ['document', 'element']) for (const mode of ['release', 'development']) {
    test(port + ' ' + mode + '-hidden-image-root gives no space to a row whose image is hidden', () => withPage(port, mode, async page => {
      await page.route('**/row.svg?row=*', () => {});
      await fill(page, 84);
      await frames(page);
      expect(await mounted(page), 'row 1 takes no space before any image loads').toEqual([0, 1, 2, 3, 4, 5, 6, 7]);
    }, '-hidden-image-root'));
  }
  for (const port of ['document', 'element']) for (const mode of ['release', 'development']) for (const selection of ['-late-image-root', '-clipped-image-root']) {
    test(port + ' ' + mode + selection + ' keeps the estimate of a row until its image loads or fails', () => withPage(port, mode, async page => {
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
  for (const selection of ['-link-root', '-button-root', '-markdown-root', '-shared-root']) {
    test(selection + ' keeps focus off screen and activates the visible row', () => withPage('element', 'release', async page => {
      const target = i => {
        const row = page.getByTestId('row-' + i);
        if (selection === '-shared-root') return row.locator('button');
        if (selection === '-markdown-root') return row.locator('a');
        return row;
      };
      await fill(page, 84);
      await target(2).focus();
      await scroll(page, 'element', 40 * 96);
      await target(40).waitFor();
      expect(await mounted(page)).not.toContain(3);
      expect(await page.evaluate(() => document.activeElement.closest('[data-testid^=row-]')?.dataset.testid)).toBe('row-2');
      await target(40).click();
      if (selection === '-button-root' || selection === '-shared-root') {
        await page.getByTestId('selected').filter({ hasText: '40' }).waitFor();
      } else await page.getByTestId('detail').waitFor();
    }, selection));
  }
  test('sized images leave measured rows alone and only their list listens', () => withPage('element', 'development', async page => {
    const held = Promise.withResolvers();
    await page.route('**/row.svg?row=*', async route => {
      await held.promise;
      await route.continue();
    });
    const work = () => page.getByTestId('list').evaluate(list => list.windowRowWork.measurements);
    await fill(page, 84);
    await frames(page);
    const before = await work();
    held.resolve();
    await page.waitForFunction(() => document.images.length && [...document.images].every(img => img.complete));
    await frames(page);
    expect(await work()).toBe(before);
    expect(await page.evaluate(() => window.listListeners)).not.toContain('second');
  }, '-sized-images', () => {
    const listen = EventTarget.prototype.addEventListener;
    window.listListeners = [];
    EventTarget.prototype.addEventListener = function (type, ...args) {
      if (this.dataset?.k === 'window-rail' && ['load', 'error'].includes(type)) window.listListeners.push(this.parentElement.dataset.testid);
      return listen.call(this, type, ...args);
    };
  }));
  test('a prepend cannot remeasure another key while its slot still has the old index', () => {
    // Defer the keyed patch to the next frame, leaving row 83 in the slot for row 71.
    changeDocument('element-release-queued-retry', '-prepend', html =>
      once(once(html, 'windowPatchBand(state,rows,keys);', '{}'),
        'const measure=slot=>{', 'const measure=slot=>{window.measured?.push(slot.firstElementChild.dataset.testid);'));
    return withPage('element', 'release', async page => {
      await page.route('**/row.svg?row=*', route => route.abort());
      await fill(page, 84);
      await page.waitForFunction(() => document.querySelector('[data-testid=row-83]') &&
        document.querySelector('[data-k=window-rail]').offsetHeight === 0);
      await page.evaluate(() => {
        window.measured = [];
        document.querySelector('[data-testid=prepend]').click();
      });
      await frames(page);
      expect(await page.evaluate(() => window.measured)).not.toContain('row-83');
    }, '-queued-retry-prepend');
  });
  for (const selection of ['-visit-retry', '-remount-retry', '-nested-retry', '-throwing-retry', '-queued-retry']) {
    const back = selection === '-visit-retry' || selection === '-remount-retry';
    const check = async page => {
      await page.addStyleTag({ content: '[data-testid=list]{height:48px!important}' });
      await page.route('**/row.svg?row=*', route =>
        route.request().url().endsWith('&try=1') ? route.continue() : route.abort());
      await fill(page, 84);
      const rail = () => page.locator('[data-k=window-rail]').evaluate(node => node.offsetHeight);
      await page.waitForFunction(() => document.querySelector('[data-testid=row-83]') &&
        document.querySelector('[data-k=window-rail]').offsetHeight === 0);
      const click = id => page.getByTestId(id).evaluate(node => node.click());
      if (back) {
        await click('open');
        await page.getByTestId('detail').waitFor();
        if (selection === '-remount-retry') {
          await page.getByTestId('list').waitFor({ state: 'detached' });
          await click('detail');
        } else {
          await click('retry');
          await page.waitForFunction(() => document.querySelector('[data-testid=row-0]')?.offsetHeight === 96);
        }
        await page.goBack();
        await page.getByTestId('detail').waitFor({ state: 'detached' });
      } else if (selection !== '-queued-retry') {
        const before = await page.evaluate(() => window.firstBuilds);
        await click('append');
        await frames(page);
        expect(await rail(), 'only the 12 new rows need estimates').toBeLessThanOrEqual(12 * 96);
        if (selection === '-nested-retry') {
          expect(before).toBeGreaterThan(0);
          expect(await page.evaluate(() => window.firstBuilds), 'append leaves the first failed row unrealized').toBe(before);
        }
        await click('retry');
      } else {
        // Deliver a zero for the last slot between the append and the next placement.
        await page.evaluate(() => new Promise(done => requestAnimationFrame(() => {
          requestAnimationFrame(() => { document.querySelector('[data-testid=retry]').click(); done(); });
          document.querySelector('[data-testid=append]').click();
          document.querySelector('[data-testid=row-83]').parentElement.style.width = '99%';
        })));
      }
      await frames(page);
      expect(await rail()).toBe((back ? 84 : 96) * 96);
      expect(await mounted(page)).toEqual([0, 1, 2]);
    };
    test(selection + ' restores only rows with changed image sources', () => {
      if (selection !== '-nested-retry') return withPage('element', 'release', check, selection);
      changeDocument('element-release' + selection, '-count', html =>
        once(html, 'row._r=w.emit(', 'if(row._i===0)window.firstBuilds=(window.firstBuilds||0)+1;row._r=w.emit('));
      return withPage('element', 'release', check, selection + '-count');
    });
  }
}
