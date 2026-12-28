// A small app that lists a route in `web_routes.separate` and guards others (LLP 1177.022.000 D4).
// A guard or an action can open the listed page during a turn, so that turn waits for the view and
// keeps the state of the page. Each document runs under the policy its build records.
import assert from 'node:assert/strict';
import {beforeAll, test} from 'bun:test';
import {mkdirSync, readdirSync, readFileSync, writeFileSync} from 'node:fs';
import {join} from 'node:path';
import {withPublicationHost} from './publication-host.mjs';
import {suiteBrowser} from '../../../tools/browser/launch.mjs';

const source = `routes nav:
  home "/" render=request
  admin "/admin" render=request
  private "/private" render=request
    when signed else redirect home
  vault "/vault" render=request
    when signed else redirect admin
component App:
  state n = 0
  state signed = false
  action inc:
    n = n + 1
  action sign:
    signed = !signed
  action jump:
    nav = push(nav, path("admin"))
  action follow(url: string):
    nav = go(nav, url)
  view:
    column navigationKey="main" navigate=follow:
      link "Admin" href="/admin" testId="admin"
      link "Private" href="/private" testId="private"
      link "Vault" href="/vault" testId="vault"
      button press=inc testId="count":
        text \`count \${n}\`
      button "Sign" press=sign testId="sign"
      button "Jump" press=jump testId="jump"
      if top(nav).name == "home":
        text "HOME-VIEW" testId="view"
      if top(nav).name == "admin":
        text "ADMIN-VIEW" testId="view"
      if top(nav).name == "private":
        text "PRIVATE-VIEW" testId="view"
      if top(nav).name == "vault":
        text "VAULT-VIEW" testId="view"
`;
const documents = {'/': 'index.html', '/admin': 'admin/index.html',
  '/private': 'private/index.html', '/vault': 'vault/index.html'};

// `publish` writes the app at a directory beside `work()` and returns where and its regions.
export function listedBesideGuardTests(engines, work, publish) {
  let out, policies, listed;
  beforeAll(() => {
    const app = join(work(), 'listed-guard-app');
    mkdirSync(app);
    writeFileSync(join(app, 'app.contract'), source);
    writeFileSync(join(app, 'app.json'), JSON.stringify({
      app: {id: 'test.route.guard', name: 'Guard'}, web_routes: {separate: ['admin']},
    }));
    const site = publish('listed-guard', app);
    out = site.out;
    policies = site.regions.policies;
    listed = site.regions.templates.admin;
    const holds = [...Object.values(documents), ...readdirSync(join(out, 'regions')).map(file => 'regions/' + file)]
      .filter(file => readFileSync(join(out, file), 'utf8').includes('ADMIN-VIEW'));
    assert.deepEqual(holds.sort(), ['admin/index.html', listed.slice(1)]);
  });

  for (const engine of Object.keys(engines)) {
    // `held` delays the listed view until its promise settles. `fails` refuses it while it is true.
    const visit = async (path, check) => {
      const browser = await suiteBrowser(engine, engines[engine]);
      const context = await browser.newContext();
      try {
        await withPublicationHost(out, async origin => {
          const page = await context.newPage();
          const views = {asked: 0, fails: false, held: null};
          for (const [address, file] of Object.entries(documents)) {
            await page.route(new URL(address, origin).href, async route => {
              const response = await route.fetch();
              const headers = {...response.headers(), 'content-security-policy': policies[file]};
              await route.fulfill({response, headers});
            });
          }
          await page.route('**' + listed, async route => {
            views.asked++;
            await views.held;
            await (views.fails ? route.abort() : route.continue());
          });
          await page.goto(new URL(path, origin).href);
          await page.evaluate(() => { window.sameDocument = true; });
          await check(page, views);
        }, {mode: []});
      } finally {
        await context.close();
      }
    };
    const shows = (page, view) =>
      page.waitForFunction(text => document.querySelector('[data-testid=view]')?.textContent === text, view);
    const counts = (page, n) =>
      page.waitForFunction(text => document.querySelector('[data-testid=count]').textContent === text, 'count ' + n);
    const press = (page, id) => page.getByTestId(id).click();
    const state = page => page.evaluate(() => [location.pathname, window.sameDocument === true,
      document.querySelector('[data-testid=count]').textContent,
      document.querySelector('[data-testid=view]').textContent]);

    test(`${engine} a refused page opens the page its guard names without the listed view`, async () => {
      await visit('/private', async (page, views) => {
        await shows(page, 'HOME-VIEW');
        await press(page, 'count');
        await counts(page, 1);
        assert.deepEqual(await state(page), ['/', true, 'count 1', 'HOME-VIEW']);
        assert.equal(views.asked, 0);
        await press(page, 'admin');
        await shows(page, 'ADMIN-VIEW');
        assert.deepEqual(await state(page), ['/admin', true, 'count 1', 'ADMIN-VIEW']);
        await page.goBack();
        await shows(page, 'HOME-VIEW');
        assert.deepEqual(await state(page), ['/', true, 'count 1', 'HOME-VIEW']);
      });
    }, 60000);

    test(`${engine} a refused page whose guard names the listed route opens it`, async () => {
      await visit('/vault', async page => {
        await shows(page, 'ADMIN-VIEW');
        await press(page, 'count');
        await counts(page, 1);
        assert.equal((await state(page))[0], '/admin');
      });
    }, 60000);

    test(`${engine} a visit that a guard sends to the listed route opens it as a document if its view fails to load`, async () => {
      await visit('/', async (page, views) => {
        views.fails = true;
        const opened = page.waitForRequest(request =>
          request.isNavigationRequest() && new URL(request.url()).pathname === '/admin');
        await page.goto(new URL('/vault', page.url()).href, {waitUntil: 'commit'});
        await opened;
        assert.ok(views.asked > 0);
        views.fails = false;
        await shows(page, 'ADMIN-VIEW');
        await press(page, 'count');
        await counts(page, 1);
        assert.deepEqual(await state(page), ['/admin', false, 'count 1', 'ADMIN-VIEW']);
      });
    }, 60000);

    test(`${engine} a guard and an action wait for the listed view and keep the state`, async () => {
      for (const [from, act] of [['vault', 'sign'], ['private', 'jump']]) {
        await visit('/', async (page, views) => {
          await press(page, 'count');
          await press(page, 'sign');
          await press(page, from);
          await shows(page, from.toUpperCase() + '-VIEW');
          assert.equal(views.asked, 0);
          const held = Promise.withResolvers();
          views.held = held.promise;
          const asked = page.waitForRequest('**' + listed);
          await press(page, act);
          await asked;
          assert.deepEqual(await state(page), ['/' + from, true, 'count 1', from.toUpperCase() + '-VIEW']);
          held.resolve();
          await shows(page, 'ADMIN-VIEW');
          assert.deepEqual(await state(page), ['/admin', true, 'count 1', 'ADMIN-VIEW']);
        });
      }
    }, 60000);

    test(`${engine} a listed view that fails to load keeps the page, and the next press asks again`, async () => {
      await visit('/', async (page, views) => {
        await press(page, 'count');
        await counts(page, 1);
        views.fails = true;
        const failed = page.waitForEvent('requestfailed');
        await press(page, 'jump');
        await failed;
        await press(page, 'count');
        await counts(page, 2);
        assert.deepEqual(await state(page), ['/', true, 'count 2', 'HOME-VIEW']);
        views.fails = false;
        await press(page, 'jump');
        await shows(page, 'ADMIN-VIEW');
        assert.deepEqual(await state(page), ['/admin', true, 'count 2', 'ADMIN-VIEW']);
      });
    }, 60000);
  }
}
