import {expect} from 'bun:test';
import {readFileSync} from 'node:fs';
import {resolve} from 'node:path';
import {press, publishedPages, text} from './support/published-pages.mjs';

const {published} = publishedPages();
const hello = JSON.parse(readFileSync(resolve(import.meta.dir, '../../apps/hello/app.json'), 'utf8'));
const files = {'app.json': JSON.stringify({...hello, data: ['kind'], web_shortcuts: {in_editors: [], when_hidden: ['chord']}})};

const app = (state, view) => `component App:
  state items = ["a", "b", "c"]
  state said = ""
${state}
  action drop(item: string, before: string?, e: ReorderEvent):
    said = \`\${item}/\${before ?? "end"}/\${e.from}/\${e.to}\`
  action focused(e: FocusEvent):
    said = \`focus \${e.target}\`
  action find:
    said = querySelectorAll("[data-kind~=\\"field\\"]").join(",")
  action leave:
    blur("field")
  action chord:
    said = "chord"
  view:
${view}
`;
const list = (indent, name) => `text said testId=${name('said')}
button "Find" press=find testId=${name('find')}
input id="field" aria-label="Field" value="" focusin=focused submit=leave data-kind="field" testId=${name('field')}
button id="chord" press=chord aria-keyshortcuts="F2" display="none":
  text "Chord"
list id="order" virtualized=true reorderdrop=drop height=160 testId=${name('order')}:
  for i in items key=i:
    row height=40:
      box reorderFor="order" width=40 height=40 touch-action="none" aria-label=i
      text i`.replaceAll(/^/gm, ' '.repeat(indent));

// Drives the parts whose test ids end with `of`.
async function drive(page, of) {
  const part = name => page.getByTestId(`${name}-${of}`);
  const said = value => part('said').filter({hasText: new RegExp(`^${value}$`)}).waitFor();
  const grip = name => part('order').getByLabel(name, {exact: true});
  await part('order').locator('[data-reorderfor][tabindex="0"]').first().waitFor();
  const to = await grip('a').boundingBox();
  await grip('c').hover();
  await page.mouse.down();
  await page.mouse.move(to.x + 4, to.y + 2, {steps: 12});
  await page.mouse.up();
  await said('c/a/order/order');
  await part('field').focus();
  await said('focus field');
  await page.keyboard.press('Enter');
  await page.waitForFunction(() => document.activeElement === document.body);
  await page.keyboard.press('F2');
  await said('chord');
}

const routed = 'routes nav:\n  home "/"\n    sort "/sort/:id"\n\n' + app(`  action open(to: string):
    nav = push(nav, to)`, `    main navigationKey=\`\${top(nav).id}\` width="100%" height="100%":
      for e in stack(nav) key=e.id:
        if e.name == "home":
          column navigationKey=\`\${e.id}\`:
            button "One" press=open("/sort/1")
        if e.name == "sort":
          column navigationKey=\`\${e.id}\` position="absolute" inset=0 background-color="white":
            button "Two" press=open("/sort/2")
${list(12, name => `\`${name}-\${e.params.id}\``)}`);
const looped = app('', `    column:
      for group in ["1", "2"] key=group:
        column:
${list(10, name => `\`${name}-\${group}\``)}`);

for (const engine of ['chromium', 'webkit', 'firefox']) {
  published(`each open visit reorders its own list and reads its own ids (${engine})`,
    `visits-${engine}`, routed, '/', async page => {
      await press(page, 'One');
      await drive(page, '1');
      await page.getByTestId('find-1').click();
      expect(await text(page, 'said-1')).toBe('field');
      await press(page, 'Two');
      await drive(page, '2');
      await page.goBack();
      await page.getByTestId('order-1').waitFor();
      await drive(page, '1');
    }, [], files, engine);
  published(`each row reorders its own list and reads its own ids (${engine})`,
    `rows-${engine}`, looped, '/', async page => {
      await drive(page, '1');
      await drive(page, '2');
      await page.getByTestId('find-2').click();
      expect(await text(page, 'said-2')).toBe('field,field');
    }, [], files, engine);
}
