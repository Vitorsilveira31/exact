import {expect} from 'bun:test';

const fixtures = ['leaving', 'leaving-large', 'leaving-viewport'];
const lost = ['draftNode', 'focus', 'pane', 'paneNode', 'popover', 'scroll', 'selection'];

// A sound of half a minute, so that no player reaches its end.
function silence() {
  const rate = 8000, bytes = rate * 30, wav = Buffer.alloc(44 + bytes, 128);
  wav.write('RIFF', 0);
  wav.writeUInt32LE(36 + bytes, 4);
  wav.write('WAVEfmt ', 8);
  wav.writeUInt32LE(16, 16);
  for (const [at, value] of [[20, 1], [22, 1], [32, 1], [34, 8]]) wav.writeUInt16LE(value, at);
  for (const at of [24, 28]) wav.writeUInt32LE(rate, at);
  wav.write('data', 36);
  wav.writeUInt32LE(bytes, 40);
  return wav;
}

/// A pane with a draft leaves in a turn whose last write throws. The refusal keeps the pane, and
/// later turns still remove it and bring it back.
export function leaving(add, {draft, recover, settled, developmentVerdict, modes}) {
  const run = async (page, url, mode) => {
    await page.goto(url);
    // The large page starts its script at the first press. This one changes nothing.
    await page.getByTestId('enter').click();
    await page.waitForFunction(() => !!probe.by('advance')?.onclick);
    await page.evaluate(() => probe.by('tip').showPopover());
    const before = await draft(page);
    const refuse = async () => {
      const verdict = await page.evaluate(() => {
        globalThis.pane ??= probe.by('pane');
        probe.onCountWrite(() => {
          probe.faults.push('count');
          throw Error('the last write failed');
        });
        return probe.press('leave');
      });
      developmentVerdict(mode, verdict, 'CommitRefused');
    };
    const kept = () => page.evaluate(() => ({
      pane: probe.by('pane') === pane,
      popover: !!probe.by('tip')?.matches(':popover-open'),
    }));
    await refuse();
    const after = await page.evaluate(() => probe.snapshot()), extra = await kept();
    const recovery = await recover(page, before);
    await refuse();
    expect(await page.evaluate(() => probe.faults)).toEqual(['count', 'count']);
    const shown = () => page.evaluate(() => ({
      panes: document.querySelectorAll('[data-testid=pane]').length,
      rows: [...document.querySelectorAll('[data-testid=stays]')].map(row => row.textContent),
      options: [...probe.by('choice').options].map(option => option.value).filter(Boolean),
      choice: probe.by('choice').value,
      draft: probe.by('draft')?.value,
    }));
    // The refused rows and the accepted ones have the same keys here.
    const moved = await page.evaluate(() => {
      const observer = new MutationObserver(() => {});
      observer.observe(document.body, {childList: true, subtree: true});
      probe.press('leave');
      const records = observer.takeRecords();
      observer.disconnect();
      const taken = new Set(records.flatMap(record => [...record.removedNodes]));
      return records.flatMap(record => [...record.addedNodes]).filter(node => taken.has(node)).length;
    });
    await settled(page);
    const left = await shown();
    await page.evaluate(() => probe.press('enter'));
    await settled(page);
    const entered = await shown();
    const agrees = (actual, expected) => JSON.stringify(actual) === JSON.stringify(expected);
    return {before, after, extra: {
      ...extra,
      recovery: recovery.fromSavedCount,
      moved: moved === 0,
      left: agrees(left, {panes: 0, rows: ['two'], options: ['b', 'c'], choice: 'c'}),
      entered: agrees(entered,
        {panes: 1, rows: ['one', 'two'], options: ['a', 'b'], choice: '', draft: 'typed draft'}),
    }, detail: {moved, left, entered}};
  };
  for (const fixture of fixtures) {
    const name = `a refused patch keeps the pane that leaves: ${fixture}`;
    add(name, fixture, run);
    add(name + ' rejects a removal by the refused patch', fixture, run, modes, {
      from: 'catch(error){for(let [node,parent]of gone)', to: 'catch(error){dropGone();for(let [node,parent]of gone)',
      // The others paint the pane again at once: for the blur of the draft or for the window's size.
      failures: fixture === 'leaving-large' ? [...lost, 'value'] : lost,
    });
  }
  add('a refused patch returns the pane to its list region', 'leaving-viewport', run, modes, {
    from: 'owner._slots?.set(key,node);', to: '',
    failures: ['draftNode', 'entered', 'left', 'pane', 'paneNode', 'popover', 'scroll', 'selection'],
  });
  // A popover leaves in a turn that throws as it makes the next row.
  const popover = async (page, url, mode) => {
    await page.goto(url);
    const link = page.getByTestId('link');
    if (await link.count()) await link.click();
    await page.waitForFunction(() => !!probe.by('leave')?.onclick);
    const verdict = await page.evaluate(() => {
      globalThis.tip = probe.by('tip2');
      tip.showPopover();
      const create = document.createElement;
      document.createElement = () => {
        document.createElement = create;
        probe.faults.push('row');
        throw Error('the last write failed');
      };
      return probe.press('leave');
    });
    developmentVerdict(mode, verdict, 'CommitRefused');
    expect(await page.evaluate(() => probe.faults)).toEqual(['row']);
    const kept = await page.evaluate(() => probe.by('tip2') === tip && tip.matches(':popover-open'));
    const shown = async id => {
      await page.evaluate(id => probe.press(id), id);
      await settled(page);
      return page.evaluate(() => !!probe.by('tip2'));
    };
    return {before: {}, after: {}, extra: {kept, left: !await shown('leave'), entered: await shown('enter')}};
  };
  // The page was opened at another route, whose document has nothing to keep.
  add('a refused patch keeps an open popover after a link', 'leaving-split', popover);
  const range = 'a refused patch keeps an open popover in a numbered loop';
  add(range, 'leaving-range', popover);
  // Development draws this loop with the ordinary walk.
  add(range + ' rejects a patch of its own', 'leaving-range', popover, ['release'], {
    from: 'patchHeld(parent,rows,true)', to: 'patch(parent,rows,true)', failures: ['kept'],
  });
  add(range + ' rejects nodes that leave as accepted', 'leaving-range', popover, ['release'], {
    from: 'gone.size?undefined:', to: '', failures: ['entered'],
  });
  // A control leaves in a turn that a later step refuses. It holds what no row describes.
  const controls = (name, fixture, ids, fault, go, turns = 1) => add(name, fixture, async (page, url, mode) => {
    await page.goto(url);
    await page.waitForFunction(() => !!probe.by('leave')?.onclick);
    const after = [], extra = {};
    for (const id of ids) {
      const control = page.getByTestId(id);
      if (!await control.count()) await page.evaluate(go ? () => probe.press('leave') : () => probe.press('enter'));
      if (await control.evaluate(node => node.localName === 'select')) await control.selectOption('two');
      else await control.fill('typed');
      await control.focus();
      await page.evaluate(id => { globalThis.control = probe.by(id); }, id);
      if (go) {
        await page.evaluate(fault);
        await go(page);
      } else {
        // All turns run before the next frame.
        const verdict = await page.evaluate(`${fault}; probe.press('leave');`.repeat(turns));
        developmentVerdict(mode, verdict, 'CommitRefused');
      }
      expect(await page.evaluate(() => probe.faults.splice(0))).toEqual(Array(turns).fill('step'));
      // A list draws its rows again in the next frame.
      await settled(page);
      after.push(await page.evaluate(id => ({
        node: probe.by(id) === control, value: control.value, focus: document.activeElement === control,
      }), id));
      await page.evaluate(id => probe.press(id), go ? 'enter' : 'leave');
      await settled(page);
      extra['left ' + id] = await page.evaluate(id => !control.isConnected && !probe.by(id), id);
      if (go) continue;
      await page.evaluate(() => probe.press('enter'));
      await page.getByTestId(id).waitFor();
      extra['entered ' + id] = await page.evaluate(id =>
        document.querySelectorAll(`[data-testid="${id}"]`).length === 1, id);
      await settled(page);
    }
    const value = fixture === 'leaving-route' ? 'two' : 'typed';
    return {before: {controls: ids.map(() => ({node: true, value, focus: true}))}, after: {controls: after}, extra};
  });
  const write = `probe.onCountWrite(() => { probe.faults.push('step'); throw Error('the last write failed'); })`;
  // Replaces a property of `owner`, so that its next write or call throws.
  const step = (owner, name, kind = 'value') => `(() => {
    const owner = ${owner}, was = Object.getOwnPropertyDescriptor(owner, '${name}');
    const refuse = () => {
      delete owner['${name}'];
      if (was) Object.defineProperty(owner, '${name}', was);
      probe.faults.push('step');
      throw Error('${name} failed');
    };
    Object.defineProperty(owner, '${name}', {configurable: true, ${kind}: refuse});
  })()`;
  const fields = ['last-3', 'first-0', 'inner-1', 'part-0'];
  controls('a refused patch keeps the field in a row of a windowed list', 'leaving-window', fields, write);
  controls('a refused patch keeps the field in a row beside list regions', 'leaving-window-viewport', fields, write);
  controls('two refused patches in one frame keep the field in a row', 'leaving-window', ['last-3', 'first-0'],
    write, undefined, 2);
  controls('a refused patch keeps a select and its focus', 'leaving-route', ['choice'], write);
  controls('a refused Back keeps a select and its focus', 'leaving-route', ['second'], step('document', 'title', 'set'), async page => {
    await page.evaluate(() => history.back());
    await page.waitForFunction(() => probe.faults.length);
  });
  // What runs after the walk: the title, the address, the players and the columns of a split.
  controls('a refused title keeps the pane that leaves', 'leaving-route', ['choice'], step('document', 'title', 'set'));
  controls('a refused address keeps the pane that leaves', 'leaving-route', ['choice'], step('history', 'pushState'));
  controls('a refused player keeps the pane that leaves', 'leaving-media', ['draft'],
    // The walk reads the player too, so the step fails from its last write on.
    `probe.onCountWrite(() => ${step('HTMLMediaElement.prototype', 'paused', 'get')})`);
  add('a refused title keeps a player that leaves playing', 'leaving-media', async (page, url, mode) => {
    await page.route('**/none.mp4', route => route.fulfill({contentType: 'audio/wav', body: silence()}));
    await page.goto(url);
    await page.waitForFunction(() => !!probe.by('leave')?.onclick);
    await page.evaluate(() => (globalThis.player = probe.by('player')).play());
    const state = () => page.evaluate(() => ({node: probe.by('player') === player, paused: player.paused}));
    const before = await state();
    expect(before).toEqual({node: true, paused: false});
    await page.evaluate(step('document', 'title', 'set'));
    developmentVerdict(mode, await page.evaluate(() => probe.press('leave')), 'CommitRefused');
    expect(await page.evaluate(() => probe.faults)).toEqual(['step']);
    const after = await state();
    await page.evaluate(() => probe.press('leave'));
    return {before, after, extra: {left: await page.evaluate(() => !player.isConnected && !probe.by('player'))}};
  });
  controls('a refused column keeps the pane that leaves', 'leaving-pane', ['draft'],
    step('CSSStyleDeclaration.prototype', 'setProperty'));
}
