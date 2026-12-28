import {expect} from 'bun:test';

const settled = page => page.evaluate(() => new Promise(resolve =>
  requestAnimationFrame(() => requestAnimationFrame(resolve))));
const press = (page, id) => page.evaluate(id => probe.press(id), id);

async function ready(page, url, id = 'reveal') {
  await page.goto(url);
  await page.waitForFunction(id => !!probe.by(id)?.onclick, id);
}

const hold = 'if(dialogBusy){dialogBusy.push(body);return;}';
const cache = 'if(cacheUndo){queueMicrotask(()=>turn(body));return;}';
const scope = 'routeSeen=scopeNew();';
const replay = 'if(due)for(const body of due)queueMicrotask(()=>turn(body));';

export function dialogStaging(addCase, todo) {
  const add = (name, fixture, run, seed) => {
    addCase('dialog staging ' + name, fixture, run);
    addCase('dialog staging ' + name + ' (seed)', fixture, run, undefined, seed);
  };

  add('discards preparation and restoration focus actions', 'dialog-cache', async (page, url, mode) => {
    await ready(page, url);
    await press(page, 'other');
    await page.waitForURL('**/other');

    const snapshot = () => page.evaluate(() => ({
      active: document.activeElement.dataset.testid,
      first: probe.by('first').open,
      second: probe.by('second').open,
      opened: probe.by('opened').textContent,
      restored: probe.by('restored').textContent,
    }));
    const panes = await page.getByTestId('pane').evaluateAll(panes =>
      panes.map(pane => [pane.textContent, pane.inert]));
    expect(panes).toEqual([['list', true], ['other', false]]);
    await page.evaluate(() => {
      const first = probe.by('first'), native = first.showModal;
      const child = probe.by('child'), opener = probe.by('opener');
      child.addEventListener('focus', () => probe.faults.push('child focused'));
      opener.focus();
      opener.addEventListener('focus', () => probe.faults.push('opener restored'));
      first.showModal = function () {
        first.showModal = native;
        native.call(this);
        throw new DOMException('Refuse after opening', 'InvalidStateError');
      };
    });
    const before = await snapshot();
    expect(before).toEqual({active: 'opener', first: false, second: false, opened: '0', restored: '1'});
    const verdict = await press(page, 'reveal');
    if (mode === 'development') expect(verdict).toBe('CommitRefused');
    await settled(page);
    const refused = await snapshot();
    const faults = await page.evaluate(() => [...probe.faults]);
    expect(faults).toEqual(['child focused', 'opener restored']);
    expect(await page.evaluate(() => probe.errors)).toEqual([]);

    // The same native opening can accept and deliver the focus action once.
    if (refused.second) await page.evaluate(() => probe.by('second').close());
    await press(page, 'reveal');
    await settled(page);
    const accepted = await snapshot();
    return {
      before: {refused: before, accepted: {active: 'second', first: true, second: true, opened: '1', restored: '1'}},
      after: {refused, accepted},
      detail: {before, refused, accepted, faults},
    };
  }, {from: hold + cache, to: cache + hold, failures: ['accepted', 'refused']});

  async function keyedScope(page, url, mode) {
    const trace = [], work = [];
    for (const rows of [8, 64]) {
      await ready(page, url);
      expect(await page.getByTestId('marker').textContent()).toBe('/*cache.entry*/ /*events.after-dialog*/');
      if (rows === 64) await press(page, 'expand');
      expect(await page.getByTestId('row').count()).toBe(rows);
      await press(page, 'row');
      const first = await page.getByTestId('row').first().textContent();
      expect(first).toBe('1');
      const start = await page.evaluate(() => ({
        turns: document.body.turnWork?.turns, ms: performance.now(),
      }));
      const verdict = await press(page, 'reveal');
      if (mode === 'development') expect(verdict).toBe('Accepted');
      await settled(page);
      const measured = await page.evaluate(start => ({
        turns: document.body.turnWork?.turns - start.turns,
        ms: performance.now() - start.ms,
      }), start);
      work.push({rows, ...measured, turns: mode === 'development' ? measured.turns : null});
      const focused = await page.getByTestId('focused').textContent();
      expect(focused).toBe('1');
      expect(await page.evaluate(() => document.activeElement.dataset.testid)).toBe('child');
      const kept = await page.getByTestId('row').first().textContent();
      await page.evaluate(() => probe.by('dialog').close());
      await press(page, 'row');
      await settled(page);
      trace.push([rows, kept, await page.getByTestId('row').first().textContent()]);
    }
    expect(await page.evaluate(() => probe.errors)).toEqual([]);
    return {
      before: {trace: [[8, '1', '2'], [64, '1', '2']]},
      after: {trace},
      extra: {work: mode === 'release' || work.every(row => row.turns === 3)},
      detail: {trace, work},
    };
  }
  add('keeps the live keyed scope', 'dialog-scope', keyedScope,
    {from: hold + scope, to: scope + hold, failures: ['trace']});
  addCase('dialog staging detects an extra turn', 'dialog-scope', keyedScope, ['development'], {
    from: replay, to: replay + 'if(due)queueMicrotask(()=>turn(()=>{}));', failures: ['work'],
  });

  async function boundRows(page, url) {
    await ready(page, url, 'ask');
    const read = () => page.getByTestId('result').textContent();
    const ask = async () => {
      await press(page, 'ask');
      expect(await page.getByTestId('remove').evaluate(n => n.matches(':modal'))).toBe(true);
    };
    const close = async id => {
      await page.evaluate(() => {
        probe.closed = new Promise(resolve => probe.by('remove').addEventListener('close', () => resolve(), {once: true}));
      });
      if (id === 'escape') await page.keyboard.press('Escape');
      else await page.evaluate(id => probe.by(id).click(), id);
      await page.evaluate(() => probe.closed);
      return read();
    };
    await ask();
    await press(page, 'select');
    expect(await page.getByTestId('title').textContent()).toBe('Delete A?');
    const changed = await close('confirm');

    await ready(page, url, 'ask');
    await ask();
    await press(page, 'select');
    await press(page, 'external');
    expect(await page.getByTestId('remove').evaluate(n => n.matches(':modal'))).toBe(true);
    const removed = await close('confirm');

    await ready(page, url, 'ask');
    await ask();
    const cancelled = await close('cancel');
    await ask();
    await press(page, 'block');
    await page.evaluate(() => probe.by('remove').requestClose());
    const prevented = await read();
    const escaped = await close('escape');
    await ask();
    const replace = confirmed => page.evaluate(async confirmed => {
      const dialog = probe.by('remove');
      const events = [];
      const closed = new Promise(resolve => dialog.addEventListener('close', () => {
        events.push(probe.by('result').textContent);
        if (events.length === 2) resolve();
      }));
      if (confirmed) probe.press('confirm');
      probe.press('replace');
      if (!dialog.matches(':modal') || probe.by('title').textContent !== 'Delete B?') throw Error('Expected fresh B');
      probe.by('cancel').click();
      await closed;
      return events;
    }, confirmed);
    const replaced = await replace(false);
    await ask();
    const retired = await replace(true);
    await ask();
    const dismissed = await close('dismiss');
    expect(await page.evaluate(() => probe.errors)).toEqual([]);
    const after = {changed, removed, cancelled, prevented, escaped, replaced, retired, dismissed};
    return {
      before: {
        changed: 'B - B 1', removed: 'B - B 1', cancelled: 'A - AB 1', prevented: 'A A AB 1',
        escaped: 'A - AB 2', replaced: ['A B AB 2', 'A - AB 3'], retired: ['A B AB 3', 'A - AB 4'],
        dismissed: 'A - AB 4',
      },
      after, detail: after,
    };
  }
  addCase('dialog binding keeps the opening item', 'dialog-rows', boundRows);
  // In the close action s1 is selection, s2 is pending and d0 reads the saved ID.
  const finish = 'const $stores=[];if((!equal(s2,null))){';
  for (const [name, edit, failures] of [
    ['live selection', 'const d0=()=>s1;', ['changed', 'removed']],
    ['early clearing', 's2=null;', ['changed']],
  ]) {
    addCase('dialog binding detects ' + name, 'dialog-rows', boundRows, undefined, {
      from: finish, to: finish + edit, failures,
    });
  }
  addCase('dialog binding detects a stale close', 'dialog-rows', boundRows, undefined, {
    from: 'if(pending&&--pending)return;', to: '', failures: ['replaced', 'retired'],
  });

  const openAfresh = async (page, url) => {
    await ready(page, url, 'ask');
    const state = () => page.evaluate(() => [probe.by('remove').matches(':modal'),
      probe.by('result').textContent, document.activeElement.dataset.testid]);
    // Asked items appear in the result once their close action has run.
    const cancel = async asked => {
      await page.evaluate(() => probe.by('cancel').click());
      await page.waitForFunction(n => probe.by('result').textContent.split(' ')[1].length === n, asked);
      return state();
    };
    await press(page, 'ask');
    const next = await cancel(1);
    // Without the second question, the next close action never runs.
    expect(next).toEqual([true, 'B A', 'cancel']);
    const last = await cancel(2);
    // A focused Delete button must not carry over to the next item.
    await press(page, 'ask');
    await page.evaluate(() => probe.by('confirm').focus());
    await press(page, 'replace');
    const replaced = await state();
    const ended = await cancel(3);
    // Dismissing starts the exit. The next item arrives before it ends.
    await press(page, 'ask');
    await page.evaluate(() => {
      probe.by('confirm').focus();
      probe.press('dismiss');
      if (!probe.by('remove').hasAttribute('data-exact-closing')) throw Error('Expected an exit');
      probe.press('replace');
    });
    const dismissed = await state();
    expect(await page.evaluate(() => probe.errors)).toEqual([]);
    const after = {next, last: last.slice(0, 2), replaced, ended: ended.slice(0, 2), dismissed};
    return {
      before: {
        next: [true, 'B A', 'cancel'], last: [false, '- AB'],
        replaced: [true, 'C AB', 'cancel'], ended: [false, '- ABC'],
        dismissed: [true, 'C ABC', 'cancel'],
      },
      after, detail: after,
    };
  };
  const buttonValue = async (page, url) => {
    await ready(page, url, 'ask');
    const shows = text => page.waitForFunction(text => probe.by('result').textContent === text, text);
    await press(page, 'ask');
    await page.getByTestId('always').click();
    await shows('B A+');
    await page.keyboard.press('Escape');
    await shows('- A+B');
    // A replacement arrives before the browser reports the close of C.
    await page.evaluate(() => {
      probe.press('replace');
      probe.by('always').click();
      probe.press('ask');
    });
    await shows('A A+B');
    await page.keyboard.press('Escape');
    await shows('B A+BA');
    expect(await page.evaluate(() => probe.errors)).toEqual([]);
    const after = {result: await page.getByTestId('result').textContent()};
    return {before: {result: 'B A+BA'}, after, detail: after};
  };
  addCase('dialog binding delivers the value of a button once', 'dialog-next', buttonValue);
  addCase('dialog binding opens each item afresh', 'dialog-next', openAfresh);
  addCase('dialog binding opens a mounted reference afresh', 'dialog-mounted', openAfresh);

  add('delivers focus before retired blur', 'dialog-order', async (page, url, mode) => {
    await ready(page, url);
    const result = await page.evaluate(async () => {
      const child = probe.by('child');
      let native = '';
      child.addEventListener('focus', () => native += 'F');
      child.addEventListener('blur', () => native += 'B');
      const verdict = probe.press('reveal');
      await new Promise(resolve => requestAnimationFrame(() => requestAnimationFrame(resolve)));
      return {verdict, native, log: probe.by('log').textContent,
        detached: !child.isConnected, open: probe.by('dialog').open};
    });
    if (mode === 'development') expect(result.verdict).toBe('Accepted');
    expect(result).toMatchObject({native: 'FB', detached: true, open: true});
    expect(await page.evaluate(() => probe.errors)).toEqual([]);
    return {before: {log: 'FB'}, after: {log: result.log}, detail: result};
  }, {from: replay + 'releaseBlur();', to: 'releaseBlur();' + replay, failures: ['log']});

  todo('a refused timer turn restores paint and the focused editor', 'dialog-clock', async (page, url, mode) => {
    await clock(page, url);
    await page.evaluate(() => { clockProbe.refusal = 'focus'; });
    const verdict = await press(page, 'reveal');
    if (mode === 'development') expect(verdict).toBe('Accepted');
    await settled(page);
    const focused = await page.getByTestId('focused').textContent();
    expect(await page.evaluate(() => clockProbe.attempts)).toEqual([
      [0, 30, '0', false], [0, 30, '1', true],
    ]);
    await ready(page, url);
    await page.evaluate(() => { clockProbe.refusal = 'outer'; });
    await page.getByTestId('editor').focus();
    await page.keyboard.insertText('typed draft');
    await page.evaluate(() => { probe.editor = probe.by('editor'); });
    const removed = await press(page, 'remove');
    if (mode === 'development') expect(removed).toBe('CommitRefused');
    await settled(page);
    const restored = await page.evaluate(() => ({
      same: probe.editor === probe.by('editor'),
      active: document.activeElement === probe.editor,
      value: probe.editor.value,
      open: probe.by('dialog').open,
    }));
    expect({focused, restored}).toEqual({
      focused: '0', restored: {same: true, active: true, value: 'typed draft', open: false},
    });
  });

  todo('a refused held focus action keeps the accepted opener timer', 'dialog-clock', async (page, url, mode) => {
    await clock(page, url);
    await page.evaluate(() => { clockProbe.refusal = 'focus'; });
    const verdict = await press(page, 'reveal');
    if (mode === 'development') expect(verdict).toBe('Accepted');
    await settled(page);
    expect(await page.evaluate(() => clockProbe.attempts)).toEqual([
      [0, 30, '0', false], [0, 30, '1', true],
    ]);
    await page.evaluate(() => clockProbe.advance(30));
    await settled(page);
    expect(await page.getByTestId('beats').textContent()).toBe('1');
  });
}

async function clock(page, url) {
  await page.addInitScript(() => {
    let now = 0, next = 0;
    const attempts = [], handles = new Map();
    globalThis.exactClock = {
      now: () => now,
      clear: handle => handles.delete(handle),
      set(callback, delay) {
        const focused = probe.by('focused').textContent;
        const rejects = clockProbe.refusal === 'outer' ||
          clockProbe.refusal === 'focus' && focused === '1';
        attempts.push([now, now + delay, focused, rejects]);
        if (rejects) throw Error('Timer arm refused');
        handles.set(++next, {at: now + delay, callback});
        return next;
      },
    };
    globalThis.clockProbe = {
      attempts,
      advance(time) {
        now = time;
        for (const [handle, timer] of [...handles]) if (timer.at <= now) {
          handles.delete(handle);
          timer.callback();
        }
      },
    };
  });
  await ready(page, url);
}
