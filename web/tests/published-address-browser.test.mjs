import {expect} from 'bun:test';
import {prose, publishedPages} from './support/published-pages.mjs';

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

published("a component's own action opens a route", 'address-relay', `routes nav:
  home "/"
  second "/second"
component App:
  action show:
    nav = go(nav, "/second")
  action follow(url: string):
    nav = go(nav, url)
  view:
    column navigationKey=\`\${top(nav).id}\` navigate=follow:
      if top(nav).name == "home":
        link "Second" href="/second"
        Opener(go=show)
${prose}
      if top(nav).name == "second":
        h1 "Second"
        Opener(go=show)
${prose}
component Opener(go: action()):
  action open:
    go()
  view:
    button "Open" press=open
`, '/', async page => {
  await page.getByRole('button', {name: 'Open'}).click();
  await page.getByRole('heading', {name: 'Second'}).waitFor();
  expect(new URL(page.url()).pathname).toBe('/second');
});

// An element that is drawn again loses what a person scrolled or selected before the script ran.
published('a page opened as it was built keeps every element', 'address-kept', `routes nav:
  home "/"
  other "/other" render=request
  notfound render=build
component App:
  state total = 0
  action count:
    total = total + 1
  action follow(url: string):
    nav = go(nav, url)
  task timer when true:
    after(300, count)
  view:
    column testId="page" navigationKey=\`\${top(nav).id}\` navigate=follow:
      if top(nav).name == "home":
        link "Other" href="/other"
        Card()
        text fragment(top(nav))
${prose}
      if top(nav).name == "other":
        Card()
        text \`Count \${total} \${searchParam(top(nav), "q")}\`
${prose}
component Card:
  view:
    column height=40 overflow-y="auto":
      text "Card" height=80
`, '/', async page => {
  await page.addInitScript(() => {
    const parsed = new MutationObserver(records => {
      const nodes = records.flatMap(({addedNodes}) => [...addedNodes]);
      for (const node of nodes) node.built = true;
      // The parser has reached the script after the view, which has not run yet.
      if (nodes.some(node => node.localName === 'script' && node.previousElementSibling?.matches('[data-testid=page]'))) parsed.disconnect();
    });
    parsed.observe(document, {childList: true, subtree: true});
  });
  await page.reload();
  await page.getByText('Card', {exact: true}).waitFor();
  expect(await page.getByTestId('page').evaluate(view =>
    [...view.querySelectorAll('*')].filter(node => !node.built).map(node => node.textContent))).toEqual([]);
});
