import {afterAll, beforeAll, expect, test} from 'bun:test';
import {mkdtempSync, rmSync, writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join, resolve} from 'node:path';
import {suiteBrowser} from '../../tools/browser/launch.mjs';
import {webPublisher} from './support/browser.mjs';

const root = resolve(import.meta.dir, '../..');
const alert = (id, rows, label = '"Remove this person?"') => `
      button "${id}" testId="open-${id}" commandfor="${id}" command="show-modal"
      dialog id="${id}" testId="${id}" role="alertdialog"${label ? ` aria-label=${label}` : ''}:
${rows.map(row => `        ${row}\n`).join('')}        text "They can no longer open it."
        button "Remove" press=rename commandfor="${id}" command="close" testId="remove-${id}"
        button "Cancel" commandfor="${id}" command="close"`;
const source = `type Page = { platform: string }

component App:
  resource page = exactPage() as shape Page
  state who = "Robin"
  state cancels = 0
  action abandon:
    cancels = cancels + 1
  action rename:
    who = "Sam"
  view:
    column:${alert('plain', [])}${alert('live', [], '`Remove ${who}?`')}${alert('titled', ['h2 "Remove?"'])}${
  alert('elsewhere', ['if page.platform == "ios":', '  h2 "Remove?"'])}${
  alert('styled', []).replace('role=', 'background-color="#102030" padding=7 role=')}${
  alert('named', ['text "Remove?" id="name"'], '').replace('id="named"', 'id="named" aria-labelledby="name"')}
      button "sheet" testId="open-sheet" commandfor="sheet" command="show-modal"
      dialog id="sheet" testId="sheet" aria-label="Details":
        text "Details"
        button "Close" commandfor="sheet" command="close"
      button "Rename" testId="open" commandfor="edit" command="show-modal"
      dialog id="edit" role="alertdialog" aria-label="Rename":
        input aria-label="Name"
        button "Save" press=rename commandfor="edit" command="close"
        button "Keep name" press=abandon -exact-button-role="cancel" commandfor="edit" command="close"
      text cancels.toString() testId="cancels"
`;

const dir = mkdtempSync(join(tmpdir(), 'exact-alert-'));
let server;
beforeAll(() => {
  writeFileSync(join(dir, 'app.json'), '{"app":{"id":"dev.exact.test.alert","name":"Alert"},"host":{"web":{}}}');
  writeFileSync(join(dir, 'app.contract'), source);
  for (const mode of ['', '--dev']) {
    const args = ['--static-web', 'build', dir, '--out', join(dir, 'site' + mode), ...mode ? [mode] : []];
    const built = Bun.spawnSync([webPublisher(process.env.EXACT_BIN), ...args], {cwd: root});
    expect(built.exitCode, built.stdout.toString()).toBe(0);
  }
  server = Bun.serve({hostname: '127.0.0.1', port: 0, fetch: async request => {
    const {pathname} = new URL(request.url);
    const file = Bun.file(join(dir, pathname.endsWith('/') ? pathname + 'index.html' : pathname));
    return new Response(...await file.exists() ? [file] : [null, {status: 404}]);
  }});
}, 60000);
afterAll(() => {
  server?.stop(true);
  rmSync(dir, {recursive: true, force: true});
});

const look = (page, id) => page.getByTestId(id).evaluate(node => {
  const {paddingTop, borderTopWidth, backgroundColor} = getComputedStyle(node);
  return [paddingTop, borderTopWidth, backgroundColor, node.querySelector('button').offsetHeight >= 40];
});
const question = (page, id) => page.getByTestId(id).evaluate(node => getComputedStyle(node, '::before').content);

const engines = (process.env.EXACT_DIALOG_ENGINES ?? 'chromium,firefox').split(',');
for (const engine of engines) for (const mode of ['', '--dev']) {
  test(`${engine}${mode}: an alert shows its aria-label unless it has a heading`, async () => {
    const page = await (await suiteBrowser(engine)).newPage();
    await page.goto(`http://127.0.0.1:${server.port}/site${mode}/`);
    const seen = {};
    for (const id of ['plain', 'live', 'titled', 'elsewhere', 'styled', 'named', 'sheet']) {
      await page.getByTestId('open-' + id).click();
      seen[id] = await question(page, id);
      if (id === 'plain') {
        expect(await look(page, id)).toEqual(['20px', '1px', 'rgb(255, 255, 255)', true]);
        const buttons = await page.getByTestId(id).evaluate(node => {
          const button = node.querySelector('button');
          return ['7px', ''].map(padding => {
            node.style.padding = padding;
            return button.offsetHeight >= 40;
          });
        });
        expect(buttons).toEqual([false, true]);
      }
      if (id === 'styled') expect(await look(page, id)).toEqual(['7px', '3px', 'rgb(16, 32, 48)', false]);
      if (id === 'live') {
        await page.getByTestId('remove-live').click();
        await page.getByTestId('open-live').click();
        seen.renamed = await question(page, id);
      }
      await page.getByTestId(id).evaluate(node => node.close());
    }
    expect(seen).toEqual({
      plain: '"Remove this person?" / ""', live: '"Remove Robin?" / ""', renamed: '"Remove Sam?" / ""', titled: 'none',
      elsewhere: '"Remove this person?" / ""',
      styled: '"Remove this person?" / ""', named: 'none', sheet: 'none',
    });
    await page.close();
  }, 60000);
}

test('a prompt counts its Cancel button and Escape once each', async () => {
  const page = await (await suiteBrowser('chromium')).newPage();
  await page.goto(`http://127.0.0.1:${server.port}/site/`);
  const dialog = page.locator('#edit');
  for (const [choice, count] of [['Keep name', '1'], ['Escape', '2'], ['Save', '2'], ['close', '2']]) {
    await page.getByTestId('open').click();
    if (choice === 'Escape') await page.keyboard.press(choice);
    else if (choice === 'close') await dialog.evaluate(node => node.close());
    else await dialog.getByRole('button', {name: choice}).click();
    await dialog.waitFor({state: 'hidden'});
    expect(await page.getByTestId('cancels').textContent()).toBe(count);
  }
  await page.close();
});

test('a screen reader hears the question as the name of the alert and not again in it', async () => {
  const browser = await suiteBrowser('chromium');
  const page = await browser.newPage();
  await page.goto(`http://127.0.0.1:${server.port}/site/`);
  await page.getByTestId('open-plain').click();
  const cdp = await page.context().newCDPSession(page);
  const {nodes} = await cdp.send('Accessibility.getFullAXTree');
  const heard = nodes.filter(node => !node.ignored && node.name?.value.includes('Remove this person?'));
  expect(heard.map(node => node.role.value)).toEqual(['alertdialog']);
  await page.close();
}, 30000);
