import {expect} from 'bun:test';
import {press, publishedPages} from './support/published-pages.mjs';

const {published, holdScripts} = publishedPages();

const earlyMenu = `component App:
  state log = ""
  action toggled(e: ToggleEvent):
    log = \`\${log}[\${e.oldState}-\${e.newState}]\`
  view:
    column:
      text log testId="log"
      button "Menu" popovertarget="menu"
      column id="menu" popover="auto" toggle=toggled:
        if log != "":
          text "Item" testId="item"`;

async function openBeforeScript(page) {
  await page.addInitScript(() => {
    globalThis.heard = [];
    addEventListener('toggle', e => heard.push(e.newState), true);
  });
  const start = holdScripts();
  try {
    await page.reload({waitUntil: 'commit'});
    await press(page, 'Menu');
    await page.waitForFunction(() => heard.length);
  } finally {
    start();
  }
  await page.waitForLoadState();
  await page.getByTestId('item').waitFor();
  expect(await page.evaluate(() => heard)).toEqual(['open']);
  expect(await page.getByTestId('log').textContent()).toBe('[closed-open]');
}

published('a popover opened before startup tells its app once and ignores a repeated toggle for that opening',
  'early-popover', earlyMenu, '/', async page => {
    await openBeforeScript(page);
    await page.evaluate(() => document.querySelector('[popover]').dispatchEvent(
      new ToggleEvent('toggle', {oldState: 'closed', newState: 'open'})));
    await page.keyboard.press('Escape');
    await page.waitForFunction(() => heard.length === 3);
    expect(await page.getByTestId('log').textContent()).toBe('[closed-open][open-closed]');
  });

published('a popover opened in the task that starts the page tells its app once',
  'same-task-popover', earlyMenu, '/', async page => {
    await page.addInitScript(() => {
      globalThis.heard = [];
      addEventListener('toggle', e => heard.push(document.querySelector('[data-testid=log]').textContent), true);
      // The parser delivers these records just before it runs the script that it inserted.
      new MutationObserver((records, observer) => {
        const menu = document.querySelector('[popover]');
        if (!menu || !records.some(r => [...r.addedNodes].some(n => n.localName === 'script'))) return;
        observer.disconnect();
        menu.showPopover();
      }).observe(document, {childList: true, subtree: true});
    });
    const start = holdScripts();
    try {
      await page.reload({waitUntil: 'commit'});
      await page.locator('[popover]').waitFor({state: 'attached'});
    } finally {
      start();
    }
    await page.waitForFunction(() => heard.length);
    // The app had the opening before the browser's own event came.
    expect(await page.evaluate(() => heard)).toEqual(['[closed-open]']);
    expect(await page.getByTestId('log').textContent()).toBe('[closed-open]');
  });

published('a popover moved after startup tells its app when it opens again',
  'moved-popover', earlyMenu, '/', async page => {
    await openBeforeScript(page);
    // Moving the element closes it without sending a toggle event.
    await page.evaluate(() => {
      const menu = document.querySelector('[popover]');
      menu.parentNode.insertBefore(menu, menu.nextSibling);
    });
    await press(page, 'Menu');
    await page.waitForFunction(() => heard.length === 2);
    expect(await page.getByTestId('log').textContent()).toBe('[closed-open][closed-open]');
  });
