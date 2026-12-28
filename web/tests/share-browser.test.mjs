// A share that a mutation sends: it opens the sheet from the press itself, and one that ends after
// the login has changed answers nobody (LLP 1069.003). A stand-in takes the place of the sheet.
import {expect} from 'bun:test';
import {login, session, withLogin} from './auth-cookie/login.mjs';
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
