import { expect, test } from 'bun:test';
import { once, rejectionMessage } from './differential.mjs';

/** Row 2 has a note that a button shows and hides. Its mark changes only the color, and capitals
 * can wrap the note. A key that reads state makes the page draw every row itself, not only the
 * mounted ones. With `words`, row 2 shows a text of the state in an element that is not reused. */
export function rowNoteSource(source, selection) {
  const drawn = selection.endsWith('-drawn'), words = selection.includes('-words') || selection.endsWith('-caption');
  if (!drawn) source = once(source, ' key=position - prepended:', ' key=position:');
  const head = source.slice(0, source.indexOf('              row height=96 gap=8'));
  if (selection === '-row-note-derives') return once(head, '  state count = 0',
    '  state count = 0\n  derive amount = 120 / (count + 1)') + `              column testId=\`row-\${position}\` height=(position == 2 ? 114 : 96):
                text \`Total \${amount}\`
                Label(n=position)

component Label(n: number):
  derive label = \`Row \${n + 1}\`
  view:
    text label
`;
  if (selection === '-row-note-static') {
    const list = head.slice(head.indexOf('          list virtualized'));
    return head + '              column:\n                text "Static" height=96\n' +
      once(list, 'testId="list"', 'testId="second"') + '              column:\n                text position.toString() height=96\n';
  }
  const shared = selection.includes('-shared') || selection.endsWith('-caption');
  if (shared) source = once(source, '            text `${edges}`', [
    '            for i in [1, 2] key=i:', '              text words',
    '            Caption(words=words)', '            text `${edges}`',
  ].join('\n'));
  source = once(source, 'component App:\n', [
    'component App:', '  state noted = 2', '  state marked = false',
    '  action note(row: number):', '    noted = row',
    '  action mark:', '    marked = !marked',
    '  state capitals = false', '  action capitalize:', '    capitals = !capitals',
    ...(words ? ['  state words = "few"', '  state ticked = false', '  action say:', '    words = "other"',
      '  action choose(checked: bool):', '    ticked = checked'] : []), '',
  ].join('\n'));
  source = once(source, '            text `${edges}`', [
    '            button press=note(2) testId="show-note":', '              text "Show note"',
    '            button press=note(-1) testId="hide-note":', '              text "Hide note"',
    '            button press=note(40) testId="move-note":', '              text "Move note"',
    '            button press=mark testId="mark":', '              text "Mark"',
    '            button press=capitalize testId="capitals":', '              text "Capitals"',
    ...(words ? ['            button press=say testId="say":', '              text "Say"'] : []),
    '            text `${edges}`',
  ].join('\n'));
  const rows = source.slice(source.indexOf('              row height=96 gap=8'));
  const caption = shared ? '\ncomponent Caption(words: string):\n  view:\n    text words height=18\n' : '';
  if (selection.endsWith('-caption')) return once(source, rows, [
    '              column:', '                text "Row" height=96', '                Caption(words=words)', '',
  ].join('\n')) + caption;
  return once(source, rows, [
    '              column id=`row-${position}` testId=`row-${position}`:',
    '                view height=96 color=(marked && position == 2 ? "#ff0000" : none):',
    '                  text `Row ${position}`',
    '                if noted == position:',
    '                  text "A note" height=18 text-transform=(capitals ? "uppercase" : "none")',
    ...(words ? ['                if position == 2:', shared ? '                  Caption(words=words)' : '                  text words height=18',
      '                  input type="checkbox" checked=ticked input=choose height=18 aria-label="Pick"'] : []), '',
  ].join('\n')) + caption;
}

/** Rows whose heights change keep the visible anchor, and stale extents are dropped. */
export function registerChangingHeights({
  withPage, changeDocument, seed, measuredSeed, fill, frames, mounted, scroll, click, snapshot, sizes, pitch, height, engine,
}) {
  async function variableAnchor(page, port, mode, sizesToCheck = sizes, heldX = 120) {
    const rows = i => page.locator('[data-testid=row-' + i + ']');
    const total = () => page.locator('[data-testid=list]').evaluate(list => list.firstElementChild.offsetHeight);
    const position = () => snapshot(page, port, 7);
    const work = () => page.locator('[data-testid=list]').evaluate(list => list.windowRowWork ?? null);
    const samples = [];
    for (const size of sizesToCheck) {
      await fill(page, size);
      await scroll(page, port, 0);
      await frames(page);
      expect(await Promise.all([0,1,2].map(i => rows(i).evaluate(row => row.offsetHeight)))).toEqual([72,96,120]);
      await scroll(page, port, pitch * 7 + 12);
      await rows(7).waitFor();
      await frames(page);
      const before = await position();
      const baseline = await work();
      const started = performance.now();
      const positions = page.evaluate(port => new Promise(resolve => {
        const samples = [];
        const sample = () => {
          const node = document.querySelector('[data-testid=row-7]');
          const list = document.querySelector('[data-testid=list]');
          const origin = port === 'document' ? 0 : list.getBoundingClientRect().top;
          if (node) samples.push(node.getBoundingClientRect().top - origin);
          if (samples.length >= 8) resolve(samples);
          else requestAnimationFrame(sample);
        };
        requestAnimationFrame(sample);
      }), port);
      await click(page, 'change-height');
      const observed = await positions;
      expect(observed.filter(top => Math.abs(top - observed.at(-1)) > 1).length,
        'at most the first anchor frame differs from the settled one').toBeLessThanOrEqual(1);
      expect(Math.abs((await position()).top - before.top), 'the settled correction keeps its anchor').toBeLessThanOrEqual(1);
      expect((await mounted(page)).length).toBeLessThanOrEqual(Math.ceil(height / 72) + 4);
      const done = await work();
      if (mode === 'development') {
        expect(done.patches - baseline.patches, 'one accepted view and one measurement each patch at most a band').toBeLessThanOrEqual(2 * (Math.ceil(height / 72) + 4));
        const steps = 1 + Math.ceil(Math.log2(size + 1));
        const allowance = steps * (12 * (done.frames - baseline.frames)
          + done.positions - baseline.positions + done.measurements - baseline.measurements);
        expect(done.prefix - baseline.prefix, 'prefix work follows observed rows and band visits').toBeLessThanOrEqual(allowance);
        expect(done.reindexed - baseline.reindexed, 'one height edit leaves row identity positions alone').toBe(0);
      } else expect(done).toBeNull();
      samples.push({size, elapsedMs:performance.now() - started, frames:observed.length,
        position:before.top, patches:done && done.patches - baseline.patches,
        prefix:done && done.prefix - baseline.prefix, measured:done && done.measurements - baseline.measurements});

      const expanded = await total();
      await page.mouse.move(heldX, 200);
      await page.mouse.down();
      await click(page, 'change-height');
      await frames(page);
      expect(await total(), 'the rail keeps its height while pressed').toBeGreaterThanOrEqual(expanded);
      await page.mouse.move(1, 1);
      await page.mouse.up();
      try {
        await page.waitForFunction(extent => document.querySelector('[data-testid=list]')?.firstElementChild.offsetHeight === extent - 36, expanded, {timeout:2000});
      } catch (error) {
        if(error.name!=='TimeoutError')throw error;
        expect(await total(), 'the rail settles after pointer release').toBe(expanded - 36);
      }
    }
    console.log(JSON.stringify({port, mode, measured:samples}));
  }

  for (const port of ['document', 'element']) for (const mode of ['release', 'development']) {
    test(port + ' ' + mode + ' settles variable heights and defers extent shrink while pressed', () =>
      withPage(port, mode, page => variableAnchor(page, port, mode), '-variable'));
  }

  test('discarding prefix correction fails the visible-anchor acceptance', async () => {
    measuredSeed('element', 'release', 'moving-anchor', 'offset=windowOffset(state,key,offset-top)??offset;', '');
    expect(await rejectionMessage(withPage('element', 'release', page => variableAnchor(page, 'element', 'release', [24]),
      '-moving-anchor'))).toMatch(/anchor frame|settled correction/);
  });

  test('shrinking during a pointer gesture fails the same scrollbar acceptance', async () => {
    measuredSeed('element', 'release', 'shrinking-rail', 'if(!force&&total<before&&(state.scrolling||state.pressed))return;', '');
    expect(await rejectionMessage(withPage('element', 'release', page => variableAnchor(page, 'element', 'release', [24]),
      '-shrinking-rail'))).toMatch('the rail keeps its height while pressed');
  });

  if(engine==='webkit')test('a native link drag releases the same held extent',async()=>{
    measuredSeed('element','release','lost-drag-end',"'pointercancel','dragend'","'pointercancel'");
    const drag = page => variableAnchor(page,'element','release',[24],380);
    await withPage('element','release',drag,'-variable');
    expect(await rejectionMessage(withPage('element','release',drag,'-lost-drag-end')))
      .toMatch('the rail settles after pointer release');
  });
  test('walking retained measurements fails the separately counted prefix bound', async () => {
    const anchor = 'state.rowAt=y=>{';
    measuredSeed('element','development','prefix-walk',anchor,
      anchor + 'for(const row of rows)node.windowRowWork.prefix++;');
    expect(await rejectionMessage(withPage('element','development',
      page => variableAnchor(page,'element','development',[840]),'-prefix-walk'))).toMatch(
        'prefix work follows observed rows and band visits');
  });

  async function invalidateMeasuredRows(page, port, kind, size) {
    await fill(page,size);
    await scroll(page,port,0);
    await frames(page);
    const list = page.getByTestId('list');
    const railHeight = () => list.evaluate(node => node.firstElementChild.offsetHeight);
    const beforeResize = await railHeight();
    // Only row 0 reads the width, and a row whose content changes loses its height anyway.
    const first = page.getByTestId('row-1');
    await first.evaluate(node => { node.style.height = '312px'; });
    await page.waitForFunction(extent =>
      document.querySelector('[data-testid=list]').firstElementChild.offsetHeight > extent + 180,
    beforeResize, { timeout:2000 });
    await scroll(page,port,pitch * 12 + 240 + 12);
    await page.getByTestId('row-12').waitFor();
    await frames(page);
    expect(await first.count(), 'the old measurement is now offscreen').toBe(0);
    const before = await snapshot(page,port,12);
    const estimatedTotal = await railHeight();
    if (kind === 'width') {
      await page.setViewportSize({width:390,height});
    } else {
      await page.evaluate(async () => {
        const face = new FontFace('Window fixture','url(/window-fixture-font.ttf)');
        document.fonts.add(face);
        const loaded = await document.fonts.load('16px "Window fixture"');
        if (!loaded.includes(face)) throw Error('The fixture font did not load');
      });
    }
    await frames(page);
    expect(await railHeight(), 'invalidating layout drops stale offscreen extents').toBeLessThan(estimatedTotal - 150);
    expect(Math.abs((await snapshot(page,port,12)).top - before.top),
      'layout invalidation preserves the visible anchor').toBeLessThanOrEqual(1);
  }

  for (const kind of ['width','font']) for (const port of ['document','element']) for (const mode of ['release','development']) {
    test(port + ' ' + mode + ' invalidates offscreen extents after ' + kind, async () => {
      for (const size of sizes) {
        await withPage(port,mode,page => invalidateMeasuredRows(page,port,kind,size),'-variable');
      }
    });
  }

  for (const [kind,anchor] of [
    ['width', /if\((?:\(heights\.width\?\?next\)!==next|width!==undefined&&width!==next)\)reset\(\);/],
    ['font',"fonts.addEventListener('loading',settle,{signal});"],
  ]) test('retaining stale ' + kind + ' extents fails the invalidation acceptance',async () => {
    measuredSeed('element','release','stale-'+kind,anchor,'');
    expect(await rejectionMessage(withPage('element','release',
      page => invalidateMeasuredRows(page,'element',kind,24),'-stale-'+kind))).toMatch(
        'invalidating layout drops stale offscreen extents');
  });

  const extent = page => page.getByTestId('list').evaluate(list => list.firstElementChild.offsetHeight);

  // The extent of a new list that measured row 2 with the note where `state` puts it.
  const freshExtent = (port, mode, selection, state) => {
    let total;
    return withPage(port, mode, async page => {
      await click(page, state);
      await fill(page, 84);
      await frames(page);
      total = await extent(page);
    }, selection).then(() => total);
  };

  async function changeRowOutOfView(page, port, mode, selection = '-row-note') {
    const fresh = {};
    for (const state of ['show-note', 'hide-note', 'move-note']) fresh[state] = await freshExtent(port, mode, selection, state);
    expect(fresh['show-note'], 'the note takes space').toBe(fresh['hide-note'] + 18);
    await fill(page, 84);
    await frames(page);
    await scroll(page, port, pitch * 20 + 30);
    await page.getByTestId('row-20').waitFor();
    await frames(page);
    expect(await page.getByTestId('row-2').count(), 'the row is out of view').toBe(0);
    const { top } = await snapshot(page, port, 20);
    for (const state of ['mark', 'hide-note', 'show-note', 'move-note', 'show-note']) {
      await click(page, state);
      await frames(page);
      expect(await extent(page), state + ' leaves the extent of a new list').toBe(fresh[state] ?? fresh['show-note']);
      expect(Math.abs((await snapshot(page, port, 20)).top - top), state + ' keeps the visible row').toBeLessThanOrEqual(1);
    }
    await click(page, 'capitals');
    await frames(page);
    expect(await extent(page), 'capitals can wrap the note').toBe(pitch * 84);
    await click(page, 'capitals');
    await frames(page);
    expect(await extent(page)).toBe(fresh['show-note']);
    if (mode === 'development') {
      const signatures = () => page.getByTestId('list').evaluate(list => list.windowRowWork.signatures);
      const before = await signatures();
      await click(page, 'append');
      await frames(page);
      expect(await signatures(), 'rows with the same inputs are not drawn again').toBe(before);
      return;
    }
    // The row changes and leaves the window in the same frame, before it is measured again.
    await scroll(page, port, 0);
    await page.getByTestId('row-2').waitFor();
    await frames(page);
    await page.evaluate(([port, y]) => {
      document.querySelector('[data-testid=hide-note]').click();
      if (port === 'document') window.scrollTo(0, y);
      else document.querySelector('[data-testid=list]').scrollTop = y;
    }, [port, pitch * 40]);
    await frames(page);
    expect(await page.getByTestId('row-2').count()).toBe(0);
    expect(await extent(page), 'a row that left unmeasured gives up its note').toBe(fresh['hide-note']);
  }

  for (const selection of ['-row-note', '-row-note-drawn']) for (const port of ['document', 'element']) for (const mode of ['release', 'development']) {
    test(port + ' ' + mode + selection + ' drops the measurement of a row that changes out of view', () =>
      withPage(port, mode, page => changeRowOutOfView(page, port, mode, selection), selection));
  }

  for (const selection of ['-row-note-words', '-row-note-words-drawn', '-row-note-shared-words']) {
    test('a text of the state that changes out of view drops the measurement, ' + selection, () =>
      withPage('element', 'release', async page => {
        await fill(page, 84);
        await frames(page);
        expect(await extent(page), 'the words take space').toBeGreaterThan(pitch * 84);
        await scroll(page, 'element', pitch * 20);
        await page.getByTestId('row-20').waitFor();
        await click(page, 'say');
        await frames(page);
        expect(await page.getByTestId('row-2').count(), 'the row is out of view').toBe(0);
        expect(await extent(page), 'the row counts as the estimate').toBe(pitch * 84);
      }, selection));
  }

  test('a shared caption alone can change the height of a row out of view', () =>
    withPage('element', 'release', async page => {
      await fill(page, 84);
      await frames(page);
      await scroll(page, 'element', pitch * 20);
      await frames(page);
      await click(page, 'say');
      await frames(page);
      const list = page.getByTestId('list');
      const shown = await list.evaluate(node => [...node.firstElementChild.children].map(slot => slot.textContent));
      expect(shown.length).toBeGreaterThan(0);
      expect(shown.every(text => text === 'Rowother')).toBe(true);
      expect(await extent(page), 'only mounted captions contribute their measured height').toBe(84 * pitch + shown.length * 18);
    }, '-row-note-caption'));

  test('checking measured rows leaves only the derives of a fresh window', async () => {
    const selection = '-row-note-derives';
    changeDocument('element-release' + selection, '-probe', html => once(html,
      'function derived(id,key,inputs,compute){', `
        window.readsInAcceptedScope = 0;
        window.deriveCount = () => deriveCache.size;
        function derived(id,key,inputs,compute){
          if (routeSeen === acceptedScope) window.readsInAcceptedScope++;
      `));
    const journey = async sizes => {
      let counts;
      await withPage('element', 'release', async page => {
        for (const [size, row] of sizes) {
          await fill(page, size);
          await frames(page);
          await scroll(page, 'element', pitch * row + 40);
          await frames(page);
          expect(await page.getByTestId('row-' + row).textContent()).toContain('Row ' + (row + 1));
        }
        counts = await page.evaluate(() => [window.deriveCount(), window.readsInAcceptedScope]);
        expect(counts[0]).toBe(1 + (await mounted(page)).length);
      }, selection + '-probe');
      return counts;
    };
    const fresh = await journey([[840, 60]]);
    const scrolled = await journey([[24, 10], [84, 35], [840, 60]]);
    expect(scrolled).toEqual([fresh[0], 0]);
  });

  test('an append resolves no static row outside the window beside a changing list', async () => {
    const selection = '-row-note-static';
    changeDocument('element-development' + selection, '-probe', html => once(html, 'function windowResolve(slot,row){', `
      window.resolved = [];
      window.resolvedRows = list => {
        const { keys, slots } = windowLists.get(list);
        return window.resolved.filter(key => keys.has(key)).map(key => keys.get(key)).filter(i => !slots.has(i));
      };
      function windowResolve(slot,row){
        if (row?._w && !row._r) window.resolved.push(row.key);
    `));
    await withPage('element', 'development', async page => {
      await fill(page, 84);
      await frames(page);
      await scroll(page, 'element', pitch * 20);
      await frames(page);
      const list = page.getByTestId('list');
      expect(await list.evaluate(node => node.scrollTop)).toBe(pitch * 20);
      await page.evaluate(() => { window.resolved.length = 0; });
      await click(page, 'append');
      await frames(page);
      expect(await extent(page)).toBe(96 * pitch);
      expect(await list.evaluate(node => window.resolvedRows(node))).toEqual([]);
      expect(await list.evaluate(node => node.windowRowWork.signatures ?? 0)).toBe(0);
    }, selection + '-probe');
  });

  for (const [name, rule, without, message, mode = 'release'] of [
    ['stale-row', 'for(const key of recheck)changed=verify(key,next,rendered)||changed;', '', 'hide-note leaves the extent'],
    ['paint-row', "name==='style'", "name==='none'", 'mark leaves the extent'],
    ['capitals-row', '|text-transform', '', 'capitals can wrap'],
    ['unmeasured-row', 'if(rendered)measure(slot);', 'recheck.delete(key);', 'a row that left unmeasured'],
    ['redrawn-rows', 'if(inputs&&known?.inputs', 'if(false', 'rows with the same inputs', 'development'],
  ]) test('without its rule, ' + name + ' fails the same acceptance', async () => {
    seed('element', mode, name, rule, without, '-row-note');
    expect(await rejectionMessage(withPage('element', mode,
      page => changeRowOutOfView(page, 'element', mode), '-' + name))).toMatch(message);
  });
}
