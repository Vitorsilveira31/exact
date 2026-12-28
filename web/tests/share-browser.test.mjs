// A share that a mutation sends: it opens the sheet from the press itself, and one that ends after
// the login has changed answers nobody (LLP 1069.003). A stand-in takes the place of the sheet.
// The last test shows a file of the app in a tab of its own.
import {expect, test} from 'bun:test';
import {login, session, withLogin} from './auth-cookie/login.mjs';
import {published as eventPage} from './support/event-pages.mjs';
import {press, prose, publishedPages, text} from './support/published-pages.mjs';

const source = `routes nav:
  home "/" render=build
  second "/second" render=build
  notfound render=build
component App:
  mutation outcome as shape string
  action send:
    send outcome = share(url="/word")
  action visit(url: string):
    nav = push(nav, url)
  view:
    column:
      button "Share" press=send
      text (failed(outcome) ? "failed" : pending(outcome) ? "open" : outcome ?? "none") testId="outcome"
      if top(nav).name == "home":
        link "Second" href="/second" press=visit("/second")
${prose}
      if top(nav).name == "second":
        link "Home" href="/" press=visit("/")
${prose}
`;
const sheet = () => {
  window.shares = [];
  Object.defineProperty(Navigator.prototype, 'share', {configurable: true, value() {
    window.shares.push(navigator.userActivation.isActive);
    return new Promise(done => { window.hand = done; });
  }});
};
const shows = (page, outcome) => page.waitForFunction(text =>
  document.querySelector('[data-testid=outcome]')?.textContent === text, outcome);

const issuer = 'http://127.0.0.1:8787';
const manifest = JSON.stringify({
  app: {id: 'com.example.word', name: 'Word'},
  auth: {
    kind: 'oauth2-pkce', issuer, authorizationEndpoint: issuer + '/oauth/authorize',
    tokenEndpoint: issuer + '/oauth/token', clientId: 'word-ios', scopes: ['openid'],
    callback: 'com.example.word:/oauth', secret: 'auth.access_token',
    web: {kind: 'cookie-session', session: '/auth/session', signIn: '/auth/sign-in', signOut: '/auth/sign-out'},
  },
});
const account = `type Account = { state: string, subject: string, error: string }
type Done = { ok: bool, code: string, message: string, retryable: bool }
component App:
  state ended = 0
  resource account = exactAccount() as shape Account
  mutation out as shape Done
  mutation outcome as shape string then more
  action more:
    ended = ended + 1
  action leave:
    send out = exactSignOut()
  action send:
    send outcome = share(url="/word")
  view:
    column:
      text account.state testId="state"
      text account.subject testId="subject"
      button "Share" press=send
      button "Sign out" press=leave
      text \`\${ended} \${pending(outcome) ? "open" : outcome ?? "none"}\` testId="outcome"
`;

const {published} = publishedPages('chromium');

published('the sheet opens from the press, however slow a script of the page is', 'late', source, '/', async (page, build) => {
  // A development page always loads its scripts as files, from the same machine.
  if (build === 'development') return;
  await page.addInitScript(sheet);
  // The browser takes a press for recent for five seconds.
  await page.route(/\.m?js$/, async route => {
    await Bun.sleep(5500);
    await route.continue();
  });
  await page.goto(new URL('/second', page.url()).href, {waitUntil: 'commit'});
  await press(page, 'Share');
  await page.waitForFunction(() => window.shares.length, null, {timeout: 8000});
  expect(await page.evaluate(() => window.shares)).toEqual([true]);
  await page.evaluate(() => window.hand());
  await shows(page, 'handoff');
});

published('a share that ends after a sign-out answers nobody', 'login', account, null, async (page, _, html) => {
  let user = login('Kit'), hold;
  const answers = {
    '/': () => new Response(html, {headers: {'Content-Type': 'text/html'}}),
    '/auth/session': async () => { await hold; return session(user); },
    '/auth/sign-out': request => withLogin(request, user, () => {
      user = null;
      return Response.json({ok: true, code: '', message: '', retryable: false});
    }),
  };
  await page.addInitScript(sheet);
  await page.route(issuer + '/**', async route => {
    const asked = route.request(), {pathname} = new URL(asked.url());
    const answer = await answers[pathname]?.(new Request(asked.url(), {headers: await asked.allHeaders()}))
      ?? new Response(null, {status: 404});
    await route.fulfill({status: answer.status, headers: Object.fromEntries(answer.headers), body: await answer.text()});
  });
  await page.goto(issuer + '/');
  const state = value => page.waitForFunction(text =>
    document.querySelector('[data-testid=state]')?.textContent === text, value);
  await state('signed-in');
  await press(page, 'Share');
  await shows(page, '0 open');
  let answer;
  hold = new Promise(done => { answer = done; });
  await press(page, 'Sign out');
  // While the login changes, a share is refused before it opens a sheet.
  await press(page, 'Share');
  expect(await page.evaluate(() => window.shares)).toEqual([true]);
  answer();
  await state('signed-out');
  await page.evaluate(() => window.hand());
  await page.waitForTimeout(200);
  expect(await text(page, 'outcome')).toBe('0 none');
}, [], {'app.json': manifest});

test('a file of the app opens in a tab without an opener, and a document with scripts is saved', async () => {
  await eventPage(`component App:
  action show(path: string):
    showFile(path, title="Plan")
  view:
    column:
      for path in ["app:/data/plan.txt", "app:/data/dot.png", "app:/data/plan.html", "app:/data/plan.svg"] key=path:
        button path press=show(path)
`, async page => {
    for (const [name, type, shown] of [
      ['plan.txt', 'text/plain', body => body.innerText], ['dot.png', 'image/png', body => body.querySelector('img').naturalWidth],
    ]) {
      const [tab] = await Promise.all([
        page.context().waitForEvent('page'), page.getByRole('button', {name: `app:/data/${name}`}).click()]);
      await tab.waitForLoadState();
      expect(await tab.evaluate(() => [opener, document.contentType])).toEqual([null, type]);
      expect(await tab.evaluate(`(${shown})(document.body)`)).toBe(name === 'dot.png' ? 1 : '<script>ran</script>');
      await tab.close();
    }
    for (const name of ['plan.html', 'plan.svg']) {
      const [saved] = await Promise.all([
        page.waitForEvent('download'), page.getByRole('button', {name: `app:/data/${name}`}).click()]);
      expect(saved.suggestedFilename()).toBe(`Plan.${name.split('.')[1]}`);
      expect(page.context().pages()).toHaveLength(1);
    }
    // This frame allows no tab, so the file is saved.
    await page.evaluate(() => {
      const frame = document.createElement('iframe');
      frame.sandbox = 'allow-scripts allow-same-origin allow-downloads';
      frame.src = '/?frame';
      document.body.append(frame);
    });
    const [saved] = await Promise.all([
      page.waitForEvent('download'), page.frameLocator('iframe').getByRole('button', {name: 'app:/data/plan.txt'}).click()]);
    expect(saved.suggestedFilename()).toBe('Plan.txt');
    expect(page.context().pages()).toHaveLength(1);
  }, `const script = "<script>ran</script>"
const dot = Uint8Array.from(atob("iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mNk+M9QDwADhgGAWjR9awAAAABJRU5ErkJggg=="), c => c.charCodeAt(0))
const types: Record<string, string> = { txt: "text/plain", png: "image/png", html: "text/html", svg: "image/svg+xml" }

export function shareFiles(paths: string[]) {
  return paths.map(path => {
    const name = path.slice("app:/data/".length), type = types[name.split(".")[1]]
    return new File([type === "image/png" ? dot : script], name, { type })
  })
}
`, [], {module: 'app.ts'});
}, 30000);
