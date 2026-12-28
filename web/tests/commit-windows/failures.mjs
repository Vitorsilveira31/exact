import {expect, test} from 'bun:test';

export function failureTests(modes, failurePage, developmentVerdict, press, settled) {
for (const mode of modes) {
  test('failure preparation restores the local/' + mode, async () => {
    for (const seed of [undefined, 'never-restore']) {
      await failurePage('failure-local', mode, async (page, reply, refusal) => {
        await reply(0, '/read', 500);
        await refusal();
        expect(await page.getByTestId('local').count()).toBe(0);
        developmentVerdict(mode, await press(page, 'recover'), seed ? 'CommitRefused' : 'Accepted');
        expect(await page.getByTestId('local').allTextContents()).toEqual(seed ? [] : ['1']);
      }, seed);
    }
  });

  test('failure preparation restores the late slot/' + mode, async () => {
    for (const seed of [undefined, 'never-restore']) {
      await failurePage('failure-late', mode, async (page, reply, refusal) => {
        await reply(0, '/read', 500);
        const failed = await refusal();
        developmentVerdict(mode, await press(page, 'stop'), 'Accepted');
        developmentVerdict(mode, await press(page, 'retry'), 'Accepted');
        await reply(1, '/read', 200, true);
        await settled(page);
        expect(await page.getByTestId('late').textContent()).toBe(seed ? 'placeholder' : 'loaded');
        expect(failed.late).toEqual(seed ? [true, 'placeholder'] : [false, null]);
      }, seed);
    }
  });

  test('failure preparation restores the kept draft before a history stamp/' + mode, async () => {
    for (const seed of [undefined, 'never-restore']) {
      await failurePage('failure-kept', mode, async (page, reply, refusal) => {
        const history = () => page.evaluate(() => Object.values(navigation.currentEntry.getState().kept).flat());
        expect(await history()).toEqual([]);
        await reply(0, '/read', 500);
        await refusal();
        expect(await history()).toEqual([]);
        developmentVerdict(mode, await press(page, 'recover'), 'Accepted');
        expect(await page.getByTestId('draft').count()).toBe(0);
        expect(await history()).toEqual(seed ? ['uncommitted draft'] : []);
      }, seed);
    }
  });

  test('failure preparation restores keyed members and families/' + mode, async () => {
    for (const seed of [undefined, 'never-restore']) {
      await failurePage('failure-keyed', mode, async (page, reply, refusal, requests) => {
        await reply(0, '/read/one', 500);
        const failed = await refusal();
        const expected = structuredClone(failed.before);
        expect(expected).toHaveLength(4);
        expect(expected[0].members).toEqual([2]);
        expect(expected[1].members).toEqual([3]);
        const spent = {failed: true, pending: false, failure: ['error', 'RangeCount', '']};
        Object.assign(expected[0], spent);
        Object.assign(expected[2], spent, {active: false});
        if (seed) {
          expect(failed.after[1]).toMatchObject({failed: false, pending: true});
          expect(failed.after[3]).toMatchObject({enabled: true, active: true});
          expect(failed.after).not.toEqual(expected);
        } else {
          expect(failed.after).toEqual(expected);
        }
        await settled(page);
        expect(requests.map(r => r.path)).toEqual(['/read/one']);
        expect(await page.getByTestId('second').textContent()).toBe('false');
      }, seed);
    }
  });

  test('failure preparation clears the mutation refresh before the next turn/' + mode, async () => {
    await failurePage('failure-refresh', mode, async (page, reply, refusal, requests, requested) => {
      await reply(0, '/read/one', 200, true);
      await settled(page);
      developmentVerdict(mode, await press(page, 'save'), 'Accepted');
      await requested(1);
      expect(await page.getByTestId('pending').textContent()).toBe('true');
      await reply(1, '/write/one', 500);
      const failed = await refusal();
      expect(failed.pending).toEqual([false]);
      expect(failed.forced).toEqual([]);
      expect(failed.after).toEqual(failed.before);
      developmentVerdict(mode, await press(page, 'recover'), 'Accepted');
      expect(await page.getByTestId('pending').textContent()).toBe('false');
      await settled(page);
      expect(requests.map(r => r.path)).toEqual(['/read/one', '/write/one']);
      developmentVerdict(mode, await press(page, 'refresh'), 'Accepted');
      await requested(2);
      expect(requests.map(r => r.path)).toEqual(['/read/one', '/write/one', '/read/one']);
      await reply(2, '/read/one', 200, true);
    });
  });
}


for (const mode of modes) {
  test('failure preparation restores viewport range records/' + mode, async () => {
    const seeds = [undefined, 'no-viewport-frame', 'leak-window'];
    if (mode === 'development') seeds.push('extra-viewport-frame');
    for (const size of [8, 64]) for (const seed of seeds) {
      await failurePage('failure-viewport', mode, async (page, reply, refusal) => {
        if (size === 64) developmentVerdict(mode, await press(page, 'expand'), 'Accepted');
        expect(await page.getByTestId('stable-row').count()).toBe(size);
        const window = page.getByTestId('windowed');
        await window.evaluate(node => { node.scrollTop = 76; });
        const snapshot = () => window.evaluate(node => ({
          extent:node.scrollHeight, scroll:node.scrollTop,
          rows:[...node.querySelectorAll('[data-testid^=window-row-]')].map(row=>[
            row.dataset.testid,row.getBoundingClientRect().top-node.getBoundingClientRect().top
          ]),
        }));
        await page.waitForFunction(() => new Promise(resolve => requestAnimationFrame(
          () => requestAnimationFrame(() => requestAnimationFrame(() => resolve(true))))));
        const before = await snapshot();
        expect(before.rows.length).toBeGreaterThan(0);
        expect(before.rows.length).toBeLessThan(size);
        if (mode === 'development') await page.evaluate(() => countViewport());
        await reply(0, '/read', 500);
        const failed = await refusal();
        expect(failed.sameRegions).toBe(seed !== 'no-viewport-frame');
        expect(failed.sameMeasurements).toBe(true);
        expect(failed.measured).toBeGreaterThan(0);
        expect(JSON.stringify(await snapshot()) === JSON.stringify(before)).toBe(seed !== 'leak-window');
        if (mode === 'development') {
          const {frames, writes, ms} = failed.counts;
          expect(frames).toBe(seed === 'extra-viewport-frame' ? 3 : seed === 'no-viewport-frame' ? 1 : 2);
          expect(writes).toBe(2);
          console.info('FAILURE_VIEWPORT', {size, seed, frames, writes, ms});
        }
        expect(await page.getByTestId('row').allTextContents()).toEqual(['ready']);
        developmentVerdict(mode, await press(page, 'recover'), 'Accepted');
        expect(await page.getByTestId('row').allTextContents()).toEqual(['failed']);
        expect(await page.getByTestId('stable-row').count()).toBe(size);
      }, seed);
    }
  }, 10000);

  test('failure preparation late slot keeps its normal startup value/' + mode, async () => {
    await failurePage('failure-late', mode, async (page, reply) => {
      expect(await page.getByTestId('late').textContent()).toBe('placeholder');
      await reply(0, '/read', 200, true);
      await page.waitForFunction(() => probe.by('resource')?.textContent === 'Loaded');
      expect(await page.getByTestId('late').textContent()).toBe('placeholder');
    }, 'native');
  });
}
}
