import {expect, test} from 'bun:test';
import {join} from 'node:path';
import {heading} from './support/published-pages.mjs';
import {newPage, publish, published, follow} from './route-guards-pages.mjs';

published('cutting a background stack still requires a reset for a refused root', 'guard-cut', `routes nav:
  tab home "/" render=client
  tab other "/other" render=client:
    secret "/other/secret" render=client
      when allowed else redirect login
  tab account "/account" render=client
    when allowed else redirect login
  login "/login" render=client
component App:
  state allowed = true
  action visit(url: string):
    nav = open(nav, url)
  action refuse:
    allowed = false
  view:
    column navigationKey=\`\${top(nav).id}\`:
      text \`Visit \${top(nav).id}\` testId="visit"
      button "Secret" press=visit("/other/secret") testId="secret"
      button "Login" press=visit("/login") testId="login"
      button "Refuse" press=refuse testId="refuse"
`, '/', async page => {
  const click = id => page.getByTestId(id).click();
  const visit = () => page.getByTestId('visit').textContent();
  await click('secret');
  expect(page.url()).toEndWith('/other/secret');
  await click('login');
  expect(page.url()).toEndWith('/login');
  const before = await visit();
  await click('refuse');
  expect(page.url()).toEndWith('/login');
  const reset = await visit();
  expect(reset).not.toBe(before);
  await click('refuse');
  expect(await visit()).toBe(reset);
});

for (const target of ['login', 'join']) {
  published(`a refusal keeps the visit only at the same address when the second tab names ${target}`, `guard-visit-${target}`, `routes nav:
  tab home "/" render=client
  tab account "/account" render=client
    when allowed else redirect login
  tab club "/club" render=client
    when allowed else redirect ${target}
  login "/login" ?next: string = "" render=client
  join "/join" ?next: string = "" render=client
component App:
  state allowed = false
  state count = 0
${follow}  action permit(value: bool):
    allowed = value
  action more:
    count = count + 1
  action out:
    nav = reset(nav, "/login")
  view:
    column navigationKey=\`\${top(nav).id}\` navigate=follow:
      text \`Visit \${top(nav).id} count \${count}\` testId="visit"
      for t in nav.tabs key=t.name
        for e in t.stack key=e.id
          if e.id == top(nav).id && e.name == "login":
            Form()
      link "Account" href="/account#part"
      link "Club" href="/club#other"
      button "Allow" press=permit(true)
      button "Refuse" press=permit(false)
      button "More" press=more
      button "Out" press=out
component Form:
  state name = ""
  action typed(value: string):
    name = value
  view:
    input aria-label="Name" value=name input=typed
`, '/', async page => {
    const click = name => page.getByText(name, {exact: true}).click();
    const visit = async () => (await page.getByTestId('visit').textContent()).split(' ')[1];
    await click('Account');
    const first = await visit();
    const input = page.getByLabel('Name');
    await input.pressSequentially('Ada');
    await click('More');
    expect(await input.inputValue()).toBe('Ada');
    expect(await visit()).toBe(first);
    expect(page.url()).toEndWith('/login?next=%2Faccount%23part');
    await click('Club');
    expect(page.url()).toEndWith(`/${target}?next=%2Fclub%23other`);
    expect(await visit()).not.toBe(first);
    if (target === 'join') await page.goto(new URL('/login#anchor', page.url()).href);
    await click('Allow');
    await click('Refuse');
    expect(page.url()).toEndWith('/login');
    const login = await visit();
    await click('Allow');
    await click('Refuse');
    await click('More');
    expect(await visit()).toBe(login);
    await click('Allow');
    await click('Club');
    expect(page.url()).toEndWith('/club#other');
  });
}

for (const [where, target, visited, asked, engines] of [
  ['a page beside the tabs', 'login', '/', '/login?next=%2Fprivate', ['chromium', 'webkit', 'firefox']],
  ['the open tab', 'home', '/', '/', ['chromium']],
  ['a third tab', 'help', '/plain', '/help', ['chromium']],
]) for (const engine of engines) {
  published(`a tab that nobody was let into moves nobody when its guard names ${where}, in ${engine}`, `guard-hidden-${target}`, `routes nav:
  tab home "/" Home:
    plain "/plain" Plain
    sheet "/sheet" modal Plain
  tab private "/private" Private:
    when allowed else redirect ${target}
    detail "/detail" Private
  tab help "/help" Private
  login "/login" Private${target === 'login' ? '\n    ?next: string = ""' : ''}
  notfound render=build
component App:
  state allowed = false
  action follow(url: string):
    nav = go(nav, url)
  action pick(name: string):
    nav = select(nav, name)
  action allow(to: bool):
    allowed = to
  action enter:
    allowed = true
    nav = go(nav, "/plain")
  action out:
    nav = reset(nav, "/")
  view:
    main navigationKey=\`\${top(nav).id}\` navigationBack="back" navigate=follow width="100%" height="100%" display="flex" flex-direction="column":
      column flex=1 min-height=0 position="relative":
        outlet
      row role="tablist" aria-label="Sections":
${['home', 'private', 'help'].map(tab => `        button "${tab}" role="tab" aria-controls="panel-${tab}" aria-selected=(nav.tab == "${tab}") press=pick("${tab}")\n`).join('')}      text top(nav).url testId="url"
      button "Allow" press=allow(true)
      button "Refuse" press=allow(false)
      button "Enter" press=enter
      button "Out" press=out
component Home:
  view:
    column:
      link "Plain" href=path("plain")
      link "Sheet" href=path("sheet")
component Plain:
  view:
    text "Plain page"
component Private:
  view:
    link "Detail" href=path("detail")
`, '/', async page => {
    const at = (page, url) => page.waitForFunction(url =>
      document.querySelector('[data-testid=url]')?.textContent === url && location.pathname + location.search === url, url);
    const pick = name => page.getByRole('tab', {name}).click();
    const press = name => page.getByRole('button', {name}).press('Enter');
    await at(page, '/');
    await page.getByRole('link', {name: 'Sheet'}).click();
    await at(page, '/sheet');
    await page.goBack();
    await at(page, '/');
    // A turn that is refused lets nobody in.
    await page.evaluate(() => {
      const {pushState} = history;
      window.asks = 0;
      history.pushState = () => { window.asks++; throw new DOMException('refused', 'SecurityError'); };
      window.allow = () => { history.pushState = pushState; };
    });
    await press('Enter');
    await page.waitForFunction(() => window.asks);
    await page.evaluate(() => window.allow());
    await page.getByRole('link', {name: 'Plain'}).click();
    await at(page, '/plain');
    // The page of the refused tab is still the visit of the launch, also after a reload.
    expect(await page.evaluate(() => navigation.currentEntry.getState().router.tabs[1][1])).toEqual([[1, 'private', '/private', 'private', [], '']]);
    await page.reload();
    await at(page, '/plain');
    // The tab is refused in another window of the app too, which leaves this one alone.
    const other = await page.context().newPage();
    await other.goto(new URL('/', page.url()).href);
    await at(other, '/');
    await other.close();
    await at(page, '/plain');
    await pick('private');
    await at(page, target === 'home' ? '/' : asked);
    await pick('home');
    await at(page, visited);

    // Losing the access leads to the page that the guard names, also where the visitor has not
    // opened the tab. That happens once.
    for (const open of [false, true]) {
      await press('Allow');
      if (open) {
        await pick('private');
        await page.getByRole('link', {name: 'Detail'}).last().click();
        await at(page, '/detail');
      }
      await pick('home');
      if (await page.evaluate(() => location.pathname) === '/') await page.getByRole('link', {name: 'Plain'}).click();
      await at(page, '/plain');
      await press('Refuse');
      await at(page, asked.replace('private', 'plain'));
      await pick('home');
      await page.getByRole('link', {name: 'Plain'}).click();
      await at(page, '/plain');
      expect(await page.evaluate(() => JSON.stringify(navigation.currentEntry.getState().router))).not.toContain('/detail');
      // A typed address starts a document, whose visits are new too.
      await page.goto(new URL('/plain', page.url()).href);
      await at(page, '/plain');
    }
  }, [], {}, engine);
}

// The view can ask the first guard. The page of the second one stays mounted.
for (const [what, name, guard, engines, resets = true] of [
  ['that the view asks', 'guard-last-person', 'person != ""', ['chromium', 'webkit', 'firefox']],
  ['that the view cannot ask', 'guard-last-mounted', 'person != "" && zero + 1 == 1', ['chromium']],
  ['in an app that never calls reset', 'guard-last-no-reset', 'person != ""', ['chromium'], false],
]) for (const engine of engines) {
  published(`a tab with a guard ${what} keeps nothing of the last person, in ${engine}`, name, `routes nav:
  tab home "/" Home
  tab account "/account" Account:
    ?q: string = ""
    when ${guard} else redirect login
  login "/login" Home
    ?next: string = ""
  notfound render=build
component App:
  state person = ""
  state zero = 0
  state count = 0
  provide:
    person
  action enter(name: string):
    person = name
  action slip:
    nav = select(open(nav, "/account"), "home")
    person = ""
${resets ? '  action join:\n    person = "Ann"\n    nav = reset(nav, "/")\n' : ''}  action more:
    count = count + 1
  action visit(url: string):
    nav = open(nav, url)
  action pick(name: string):
    nav = select(nav, name)
  view:
    main navigationKey=\`\${top(nav).id}\` navigate=visit width="100%" height="100%" display="flex" flex-direction="column":
      column flex=1 min-height=0 position="relative":
        outlet
      row role="tablist" aria-label="Sections":
${['home', 'account'].map(tab => `        button "${tab}" role="tab" aria-controls="panel-${tab}" aria-selected=(nav.tab == "${tab}") press=pick("${tab}")\n`).join('')}      text top(nav).url testId="url"
      button "Ann" press=enter("Ann")
      button "Bo" press=enter("Bo")
      button "Out" press=enter("")
      button "Slip" press=slip
${resets ? '      button "Join" press=join\n' : ''}      button \`More \${count}\` press=more
      button "Find" press=visit("/account?q=hidden#part")
component Home:
  view:
    text "Home"
component Account:
  inject:
    person: string
  state draft = ""
  state owner = person
  action write(value: string):
    draft = value
  view:
    column:
      text \`Rows of \${person}\`
      text \`Opened by \${owner}\`
      input value=draft input=write aria-label="Draft"
`, '/', async (page, mode) => {
    const at = url => page.waitForFunction(url =>
      document.querySelector('[data-testid=url]')?.textContent === url && location.pathname + location.search === url, url);
    const press = name => page.getByRole('button', {name}).press('Enter');
    const pick = name => page.getByRole('tab', {name}).click();
    const router = () => page.evaluate(() => JSON.stringify(navigation.currentEntry.getState().router));
    await at('/');
    // The address that a refused visitor asked for does not wait for the next person.
    await press('Find');
    await at('/login?next=%2Faccount%3Fq%3Dhidden%23part');
    await pick('home');
    await at('/');
    expect(await router()).not.toMatch(/hidden|part/);
    const clean = async () => {
      await page.getByText('Rows of Bo').last().waitFor();
      expect(await page.getByText('Opened by Ann').count()).toBe(0);
      expect(await page.locator('input').evaluateAll(inputs => inputs.filter(input => input.value).length)).toBe(0);
    };
    if (!resets) {
      // Nothing marks the entries from before the sign-out, and a document that starts at one has
      // its tabs again: here the account that Ann opened from it.
      const index = () => page.evaluate(() => navigation.currentEntry.index);
      await press('Ann');
      const left = await index();
      await pick('account');
      await at('/account');
      await page.getByLabel('Draft').fill('written');
      await pick('home');
      await at('/');
      await press('Out');
      await at('/login?next=%2F');
      await pick('home');
      await at('/');
      const steps = left - await index() - 1;
      await page.goto('about:blank');
      await page.evaluate(steps => { setTimeout(() => history.go(steps)); }, steps);
      // A development page makes its tabs new there.
      await at(mode === 'release' ? '/login?next=%2F' : '/');
      await press('Bo');
      await pick('account');
      await at('/account');
      await clean();
      return;
    }
    // Ann opens the account at two addresses, or only signs in. The app keeps the person in its
    // state, so a reload and a new document sign out too. Another version of the app has not noted
    // which tabs are clean. One action can also make a new visit of the account and sign out.
    const generation = () => page.evaluate(() => navigation.currentEntry.getState().authGen);
    const type = () => page.goto(new URL('/', page.url()).href);
    const outs = [[() => press('Out')], [() => page.reload()], [type], [async () => {
      await page.evaluate(() => sessionStorage.clear());
      await page.reload();
    }], [() => press('Slip')], [type, 'full']];
    // Signing in with a reset does not keep the other windows from hearing of the sign-out after it.
    await press('Join');
    await at('/');
    const joined = await generation();
    await press('Out');
    await at('/login?next=%2F');
    expect(Number(await generation())).toBeGreaterThan(Number(joined));
    await pick('home');
    await at('/');
    for (const [open, url] of [[null, '/'], [() => pick('account'), '/account'], [() => press('Find'), '/account?q=hidden']])
      for (const [out, full] of outs) {
        // The storage has no room for what changes when Ann signs in.
        if (full) await page.evaluate(() => {
          Storage.prototype.setItem = () => { throw new DOMException('full', 'QuotaExceededError'); };
        });
        await press('Ann');
        if (open) {
          await open();
          await at(url);
          await page.getByLabel('Draft').fill('written');
          await pick('home');
        }
        await at('/');
        const before = await generation();
        await out();
        await at('/login?next=%2F');
        expect(Number(await generation())).toBeGreaterThan(Number(before));
        expect(await page.evaluate(() => JSON.stringify(navigation.currentEntry.getState()))).not.toMatch(/Ann|written|hidden|part/);
        await pick('home');
        await at('/');
        const left = await router();
        await press('More');
        expect(await router()).toBe(left);

        await press('Bo');
        await pick('account');
        await at('/account');
        await clean();
        // An entry of the browser's history from before the sign-out brings nothing back. Back to
        // another document signs Bo out.
        if (open && out !== type) {
          do await page.goBack();
          while (await page.evaluate(() => location.pathname + location.search) !== url);
          await at(url);
          await clean();
        }
        await page.goto(new URL('/', page.url()).href);
        await at('/login?next=%2F');
        await pick('home');
      }
  }, [], {}, engine);
}

published('a tab that a guard still lets in after a reset is reset when it is refused too', 'guard-two-roles', `type Session = {
  admin: bool,
  member: bool,
  name: string,
}
source getSession() -> Session:
  url "https://session.invalid/session"
routes nav:
  tab home "/" Home
  tab admin "/admin" Home:
    when session.admin else redirect login
  tab club "/club" Club:
    when session.member else redirect login
  login "/login" Home
component App:
  resource session = getSession() as shape Session else empty()
  provide:
    session
  action ask:
    refresh session
  action pick(name: string):
    nav = select(nav, name)
  action out:
    nav = reset(nav, "/login")
  view:
    main navigationKey=\`\${top(nav).id}\` width="100%" height="100%" display="flex" flex-direction="column":
      column flex=1 min-height=0 position="relative":
        outlet
      row role="tablist" aria-label="Sections":
${['home', 'admin', 'club'].map(tab => `        button "${tab}" role="tab" aria-controls="panel-${tab}" aria-selected=(nav.tab == "${tab}") press=pick("${tab}")\n`).join('')}      text top(nav).url testId="url"
      text session.name testId="name"
      button "Ask" press=ask
      button "Out" press=out
component Home:
  view:
    text "Home"
component Club:
  inject:
    session: Session
  state owner = session.name
  view:
    text \`Opened by \${owner}\`
`, '/', async page => {
  let json = {admin: true, member: true, name: 'Ann'};
  await page.route('https://session.invalid/**', route =>
    route.fulfill({json, headers: {'access-control-allow-origin': '*'}}));
  const shows = (id, text) => page.waitForFunction(([id, text]) =>
    document.querySelector(`[data-testid=${id}]`)?.textContent === text, [id, text]);
  const pick = name => page.getByRole('tab', {name}).click();
  const answer = async (member, name) => {
    json = {admin: false, member, name};
    await page.getByRole('button', {name: 'Ask'}).press('Enter');
    await shows('name', name);
  };
  await page.goto(new URL('/', page.url()).href);
  await shows('name', 'Ann');
  await answer(true, 'Ann, a member');
  await shows('url', '/login');
  // The reset has made the club anew and draws it for Ann. No turn follows in this document.
  json = {admin: false, member: false, name: 'nobody'};
  await page.reload();
  await shows('name', 'nobody');
  for (const url of ['/login', '/']) {
    await pick('home');
    await shows('url', url);
  }
  await answer(true, 'Bo');
  await pick('club');
  await page.getByText('Opened by Bo').last().waitFor();
  expect(await page.getByText('Opened by Ann').count()).toBe(0);
});

for (const [what, name, routes, path, to, place] of [
  ['above a refused first page', 'guard-under', `  home "/"
    when "no" == "yes" else redirect login
  login "/login"`, '/#part', '/login?next=%2F%23part', 'Depth 2'],
  ['in a tab of its own', 'guard-login-tab', `  tab home "/"
  tab account "/account"
    when "no" == "yes" else redirect login
  tab login "/login"`, '/account', '/login?next=%2Faccount', 'Depth 1 login'],
]) published(`a login page ${what} opens once`, name, `routes nav:
${routes}
    ?next: string = ""
component App:
  state count = 0
  action more:
    count = count + 1
  view:
    column:
      h1 top(nav).name
      text \`Depth \${depth(nav)}${place.endsWith('login') ? ' \${nav.tab}' : ''}\`
      text \`Visit \${top(nav).id} count \${count}\` testId="visit"
      button "More" press=more
`, path, async page => {
  await heading(page, 'login');
  await page.getByText(place, {exact: true}).waitFor();
  const [, visit] = (await page.getByTestId('visit').textContent()).split(' ');
  await page.getByRole('button', {name: 'More'}).press('Enter');
  await page.getByText(`Visit ${visit} count 1`, {exact: true}).waitFor();
  expect(page.url()).toEndWith(to);
});

const byState = ['allowed', 'allowed = true'], byServer = ['session.signedIn', 'refresh session'];
const inTabs = guard => `  tab home "/" render=client Home
  tab account "/account" render=client Account:
    when ${guard} else redirect login
  login "/login" render=client Login`;
const first = (guard, modal = '') => `  account "/" render=client Account
    when ${guard} else redirect login
  login "/login"${modal} render=client Login`;
for (const [where, name, routes, [guard, enter], paths] of [
  ['in a closed tab', 'refused-tab-state', inTabs, byState, ['/', '/account']],
  ['in a closed tab, by the answer of a server', 'refused-tab-server', inTabs, byServer, ['/', '/account']],
  ['under the login page', 'refused-first', first, byServer, ['/', '/login']],
  ['behind a modal login page', 'refused-modal', guard => first(guard, ' modal'), byState, ['/', '/login']],
]) published(`a refused page has no view and no request ${where}`, name, `type Session = {
  signedIn: bool,
  name: string,
}
source getSession() -> Session:
  url "https://session.invalid/session"
source getProfile() -> Session:
  url "https://session.invalid/profile"
routes nav:
${routes(guard)}
component App:
  state allowed = false
  resource session = getSession() as shape Session else empty()
  action enter:
    ${enter}
  view:
    column:
      button "Enter" press=enter
      outlet
component Home:
  view:
    h1 "Home"
component Account:
  resource profile = getProfile() as shape Session
  view:
    h1 \`Account of \${profile.name}\`
component Login:
  view:
    h1 "Login"
`, '/', async page => {
  const asked = [];
  let signedIn = false;
  await page.route('https://session.invalid/**', route => {
    asked.push(new URL(route.request().url()).pathname);
    return route.fulfill({json: {signedIn, name: 'Ann'}, headers: {'access-control-allow-origin': '*'}});
  });
  // A refused page leads to the login page if it is open or under the open page.
  for (const path of paths) {
    const answered = page.waitForResponse('https://session.invalid/session');
    await page.goto(new URL(path, page.url()).href);
    await heading(page, name.startsWith('refused-tab') && path === '/' ? 'Home' : 'Login');
    await answered;
    expect(await page.locator('h1', {hasText: 'Account'}).count()).toBe(0);
    expect(asked).not.toContain('/profile');
  }
  signedIn = true;
  await page.getByRole('button', {name: 'Enter'}).press('Enter');
  await page.locator('h1', {hasText: 'Account of Ann'}).waitFor({state: 'attached'});
  expect(asked.at(-1)).toBe('/profile');
});

for (const [what, history, guard, initial, from, shown, to, next] of [
  ['leaves the address around it alone', 'memory', '"no" == "yes"', '/private', '/around#part', 'login', '/around#part', '/private'],
  ['keeps the fragment it was given for the login page', 'memory', '"no" == "yes"', '/private#part', '/around', 'login', '/around', '/private#part'],
  ['does not take the fragment around it for its own', 'memory', 'fragment(top(nav)) != ""', '/private', '/around#part', 'login', '/around#part'],
  ['reads the fragment of the address it was given', 'memory', 'fragment(top(nav)) != ""', '/private#part', '/around', 'private', '/around'],
  ['reads the fragment of its address in the hash', 'hash', 'fragment(top(nav)) != ""', '/', '/around#/private#part', 'private', '/around#/private#part'],
  ['changes the address it owns', 'document', '"no" == "yes"', '/private', '/private#part', 'login', '/login?next=%2Fprivate%23part'],
]) test(`a guard of an embedded app ${what}`, async () => {
  const {site} = publish('guard-embed', `routes nav:
  home "/"
  private "/private"
    when ${guard} else redirect login
  login "/login"
    ?next: string = ""
component App:
  view:
    column:
      h1 top(nav).name
      text top(nav).url
`, '--embed', '--history', history);
  const server = Bun.serve({hostname: '127.0.0.1', port: 0, fetch: request => {
    const {pathname} = new URL(request.url);
    return pathname.endsWith('.js') ? new Response(Bun.file(join(site, pathname))) :
      new Response(`<div id="host"></div><script type="module">import {mount} from '/index.js';
mount(document.getElementById('host'), {initialUrl: '${initial}'});</script>`, {headers: {'content-type': 'text/html'}});
  }});
  const page = await newPage();
  try {
    await page.goto(new URL(from, server.url).href);
    await heading(page, shown);
    expect(page.url()).toBe(new URL(to, server.url).href);
    if (next) await page.getByText(`/login?next=${encodeURIComponent(next)}`, {exact: true}).waitFor();
  } finally {
    await page.close();
    server.stop(true);
  }
}, 120000);
