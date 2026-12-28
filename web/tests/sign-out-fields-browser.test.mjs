// After a sign-out, a page that loads again shows the next person nothing that the last one typed
// (LLP 1172.007.000 D5).
import {describe, expect} from 'bun:test';
import {publishedPages} from './support/published-pages.mjs';

const source = `routes nav:
  notes "/" Notes:
    when me != "" else redirect login
    note "/note" Note
  login "/login" Login
  notfound render=build
component App:
  state me = "" persist
  provide:
    signIn
    signOut
  action signIn(name: string):
    me = name
    nav = reset(nav, path("notes"))
  action signOut:
    me = ""
    nav = reset(nav, path("login"))
  view:
    main:
      outlet
component Login:
  inject:
    signIn: action(string)
  state name = ""
  view:
    column:
      input bind=name aria-label="Name" testId="name"
      button "Sign in" press=signIn(name) testId="sign-in"
component Notes:
  inject:
    signOut: action()
  view:
    column:
      link "New" href=path("note") testId="new"
      button "Sign out" press=signOut testId="sign-out"
component Note:
  inject:
    signOut: action()
  state text = ""
  state more = ""
  state urgent = false
  state kind = "tap"
  view:
    column:
      input bind=text aria-label="Text" testId="text"
      textarea bind=more aria-label="More" testId="more"
      input type="checkbox" bind=urgent aria-label="Urgent" testId="urgent"
      select bind=kind aria-label="Kind" testId="kind":
        option "Tap" value="tap"
        option "Sink" value="sink"
      link "Next" href=path("login") testId="next"
      text \`\${text}|\${more}|\${urgent}|\${kind}\` testId="state"
      button "Sign out" press=signOut testId="sign-out"
`;
// The published page holds the form here, so the browser fills it before any script runs.
const drawn = source.replace('    when me != "" else redirect login\n', '');
const apps = [['with a guard', source], ['without a guard', drawn]];
const TYPED = ['Tap drips', 'In the hall', true, 'sink', 'Tap drips|In the hall|true|sink'];
const EMPTY = ['', '', false, 'tap', '||false|tap'];
const shown = (page, id) => page.getByTestId(id).filter({visible: true});
const fields = async page => [
  await shown(page, 'text').inputValue(), await shown(page, 'more').inputValue(),
  await shown(page, 'urgent').isChecked(), await shown(page, 'kind').inputValue(),
  await shown(page, 'state').textContent(),
];
const holds = (page, values) => page.waitForFunction(text => [...document.querySelectorAll('[data-testid=state]')]
  .some(node => node.textContent === text), values[4]);
async function signIn(page, name) {
  await shown(page, 'name').fill(name);
  await shown(page, 'sign-in').click();
  await shown(page, 'new').waitFor();
}
async function nextPerson(page) {
  await shown(page, 'sign-out').click();
  await signIn(page, 'Oren');
}
async function write(page) {
  await shown(page, 'text').fill(TYPED[0]);
  await shown(page, 'more').fill(TYPED[1]);
  await shown(page, 'urgent').check();
  await shown(page, 'kind').selectOption(TYPED[3]);
  expect(await fields(page)).toEqual(TYPED);
}
async function secondTab(page) {
  await signIn(page, 'Kit');
  const other = await page.context().newPage();
  other.setDefaultTimeout(10000);
  await other.goto(new URL('/note', page.url()).href);
  await write(other);
  return other;
}
// A new visit has the app's own page and no older document behind it.
const started = page => page.waitForFunction(() => document.readyState === 'complete'
  && !document.querySelector('plaintext') && document.querySelector('[data-testid=state],[data-testid=name]'));
const elsewhere = async page => {
  const url = new URL('/elsewhere.txt', page.url()).href;
  await page.route(url, route => route.fulfill({contentType: 'text/html', body: '<p>Elsewhere'}));
  await page.goto(url);
};
const back = page => page.evaluate(() => { setTimeout(() => history.back(), 0); });
async function returns(page) {
  await back(page);
  await page.waitForFunction(() => location.pathname !== '/elsewhere.txt');
}
// Counts the documents that a tab loads from now on.
function documents(page) {
  const seen = [];
  page.on('request', request => {
    if (request.isNavigationRequest()) seen.push(request.url());
  });
  return seen;
}
// A closed tab that is reopened gets its `sessionStorage` and its text back. Firefox gives the
// text once, between `load` and `pageshow`, to the document that is there at that moment.
async function reopen(page, meanwhile) {
  const kept = await page.evaluate(() => Object.entries(sessionStorage)), url = page.url();
  await meanwhile?.();
  const tab = await page.context().newPage();
  await tab.addInitScript(([kept, [text, more, urgent, kind]]) => {
    if (window.name === '') for (const [key, value] of kept) sessionStorage.setItem(key, value);
    window.name ||= 'restored';
    addEventListener('load', () => {
      if (window.name === 'filled') return;
      window.name = 'filled';
      for (const [id, value] of Object.entries({text, more, kind, urgent})) {
        const field = document.querySelector(`[data-testid=${id}]`);
        if (!field) continue;
        if (id === 'urgent') field.checked = value;
        else field.value = value;
        for (const type of ['input', 'change']) field.dispatchEvent(new Event(type, {bubbles: true}));
      }
    });
  }, [kept, TYPED]);
  await tab.goto(url);
  return tab;
}

for (const engine of ['chromium', 'firefox', 'webkit']) describe(engine, () => {
  const {published, holdScripts} = publishedPages(engine);
  published('a person who stays signed in keeps a draft', 'fields-same', source, '/login', async page => {
    await signIn(page, 'Kit');
    await shown(page, 'new').click();
    await write(page);
    // The tab has loaded nothing since the `reset` of the sign-in.
    const tab = await reopen(page);
    await holds(tab, TYPED);
    const loads = documents(page);
    await elsewhere(page);
    await returns(page);
    await holds(page, TYPED);
    expect(await fields(page)).toEqual(TYPED);
    expect(loads.length).toBeLessThanOrEqual(2);
    // A state that the app did not write says nothing about a sign-out.
    const again = documents(tab);
    await tab.evaluate(() => history.replaceState({host: 1}, ''));
    await tab.reload();
    await started(tab);
    expect(again.length).toBe(1);
  });
  for (const [title, app] of apps)
    published(`a tab that returns after the sign-out is empty ${title}`, `fields-back-${title.split(' ')[0]}`, app, '/login', async page => {
      const other = await secondTab(page);
      await elsewhere(other);
      await nextPerson(page);
      const loads = documents(other);
      await returns(other);
      await started(other);
      expect(await fields(other)).toEqual(EMPTY);
      expect(loads.length).toBeLessThanOrEqual(2);
      await other.reload();
      await started(other);
      expect(await fields(other)).toEqual(EMPTY);
    });
  for (const [title, app] of apps)
    published(`a tab that is reopened after the sign-out is empty ${title}`, `fields-reopened-${title.split(' ')[0]}`, app, '/login', async page => {
      const other = await secondTab(page);
      const tab = await reopen(other, () => nextPerson(page));
      await tab.waitForFunction(() => window.name === 'filled');
      await started(tab);
      await tab.waitForTimeout(200);
      expect(await fields(tab)).toEqual(EMPTY);
    });
  for (const [title, app] of apps)
    published(`Back in the tab of the sign-out is empty ${title}`, `fields-same-tab-${title.split(' ')[0]}`, app, '/login', async page => {
      await signIn(page, 'Kit');
      await shown(page, 'new').click();
      await write(page);
      // A `reset` replaces its own entry, so the form lies one entry further back.
      await shown(page, 'next').click();
      await signIn(page, 'Oren');
      await back(page);
      await page.waitForFunction(() => location.pathname === '/note');
      expect(await fields(page)).toEqual(EMPTY);
    });
  published('a draft stays while the browser blocks localStorage or holds the mark of an older version', 'fields-blocked', drawn, '/login', async page => {
    const login = page.url(), marks = other => other.evaluate(() => {
      const key = Object.keys(localStorage).find(key => key.startsWith('exact:af:'));
      localStorage.setItem(key, JSON.parse(localStorage.getItem(key)).g);
    });
    const blocked = await page.context().newPage();
    await blocked.addInitScript(() => Object.defineProperty(window, 'localStorage', {get() {
      throw new DOMException('Blocked', 'SecurityError');
    }}));
    for (const other of [page, blocked]) {
      other.setDefaultTimeout(5000);
      await other.goto(login);
      await signIn(other, 'Kit');
      if (other === page) await marks(other);
      await shown(other, 'new').click();
      await write(other);
      await elsewhere(other);
      await returns(other);
      await holds(other, TYPED);
    }
  });
  published('a draft stays in a tab that was loading at the sign-in', 'fields-loading', drawn, '/login', async page => {
    const other = await page.context().newPage(), start = holdScripts();
    other.setDefaultTimeout(10000);
    try {
      await other.goto(new URL('/note', page.url()).href, {waitUntil: 'commit'});
      await other.waitForFunction(() => Object.keys(sessionStorage).some(key => key.startsWith('exact:tab:')));
      await signIn(page, 'Kit');
    } finally {
      start();
    }
    await started(other);
    await write(other);
    await holds(await reopen(other), TYPED);
  });
  published('a sign-out leaves a later mark than any before it', 'fields-later', drawn, '/login', async page => {
    await signIn(page, 'Kit');
    const mark = change => page.evaluate(change => {
      const key = Object.keys(localStorage).find(key => key.startsWith('exact:af:'));
      const last = JSON.parse(localStorage.getItem(key));
      if (change) localStorage.setItem(key, JSON.stringify({...last, g: String(Number(last.g) + change)}));
      return Number(last.g);
    }, change);
    // Another tab's clock is ahead.
    const last = await mark(1e9) + 1e9;
    await shown(page, 'sign-out').click();
    await shown(page, 'name').waitFor();
    expect(await mark(0)).toBeGreaterThan(last);
  });
  published('an address that begins with two slashes stays on its site', 'fields-slashes', drawn, '/login', async page => {
    const other = await secondTab(page), address = new URL(page.url()).origin + '//other.invalid/x';
    await other.route('http://other.invalid/**', route => route.fulfill({contentType: 'text/html', body: '<p>Other'}));
    await nextPerson(page);
    const loads = documents(other);
    await other.goto(address);
    await other.waitForTimeout(500);
    expect(other.url()).toBe(address);
    // The app refuses the address and writes no mark there, so the tab's own mark counts.
    expect(loads).toEqual([address, address]);
  });
});
