import {afterAll, beforeAll, expect, test} from 'bun:test';
import {mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
import {suiteBrowser} from '../../tools/browser/launch.mjs';
import {until, webPublisher} from './support/browser.mjs';

const options = `
        option plain value="basic"
        option value="listening":
          text title
          text line
        option value="reading":
          text "Reading"
          text "Transcript on front"
`;
const contract = `component App:
  state choice = "listening"
  state plain = "Basic"
  state title = "Listening"
  state line = "Audio on front, transcript on back"
  state changes = 0
  state added: string[] = []
  action choose(value: string):
    choice = value
    changes = changes + 1
  action basic:
    choice = "basic"
  action rename:
    title = "Hearing"
    plain = "Simple"
    line = "Audio on front,\\t\\ntranscript on back"
  action add:
    added = ["Dictation"]
    choice = "Dictation"
  view:
    column padding=16 gap=8 align-items="flex-start":
      select value=choice change=choose aria-label="Note type" border="2px solid #ff0000" padding=6:${options}
        for name in added key=name:
          option value=name:
            text name
            text "Just added"
      select aria-label="Own" testId="own":${options}
      select aria-label="Fixed" disabled=(changes == 0):
        option value="listening":
          text "Listening"
          text "Audio on front"
      button "Basic" press=basic
      button "Rename" press=rename
      button "Add" press=add
      text \`${'${choice} ${changes}'}\` testId="seen"
`;
const one = contract.replace(/value=(\S+):\n\s+text (.+)\n\s+text .+/g, '$2 value=$1');

let root, server, site = 'two', change = html => html;
beforeAll(() => {
  root = mkdtempSync(join(tmpdir(), 'exact-option-lines-'));
  for (const [name, source] of Object.entries({one, two: contract})) {
    const app = join(root, name);
    mkdirSync(app);
    writeFileSync(join(app, 'app.json'), '{"app":{"id":"test.lines","name":"Lines"}}');
    writeFileSync(join(app, 'app.contract'), source);
    const build = Bun.spawnSync([webPublisher(process.env.EXACT_BIN), '--static-web', 'build', app, '--out', join(app, 'site')]);
    expect(build.exitCode, build.stdout.toString() + build.stderr).toBe(0);
  }
  server = Bun.serve({
    hostname: '127.0.0.1',
    port: 0,
    async fetch(request) {
      const {pathname} = new URL(request.url);
      const file = Bun.file(join(root, site, 'site', pathname === '/' ? 'index.html' : pathname));
      if (!await file.exists()) return new Response('', {status: 404});
      return pathname === '/' ? new Response(change(await file.text()), {headers: {'content-type': 'text/html'}}) : new Response(file);
    },
  });
});
afterAll(() => {
  server?.stop(true);
  rmSync(root, {recursive: true, force: true});
});

async function visit(name, use, mutate = html => html, before) {
  const page = await (await suiteBrowser(name)).newPage();
  const errors = [];
  page.on('pageerror', error => errors.push(String(error)));
  change = mutate;
  try {
    if (before) await page.addInitScript(before);
    await page.goto(server.url.href);
    await use(page);
    expect(errors).toEqual([]);
  } finally {
    change = html => html;
    await page.close();
  }
}
const closed = (page, at = 0) => page.locator('select').nth(at).evaluate(n => n.querySelector('selectedcontent').innerText.trim());
const seen = page => page.getByTestId('seen').innerText();
const press = (page, name) => page.getByRole('button', {name, exact: true}).click();
const isOpen = page => page.locator('select').first().evaluate(n => n.matches(':open'));

for (const name of ['chromium', ...(process.platform === 'darwin' ? ['webkit'] : [])]) {
  test(`${name} shows the line under its title in the menu, and the title alone when closed`, () => visit(name, async page => {
    expect([await closed(page), await closed(page, 1), await closed(page, 2)]).toEqual(['Listening', 'Basic', 'Listening']);
    const select = page.locator('select').first();
    expect(await select.evaluate(n => getComputedStyle(n).borderTopColor)).toBe('rgb(255, 0, 0)');
    const fonts = await select.evaluate(n => [n, n.parentElement.appendChild(document.createElement('select'))].map(n => getComputedStyle(n).font));
    expect(fonts[0]).toBe(fonts[1]);
    const inks = await page.locator('select').evaluateAll(all => all.slice(1, 3).map(n => getComputedStyle(n).color));
    expect(inks[0]).not.toBe(inks[1]);
    await select.click();
    await until(() => isOpen(page), 'menu');
    const rows = await select.evaluate(n => [...n.options].map(o => [...o.children].map(e => e.getBoundingClientRect())).filter(r => r.length).map(([title, line]) => [line.top - title.bottom >= 0 && line.top - title.bottom < 4, line.left === title.left, line.height > 0]));
    expect(rows).toEqual([[true, true, true], [true, true, true]]);
    expect(await select.evaluate(n => n.options[0].getBoundingClientRect().height)).toBe(0);
    await page.keyboard.press('Escape');
    await until(async () => !await isOpen(page), 'closed menu');
    expect(await seen(page)).toBe('listening 0');
  }));

  test(`${name} keeps the closed title current`, () => visit(name, async page => {
    await press(page, 'Rename');
    await until(async () => await closed(page) === 'Hearing' && await closed(page, 1) === 'Simple', 'new title');
    expect(await page.locator('select').first().evaluate(n => n.options[2].text)).toBe('Hearing Audio on front, transcript on back');
    await press(page, 'Add');
    await until(async () => await closed(page) === 'Dictation', 'new option');
    await press(page, 'Basic');
    await until(async () => await closed(page) === 'Simple', 'new value');
    expect(await seen(page)).toBe('basic 0');
  }));

  test(`${name} chooses with the keyboard and changes once`, () => visit(name, async page => {
    await page.locator('select').first().focus();
    await page.keyboard.press('Space');
    await until(() => isOpen(page), 'menu');
    await page.keyboard.press('ArrowDown');
    await page.keyboard.press('Enter');
    await until(async () => await seen(page) === 'reading 1' && !await isOpen(page), 'choice');
    expect(await closed(page)).toBe('Reading');
    expect(await page.locator('select').nth(2).evaluate(n => n.disabled)).toBe(false);
    expect(await closed(page, 2)).toBe('Listening');
    await page.keyboard.press('Space');
    await until(() => isOpen(page), 'menu');
    await page.keyboard.press('l');
    await page.keyboard.press('Enter');
    await until(async () => await seen(page) === 'listening 2', 'typed choice');
  }));
}

if (process.platform === 'darwin') test('firefox shows both texts on one line', () => visit('firefox', async page => {
  const texts = () => page.locator('select').first().evaluate(n => [...n.options].slice(1).map(o => o.text));
  expect(await texts()).toEqual(['Basic', 'Listening Audio on front, transcript on back', 'Reading Transcript on front']);
  await page.locator('select').first().selectOption('reading');
  expect(await seen(page)).toBe('reading 1');
  await press(page, 'Rename');
  await until(async () => (await texts())[1] === 'Hearing Audio on front, transcript on back', 'new title');
}));

const fails = seed => visit('chromium', async page => {
  expect([await closed(page), await closed(page, 2)]).toEqual(['Listening', 'Listening']);
  await page.locator('select').first().click();
  expect(await page.locator('option span').first().evaluate(n => n.nextSibling.getBoundingClientRect().top >= n.getBoundingClientRect().bottom)).toBe(true);
  await page.keyboard.press('Escape');
  await press(page, 'Rename');
  await until(() => page.locator('select').first().evaluate(n => n.options[2].text.startsWith('Hearing')), 'new option');
  expect(await closed(page)).toBe('Hearing');
}, seed).then(() => null, String);
for (const [what, from, to] of [
  ['the line in the closed control', 'selectedcontent small{display:none}', ''],
  ['a line beside its title', 'display:grid;', ''],
  ['an emptied closed control', "else if(row.tag==='selectedcontent'){}", ''],
  ['a closed title that stays', 'if(write||n.selectedIndex!==i)', 'if(n.selectedIndex!==i)'],
]) test(`the checks refuse ${what}`, async () => {
  let anchors = 0;
  const failure = await fails(html => (anchors = html.split(from).length - 1, html.replace(from, to)));
  expect([anchors, failure]).toEqual([1, expect.stringContaining('expect(received)')]);
});
test('the checks accept the page as it is', async () => expect(await fails()).toBe(null));

test('a parser that drops the tags of an option keeps one text', () => visit('chromium', async page => {
  const texts = () => page.locator('select').first().evaluate(n => [n.options[2].text, n.options[2].childElementCount]);
  await press(page, 'Rename');
  await until(async () => (await texts())[0].startsWith('Hearing'), 'new title');
  expect(await texts()).toEqual(['Hearing Audio on front, transcript on back', 0]);
}, html => html.replace(/<select[^]*?<\/select>/g, select => select.replace(/<(?!\/?(?:select|option)\b)[^>]+>/g, '')),
() => Object.defineProperty(HTMLSelectElement.prototype, 'innerHTML', {set(html) { this.textContent = html; }})));

test('options with one text add nothing to the page', () => {
  for (const [name, count] of [['one', 0], ['two', 1]]) {
    const html = readFileSync(join(root, name, 'site/index.html'), 'utf8');
    for (const part of ['base-select', 'optionLines(key', '<selectedcontent']) expect(Math.min(html.split(part).length - 1, 1), part).toBe(count);
  }
});
