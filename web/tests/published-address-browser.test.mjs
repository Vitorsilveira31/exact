import {expect} from 'bun:test';
import {publishedPages} from './support/published-pages.mjs';

const {published} = publishedPages();

// Each page is built once for its path, and its address chooses another arm of an `if`.
const arms = declared => `routes nav:
  home "/"
  notfound render=build
component App:
${declared}
  derive section = searchParam(top(nav), "page")
  action next:
    nav = go(nav, "/?page=second")
  view:
    column testId="page":
      if section == "third":
        text "Third"
      elif section == "second":
        row:
          text "Second"
          button "Two" press=next
        text "Sample"
        button "Second action" press=next
      else:
        column:
          row:
            text word
          text "More"
        row:
          button "One" press=next
        text "Footer"
`;
const second = 'Second Two Sample Second action';
const first = 'First More One Footer';
for (const [what, slug, source] of [
  ['the time', 'address-time', arms('  resource time = exactTime()\n  derive word = time.utcOffset < 9999 ? "First" : ""')],
  ['the window', 'address-window', `type Window = {width: number}\n` + arms('  resource window = exactViewport() as shape Window\n  derive word = window.width >= 0 ? "First" : ""')],
]) published(`a page with ${what} opens, reloads and returns as its address says`, slug, source, '/', async page => {
  const shows = text => page.waitForFunction(text => {
    const words = [], walk = document.createTreeWalker(document.querySelector('[data-testid=page]'), NodeFilter.SHOW_TEXT);
    while (walk.nextNode()) words.push(walk.currentNode.data);
    return words.join(' ') === text;
  }, text, {timeout: 5000}).catch(async () => {
    expect(await page.getByTestId('page').innerText()).toBe(text);
  });
  await shows(first);
  await page.goto(new URL('/?page=second', page.url()).href);
  await shows(second);
  await page.reload();
  await shows(second);
  await page.goto(new URL('/?page=third', page.url()).href);
  await shows('Third');
  await page.goBack();
  await shows(second);
  await page.goBack();
  await shows(first);
  await page.goForward();
  await shows(second);
  await page.getByRole('button', {name: 'Second action'}).click();
  expect(new URL(page.url()).search).toBe('?page=second');
});

published('a reloaded page shows the arm that its earlier visits choose', 'address-depth', `routes nav:
  home "/" render=build
  item "/item" render=build
component App:
  resource time = exactTime()
  derive word = time.utcOffset < 9999 ? "Item" : ""
  action open:
    nav = push(nav, "/item?from=home")
  view:
    column testId="page":
      if top(nav).name == "home":
        button "Open" press=open
      elif depth(nav) > 1 && searchParam(top(nav), "from") == "home":
        text "Under home"
        button "More" press=open
      else:
        button "Open" press=open
        text word
`, '/', async page => {
  await page.getByRole('button', {name: 'Open'}).click();
  await page.waitForURL('**/item?from=home');
  await page.getByText('Under home', {exact: true}).waitFor();
  await page.reload();
  await page.getByText('Under home', {exact: true}).waitFor();
  expect(await page.getByTestId('page').innerText()).toBe('Under home\nMore');
});
