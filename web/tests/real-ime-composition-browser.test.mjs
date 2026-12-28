import {afterAll, beforeAll, expect, test} from 'bun:test';
import {copyFileSync, mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join, resolve} from 'node:path';
import {suiteBrowser} from '../../tools/browser/launch.mjs';
import {webPublisher} from './support/browser.mjs';

const ROOT = resolve(import.meta.dir, '../..');
const MODES = ['release', 'development'];

const IME_APP_CONTRACT = `component App:
  state draft = ""
  state inputCount = 0
  state note = ""
  state noteCount = 0
  state clamped = "ok"
  state clampedCount = 0
  action writeDraft(v: string):
    draft = v
    inputCount = inputCount + 1
  action writeNote(v: string):
    note = v
    noteCount = noteCount + 1
  action writeClamped(v: string):
    if v.length <= 4:
      clamped = v
    clampedCount = clampedCount + 1
  action serverReset:
    draft = "server-reset"
    note = "server-reset"
  view:
    main display="flex" flex-direction="column" width=420 padding=16 gap=12:
      input id="draft-field" aria-label="Draft" value=draft input=writeDraft width=380 height=40 testId="draft-input"
      text \`Draft: \${draft}\` testId="draft-mirror"
      text inputCount.toString() testId="draft-count"
      textarea id="note-field" aria-label="Note" value=note input=writeNote width=380 height=80 testId="note-input"
      text \`Note: \${note}\` testId="note-mirror"
      text noteCount.toString() testId="note-count"
      input id="clamped-field" aria-label="Clamped" value=clamped input=writeClamped width=380 height=40 testId="clamped-input"
      text \`Clamped: \${clamped}\` testId="clamped-mirror"
      text clampedCount.toString() testId="clamped-count"
      button "Server Reset" press=serverReset retainFocus=true width=220 height=40 testId="server-reset"
`;

const SINGLE_LINE_IME_CONTRACT = `component App:
  state draft = "ok"
  action writeDraft(v: string):
    draft = v
  view:
    main display="flex" flex-direction="column" width=420 padding=16 gap=12:
      input id="draft-field" aria-label="Draft" value=draft input=writeDraft width=380 height=40 testId="draft-input"
      text \`Draft: \${draft}\` testId="draft-mirror"
`;

const SELECTION_CONTRACT = `component App:
  state draft = "A猫B"
  state changes = 0
  state count = 0
  state log = ""
  action changed(event: InputEvent):
    changes = changes + 1
  action selected(ticket: number, outcome: string, start: number, end: number):
    log = \`\${ticket} \${outcome} \${start} \${end}\`
  action ask(id: string, end: number):
    let next = count + 1
    count = next
    focus(id)
    setSelectionRange(id, 1, end, then=selected(next))
  action rewrite:
    let next = count + 1
    count = next
    setSelectionRange("draft", 1, 2, then=selected(next))
    setRangeText("draft", "犬", 1, 2, "select")
  action cover:
    ask("draft", 2)
    showModal("cover")
  action bury:
    ask("inner", 2)
    showModal("over")
  view:
    column:
      textarea id="draft" bind=draft aria-label="Draft" selectionchange=changed testId="draft-input"
      input id="closed" value="abc" disabled=true aria-label="Closed"
      textarea id="styled" value="abc" markup="markdown" -exact-block-handles=true disabled=true aria-label="Styled"
      input id="covered" value="abc" display="none" aria-label="Covered"
      button "Word" press=ask("draft", 2) retainFocus=true
      button "Rest" press=ask("draft", 99) retainFocus=true
      button "Closed" press=ask("closed", 2)
      button "Styled" press=ask("styled", 2)
      button "Covered" press=ask("covered", 2)
      button "Missing" press=ask("missing", 2)
      button "Rewrite" press=rewrite
      button "Cover" press=cover
      dialog id="over" aria-label="Over":
        button "Close" commandfor="over" command="close"
      dialog id="cover" aria-label="Cover":
        input id="inner" value="abc" aria-label="Inner"
        button "Inner" press=ask("inner", 2)
        button "Bury" press=bury
        button "Done" commandfor="cover" command="close"
      text log testId="log"
      text changes.toString() testId="changes"
      Line(word="猫")

component Line(word: string):
  state draft = "x猫"
  state answer = "none"
  action selected(word: string, outcome: string, start: number, end: number):
    answer = \`\${word} \${outcome} \${start} \${end}\`
  action ask:
    setSelectionRange("line", 1, 2, then=selected(word))
  view:
    column:
      input id="line" bind=draft aria-label="Line"
      button "Line" press=ask
      text answer testId="answer"
`;

function publish(exact, root, name, source) {
  const app = join(root, name);
  mkdirSync(app);
  copyFileSync(join(ROOT, 'apps/hello/app.json'), join(app, 'app.json'));
  writeFileSync(join(app, 'app.contract'), source);
  const pages = {};
  for (const mode of MODES) {
    const out = join(root, name + '-' + mode);
    const args = [exact, '--static-web', 'build', app, '--out', out];
    if (mode === 'development') args.push('--dev');
    const built = Bun.spawnSync(args, {cwd: ROOT});
    if (built.exitCode !== 0) throw Error(`${name} ${mode}: ${built.stdout}\n${built.stderr}`);
    const html = readFileSync(join(out, 'index.html'), 'utf8');
    expect(html.includes('$work'), `${name} ${mode} instrumentation`).toBe(mode === 'development');
    pages[mode] = html;
  }
  return pages;
}

let browser, editor, singleLine, selection;

beforeAll(async () => {
  const exact = webPublisher();
  const root = mkdtempSync(join(tmpdir(), 'exact-web-ime-'));
  try {
    editor = publish(exact, root, 'editor', IME_APP_CONTRACT);
    selection = publish(exact, root, 'selection', SELECTION_CONTRACT);
    singleLine = publish(exact, root, 'single', SINGLE_LINE_IME_CONTRACT);
  } finally {
    rmSync(root, {recursive: true, force: true});
  }
  browser = await suiteBrowser();
}, 120_000);

afterAll(async () => { await browser?.close(); });

// DevTools enters Blink's editor directly. Delivery by an installed input method
// still needs a separate check.
function observeComposition() {
  window.imeEvents = [];
  window.imeErrors = [];
  addEventListener('unhandledrejection', e => window.imeErrors.push(String(e.reason)));
  for (const type of ['compositionstart', 'compositionupdate', 'compositionend', 'input']) {
    addEventListener(type, e => {
      if (type === 'input' && !e.isComposing) return;
      window.imeEvents.push({type, field: e.target.dataset.testid, trusted: e.isTrusted, data: e.data});
    }, true);
  }
}

function checkEvents(events, expected) {
  // Blink can report an untrusted end for Input.insertText.
  for (const [field, data] of expected) {
    const end = events.findIndex(e => e.type === 'compositionend');
    expect(events[end]).toMatchObject({field, data});
    const session = events.slice(0, end);
    expect(session[0]).toMatchObject({type: 'compositionstart', field, trusted: true});
    const updates = session.slice(1);
    expect(updates.filter(e => e.field !== field || !e.trusted || e.type === 'compositionstart')).toEqual([]);
    const types = updates.map(e => e.type);
    expect(types).toContain('compositionupdate');
    expect(types).toContain('input');
    events = events.slice(end + 1);
  }
  expect(events).toEqual([]);
}

async function drive(html, journey, mode) {
  const page = await browser.newPage({viewport: {width: 960, height: 720}});
  const errors = [];
  try {
    page.on('pageerror', err => errors.push(err.message));
    page.on('console', msg => {
      if (msg.type() === 'error') errors.push(msg.text());
    });
    await page.addInitScript(observeComposition);
    const url = 'https://ime.example/';
    await page.route(url, route => route.fulfill({body: html, contentType: 'text/html; charset=utf-8'}));
    await page.goto(url);
    const cdp = await page.context().newCDPSession(page);
    const compose = text => cdp.send('Input.imeSetComposition', {
      text, selectionStart: text.length, selectionEnd: text.length,
    });
    const insert = text => cdp.send('Input.insertText', {text});
    const expected = await journey(page, compose, insert, mode);
    checkEvents(await page.evaluate(() => window.imeEvents), expected);
  } finally {
    try {
      errors.push(...await page.evaluate(() => window.imeErrors ?? []));
      expect(errors, 'runtime errors').toEqual([]);
    } finally {
      await page.context().close();
    }
  }
}

function readField(page, name) {
  return page.evaluate(name => {
    const by = suffix => document.querySelector(`[data-testid="${name}-${suffix}"]`);
    const field = by('input');
    return {
      value: field.value,
      mirror: by('mirror').textContent,
      count: Number(by('count')?.textContent),
      focused: document.activeElement === field,
      selection: [field.selectionStart, field.selectionEnd],
      composing: field.composing,
    };
  }, name);
}

async function runImeJourney(page, compose, insert, mode) {
  const draft = page.getByTestId('draft-input');
  const reset = page.getByTestId('server-reset');
  const readDraft = () => readField(page, 'draft');

  await draft.click();
  await compose('k');
  const initial = await readDraft();
  expect(initial.value).toBe('k');
  if (initial.mirror !== 'Draft: k' || initial.count !== 1) {
    throw Error(`input reader did not observe active marked text (${mode}): mirror="${initial.mirror}" count=${initial.count}`);
  }
  await compose('か');
  expect(await readDraft()).toMatchObject({value: 'か', mirror: 'Draft: か', count: 2});
  await compose('かん');
  expect(await readDraft()).toMatchObject({value: 'かん', mirror: 'Draft: かん', count: 3});
  await reset.click();
  const held = await readDraft();
  expect(held).toMatchObject({focused: true, mirror: 'Draft: server-reset', count: 3});
  if (held.value !== 'かん') {
    throw Error(`marked text overwritten during active IME composition (${mode}): draft-input.value="${held.value}" expected="かん"`);
  }
  await insert('漢字');
  const committed = await readDraft();
  expect(committed).toMatchObject({value: '漢字', mirror: 'Draft: 漢字'});
  if (committed.count !== 4) {
    throw Error(`composition commit repeated input handler (${mode}): count=${committed.count} expected=4`);
  }

  // The input reader has already heard the marked text when the commit repeats it.
  await draft.selectText();
  await compose('かな');
  const same = {value: 'かな', mirror: 'Draft: かな', count: 5};
  expect(await readDraft()).toMatchObject(same);
  await insert('かな');
  expect(await readDraft()).toMatchObject(same);

  await draft.selectText();
  await insert('前後');
  await draft.evaluate(n => n.setSelectionRange(1, 1));
  await compose('ちゅう');
  expect(await readDraft()).toMatchObject({value: '前ちゅう後', mirror: 'Draft: 前ちゅう後', count: 7});
  await insert('中');
  expect(await readDraft()).toMatchObject({value: '前中後', mirror: 'Draft: 前中後', selection: [2, 2], count: 8});

  await draft.evaluate(n => n.setSelectionRange(n.value.length, n.value.length));
  await compose('あ');
  await reset.click();
  expect(await readDraft()).toMatchObject({value: '前中後あ', focused: true, mirror: 'Draft: server-reset', count: 9});
  await compose('');
  expect(await readDraft()).toMatchObject({value: '前中後', mirror: 'Draft: 前中後', count: 10});
  await reset.click();
  const cancelled = await readDraft();
  expect(cancelled).toMatchObject({mirror: 'Draft: server-reset', focused: true, count: 10});
  if (cancelled.value !== 'server-reset') {
    throw Error(`composition state stayed stuck after cancellation (${mode}): draft-input.value="${cancelled.value}"`);
  }

  const clamped = page.getByTestId('clamped-input');
  await clamped.click();
  await clamped.selectText();
  await compose('あいうえおか');
  expect(await readField(page, 'clamped')).toMatchObject({value: 'あいうえおか', mirror: 'Clamped: ok', count: 1});
  await insert('あいうえおか');
  expect(await readField(page, 'clamped')).toMatchObject({value: 'ok', mirror: 'Clamped: ok', count: 1});

  const note = page.getByTestId('note-input');
  await note.click();
  await note.selectText();
  await insert('line1\n');
  const before = await readField(page, 'note');
  expect(before).toMatchObject({value: 'line1\n', mirror: 'Note: line1\n'});
  expect(before.count).toBeGreaterThan(0);
  await compose('にほん');
  expect(await readField(page, 'note')).toMatchObject({
    value: 'line1\nにほん', mirror: 'Note: line1\nにほん', count: before.count + 1,
  });
  await reset.click();
  expect(await readField(page, 'note')).toMatchObject({
    value: 'line1\nにほん', focused: true, mirror: 'Note: server-reset', count: before.count + 1,
  });
  await insert('日本');
  expect(await readField(page, 'note')).toMatchObject({
    value: 'line1\n日本', mirror: 'Note: line1\n日本', count: before.count + 2,
  });

  return [
    ['draft-input', '漢字'], ['draft-input', 'かな'], ['draft-input', '中'],
    ['draft-input', ''], ['clamped-input', 'あいうえおか'], ['note-input', '日本'],
  ];
}

async function runSingleLineImeJourney(page, compose, insert, mode) {
  const draft = page.getByTestId('draft-input');
  await draft.click();
  await draft.selectText();
  await compose('かん');
  expect(await readField(page, 'draft')).toMatchObject({value: 'かん', mirror: 'Draft: かん', composing: true});
  await insert('漢字');
  const committed = await readField(page, 'draft');
  expect(committed).toMatchObject({value: '漢字', mirror: 'Draft: 漢字'});
  if (committed.composing) {
    throw Error(`single-line text.js composition state stuck after commit (${mode}): value="${committed.value}"`);
  }
  await insert('!');
  expect(await readField(page, 'draft')).toMatchObject({value: '漢字!', mirror: 'Draft: 漢字!'});
  return [['draft-input', '漢字']];
}

const dropEnd = ["n.addEventListener('compositionend',finish);", ''];

async function refuse(html, journey, mode, seed, edits, expected) {
  for (const [needle, replacement] of edits) {
    const parts = html.split(needle);
    expect(parts.length, `${seed} (${mode}) needs one ${needle}`).toBe(2);
    html = parts.join(replacement);
  }
  let diagnostic;
  try {
    await drive(html, journey, mode);
  } catch (error) {
    diagnostic = error.message;
  }
  expect(diagnostic, `${seed} (${mode})`).toBe(expected);
  return diagnostic;
}

for (const mode of MODES) {
  test(`${mode} Chromium preserves marked text, commits once and reconciles cancelled and refused edits`, async () => {
    await drive(editor[mode], runImeJourney, mode);
  });
  test(`${mode} Chromium releases the single-line writer after composition`, async () => {
    expect(singleLine[mode]).toContain('if(!n.composing&&!n._hold&&n.value!==n.model){');
    await drive(singleLine[mode], runSingleLineImeJourney, mode);
  });
  test(`${mode} Chromium refuses five composition faults with their own diagnostics`, async () => {
    const check = (seed, edits, expected) => refuse(editor[mode], runImeJourney, mode, seed, edits, expected);
    const overwrite = await check('chrome-ime-composition', [
      ['if(n.composing||n._hold)return;', ''],
    ], `marked text overwritten during active IME composition (${mode}): draft-input.value="server-reset" expected="かん"`);
    const doubled = await check('chrome-ime-double-commit', [
      ['if(n._heard===p.value)return;', ''],
    ], `composition commit repeated input handler (${mode}): count=5 expected=4`);
    const dropped = await check('chrome-ime-drop-commit', [dropEnd],
      `composition state stayed stuck after cancellation (${mode}): draft-input.value="前中後"`);
    const skipped = await check('chrome-ime-skip-composing-input', [
      ['if(n.composing){if(n._heard===p.value)return;n._heard=p.value;}', 'if(n.composing)return;'],
    ], `input reader did not observe active marked text (${mode}): mirror="Draft: " count=0`);
    const single = await refuse(singleLine[mode], runSingleLineImeJourney, mode, 'chrome-ime-text-drop-commit', [dropEnd],
      `single-line text.js composition state stuck after commit (${mode}): value="漢字"`);
    console.error(`seed refused: chrome-ime-composition :: ${overwrite}`);
    console.error(`seed refused: chrome-ime-double-commit :: ${doubled}`);
    console.error(`seed refused: chrome-ime-drop-commit :: ${dropped}`);
    console.error(`seed refused: chrome-ime-skip-composing-input :: ${skipped}`);
    console.error(`seed refused: chrome-ime-text-drop-commit :: ${single}`);
  });
}

async function askForSelections(page, compose, insert) {
  const press = name => page.getByRole('button', {name, exact: true}).click();
  const log = page.getByTestId('log');
  const answers = async text => {
    const ticket = text.split(' ')[0] + ' ';
    await page.waitForFunction(ticket => document.querySelector('[data-testid=log]').textContent.startsWith(ticket), ticket);
    const answer = await log.textContent();
    if (answer !== text) throw Error(`answered "${answer}", not "${text}"`);
  };
  // The second call finds the range that the first one left. The browser reports one change.
  await press('Word');
  await answers('1 selected 1 2');
  await page.waitForFunction(() => document.querySelector('[data-testid=changes]').textContent === '1');
  await press('Word');
  await answers('2 selected 1 2');
  expect(await page.getByTestId('changes').textContent()).toBe('1');
  await press('Rest');
  await answers('3 selected 1 3');
  for (const [i, name] of ['Closed', 'Styled', 'Covered', 'Missing'].entries()) {
    await press(name);
    await answers(`${i + 4} unavailable -1 -1`);
  }

  await press('Word');
  await answers('8 selected 1 2');
  await compose('いぬ');
  const marked = await readSelection(page);
  await press('Word');
  await answers('9 composing -1 -1');
  expect(await readSelection(page)).toEqual(marked);
  await insert('犬');
  await press('Word');
  await answers('10 selected 1 2');

  // The next command of the turn replaces the text that was selected.
  await press('Rewrite');
  await answers('11 selected 1 2');
  await page.getByTestId('draft-input').fill('A猫B');
  await press('Rewrite');
  await answers('12 unavailable -1 -1');

  await press('Cover');
  await answers('13 unavailable -1 -1');
  await press('Inner');
  await answers('14 selected 1 2');
  // A second dialog covers the first.
  await press('Bury');
  await answers('15 unavailable -1 -1');
  await press('Close');
  await press('Done');

  // A move in the page ends a composition, and the browser says so to nobody.
  const line = page.getByRole('textbox', {name: 'Line'});
  await line.focus();
  await compose('いぬ');
  await line.evaluate(n => {
    n.parentNode.insertBefore(n, n.nextSibling);
    window.imeEvents.splice(window.imeEvents.findLastIndex(e => e.type === 'compositionstart'));
  });
  await press('Line');
  await page.waitForFunction(() => document.querySelector('[data-testid=answer]').textContent !== 'none');
  const answer = await page.getByTestId('answer').textContent();
  if (answer !== '猫 selected 1 2') throw Error(`answered "${answer}", not "猫 selected 1 2"`);
  return [['draft-input', '犬']];
}

function readSelection(page) {
  return page.getByTestId('draft-input').evaluate(n => [n.value, n.selectionStart, n.selectionEnd]);
}

for (const mode of MODES)
  test(`a selection answers the action that asked for it (${mode})`, async () => {
    await drive(selection[mode], askForSelections, mode);
    for (const [seed, edit, wrong] of [
      ['selection-in-a-disabled-editor', ['node.disabled||', ''], 'answered "5 selected 1 2", not "5 unavailable -1 -1"'],
      ['selection-ignores-marked-text', ["composing.has(node)&&node.matches(':focus')", 'false'], 'answered "9 selected 1 2", not "9 composing -1 -1"'],
      ['selection-answers-late', ['now.every((value,i)=>value===held[i])', 'true'], 'answered "12 selected 1 2", not "12 unavailable -1 -1"'],
      ['selection-composes-for-ever', ["composing.has(node)&&node.matches(':focus')", 'composing.has(node)'], 'answered "猫 composing -1 -1", not "猫 selected 1 2"'],
      ['selection-behind-a-dialog', ['dialogs.length&&', 'false&&'], 'answered "13 selected 1 2", not "13 unavailable -1 -1"'],
      ['selection-between-dialogs', ['top?[top]:', ''], 'answered "15 selected 1 2", not "15 unavailable -1 -1"'],
    ]) await refuse(selection[mode], askForSelections, mode, seed, [edit], wrong);
  }, 120_000);
