import assert from 'node:assert/strict';
import {test} from 'bun:test';
import {readFileSync} from 'node:fs';
import {join} from 'node:path';
import {pressModule, writeChunk} from './route-loading/literal-browser.mjs';
import {navigate} from './route-transfer-cases.mjs';
import {
  source, release, literal, variant, eventually, drive, engines, replaceOnce, records, recordDeparture,
  joinPress,
} from './route-loading-site.mjs';

async function refuseTemplate(site) {
  assert.ok(site.regions, 'the source is a cold deferred document');
  const target = site.regions.templates.item;
  const continuation = site.regions.continuation;
  const held = Promise.withResolvers();
  let fail = true;
  try {
    await drive('chromium', site, async ({page, open, arrived, transfers, requested}) => {
      const record = () => page.evaluate(() => navigation.currentEntry.getState());
      const before = await record();
      await page.evaluate(() => {
        self.navigationErrors = [];
        navigation.addEventListener('navigateerror', event => navigationErrors.push(event.message));
      });
      await open.hover();
      await page.mouse.down();
      await page.mouse.up();
      await eventually(() => page.evaluate(() => navigationErrors.length === 1), 'the 404 settles before the continuation');
      assert.ok((await page.evaluate(() => navigationErrors[0])).endsWith(target.slice(1)), 'the refusal names the failed template');
      assert.ok(transfers.some(row => row.path === continuation), 'the continuation is held by the server');
      await eventually(() => new URL(page.url()).pathname === '/', 'a failed template restores the source');
      recordDeparture([before], await records(page));
      await page.getByTestId('increment').click();
      assert.equal(await page.getByTestId('count').textContent(), '1');
      fail = false;
      held.resolve();
      const retries = requested().length;
      await open.hover();
      await page.mouse.down();
      await eventually(() => requested().length > retries, 'a failed warm-up leaves the destination eligible');
      await page.mouse.up();
      await arrived();
      assert.equal(await page.getByTestId('count').textContent(), '1');
    }, {policy: 'uncacheable', async reply(row) {
      if (!fail) return;
      if (row.path === continuation) return held.promise;
      if (row.path === target) return new Response(null, {status: 404, headers: {'cache-control': 'no-store'}});
    }});
  } finally { held.resolve(); }
}

test('a 404 template refuses navigation before a held continuation and leaves the cold controls usable',
  () => refuseTemplate(release), 10000);
for (const kind of ['template', 'continuation', 'joined press']) {
  async function abortTransfer(seed, engine = 'chromium', site = release) {
    assert.ok(site.regions, 'the source is a cold deferred document');
    const target = kind === 'continuation' ? site.regions.continuation : site.regions.templates.item;
    const held = Promise.withResolvers();
    let stalled = false;
    try {
      await drive(engine, site, async ({page, open, arrived, requested, transfers, responses}) => {
        await page.evaluate(async () => {
          await navigation.navigate('/#ready').finished;
          self.aborted = [];
          navigation.addEventListener('navigate', event => event.signal.addEventListener('abort',
            () => aborted.push(new URL(event.destination.url).pathname), {once: true}));
        });
        await page.getByTestId('increment').click();
        const form = site === literal;
        if (form) await page.getByTestId('draft').fill('Draft after Back');
        const before = await records(page);
        if (kind === 'joined press') {
          await open.hover();
          await page.mouse.down();
          await eventually(() => stalled, 'the press reaches the held body');
          await page.mouse.up();
          await eventually(() => transfers.some(row => row.path === site.regions.continuation),
            'the click starts the continuation while the press is held');
          assert.equal(requested().length, 1, 'the click joins the hung press before Back');
        } else {
          await open.focus();
          await open.evaluate(anchor => anchor.click());
        }
        await eventually(() => stalled, 'the click reaches the held body');
        await page.evaluate(() => history.back());
        await eventually(() => page.evaluate(() => aborted.includes('/items/one')), 'Back aborts the destination');
        await eventually(() => new URL(page.url()).hash === '#ready', 'Back settles on the preceding address');
        const aborted = recordDeparture(before, await records(page));
        assert.equal(await page.getByTestId('item').count(), 0);
        assert.equal(await page.getByTestId('count').textContent(), '1');
        if (form) assert.equal(await page.getByTestId('draft').inputValue(), 'Draft after Back');
        // A module load cannot be aborted: the abandoned body ends late and changes nothing.
        const attempts = requested().length;
        held.resolve();
        await eventually(() => page.evaluate(path => performance.getEntriesByType('resource')
          .some(entry => new URL(entry.name).pathname === path), target), 'the abandoned body arrives');
        await page.evaluate(() => new Promise(requestAnimationFrame));
        assert.deepEqual(await records(page), aborted, 'the late arrival changes no entry');
        assert.equal(await page.getByTestId('item').count(), 0, 'the late arrival paints nothing');
        assert.equal(new URL(page.url()).pathname, '/');
        if (kind === 'joined press') {
          await open.evaluate(anchor => anchor.click());
        } else {
          await open.hover();
          await page.mouse.down();
          await page.mouse.up();
        }
        await arrived();
        assert.equal(requested().length, attempts, 'the next click reuses the abandoned load');
        assert.ok(!responses.some(([path]) => path === '/items/one'), 'the aborted click leaves the door active');
        if (form) {
          await page.goBack();
          await page.getByTestId('count').waitFor({timeout: 4000});
        }
        assert.equal(await page.getByTestId('count').textContent(), '1');
      }, {policy: 'uncacheable', seed, reply(row) {
        if (row.path !== target || stalled) return;
        stalled = true;
        const body = readFileSync(join(site.out, target));
        const stream = new ReadableStream({async start(controller) {
          controller.enqueue(body.subarray(0, 1));
          await held.promise;
          controller.enqueue(body.subarray(1));
          controller.close();
        }});
        return new Response(stream, {headers: {'cache-control': 'no-store', 'content-type': 'text/javascript'}});
      }});
    } finally { held.resolve(); }
  }
  test('Back aborts a held ' + kind + ' body and a subsequent click paints', () => abortTransfer(), 10000);
  if (kind === 'template') {
    test('the Back check refuses a click that refetches the abandoned address', () =>
      assert.rejects(() => abortTransfer({press: html => replaceOnce(html,
        '))):loadRegion(path);',
        "))):import('/'+path+'?'+performance.now());")}),
      /the next click reuses the abandoned load/), 10000);
  }
  if (kind === 'joined press') {
    test('literal form Back aborts a held template and retries', () =>
      abortTransfer(undefined, 'chromium', literal), 10000);
    for (const engine of engines.filter(engine => engine !== 'chromium')) {
      test(engine + ' abandons a hung press when Back aborts its click', () => abortTransfer(undefined, engine), 10000);
    }
  }
}

for (const [entry, routeCount] of [['cold', 3], ['continuation', 3], ['continuation', 24]]) {
  test(`a failed ${entry} template transfer recovers its route/${routeCount}`, async () => {
    const retained = Array.from({length: routeCount-3}, (_, i) => `  retained${i} "/kept/${i}" render=build\n`).join('');
    const site = variant('retry-' + entry, source
      .replace('component App:', retained + '  retry "/retry" render=request\n\ncomponent App:')
      .replace('        text "Item" testId="item"', `        text "Item" testId="item"
      if top(nav).name == "retry":
        text count.toString() testId="retried"
      if top(nav).name == "item":`));
    assert.equal(Object.keys(site.regions.templates).length, routeCount);
    const path = entry === 'cold' ? '/items/one' : '/retry';
    const target = site.regions.templates[entry === 'cold' ? 'item' : 'retry'];
    const held = Promise.withResolvers();
    try {
      await drive('chromium', site, async ({page, arrived, transfers}) => {
        await page.getByTestId('increment').click();
        if (entry === 'continuation') {
          await page.evaluate(() => document.querySelector('[data-testid=open]').click());
          await arrived();
        }
        const token = await page.evaluate(() => self.documentToken = crypto.randomUUID());
        const before = await records(page);
        const replies = () => transfers.filter(row => row.path === target);
        const pending = navigate(page, path);
        await eventually(() => replies().length === 1, 'the first demand reaches the server');
        if (entry === 'continuation') {
          const joined = navigate(page, path);
          assert.equal(await page.getByTestId('item').textContent(), 'Item', 'the held transfer leaves the prior pane in place');
          assert.equal(await page.evaluate(() => documentToken), token);
          assert.equal(replies().length, 1, 'a concurrent demand joins the held transfer');
          const fallback = page.waitForResponse(row => row.request().isNavigationRequest()
            && new URL(row.url()).pathname === path, {timeout: 4000});
          held.resolve();
          await Promise.all([pending, joined]);
          assert.equal((await fallback).status(), 200);
          assert.equal(await page.getByTestId('retried').textContent(), '0', 'the fresh document opens the selected route');
          assert.equal(await page.evaluate(() => self.documentToken), undefined);
          assert.deepEqual(replies().map(row => row.status), [503], 'one failed transfer before fallback');
          return;
        }
        held.resolve();
        assert.ok((await pending).endsWith(target.slice(1)));
        await eventually(() => new URL(page.url()).pathname === '/', 'cold failure returns to the original URL');
        recordDeparture(before, await records(page));
        assert.equal(await navigate(page, path), path);
        assert.deepEqual(replies().map(row => row.status), [503, 200]);
        assert.equal(await page.evaluate(() => documentToken), token, 'cold retry preserves the document');
        assert.equal(await page.getByTestId('count').textContent(), '1');
      }, {async reply(row, transfers) {
        if (row.path === target && transfers.filter(transfer => transfer.path === target).length === 1) {
          await held.promise;
          return new Response(null, {status:503, headers:{'cache-control':'no-store'}});
        }
      }});
    } finally { held.resolve(); }
  }, 15000);
}

const redirectSource = source
  .replace('component App:', '  other "/other" render=request\n\ncomponent App:')
  .replace('  view:\n    column:', [
    '  action redirect(url: string):', '    nav = go(nav, "/other")',
    '  view:', '    main navigationKey=`${top(nav).id}` navigate=redirect:',
  ].join('\n'))
  .replace('      button press=increment', `      if top(nav).name == "other":
        text "Other" testId="other"
      button press=increment`);

test('a staged navigate turn joins its pressed template', () => {
  const site = variant('joined-redirect', redirectSource
    .replace('  state count = 0', '  state count = 0\n  state target = ""')
    .replace('    nav = go(nav, "/other")', '    nav = go(nav, target == "" ? url : target)'));
  const loader = readFileSync(join(site.out, pressModule(site.out)), 'utf8');
  assert.ok(loader.includes('fetchCode') && !loader.includes('precommitHandler'), 'the publication stages the navigate turn without precommitHandler');
  return joinPress('chromium', 'uncacheable', {site});
}, 10000);

async function firstRedirect(site, {reply, parallel = false} = {}) {
  const held = Promise.withResolvers();
  try {
    await drive('chromium', site, async ({page, transfers}) => {
      await page.getByTestId('increment').click();
      const start = performance.now();
      const redirected = navigate(page, '/items/one');
      if (parallel) {
        await eventually(() => transfers.some(row => row.path === site.regions.templates.item) &&
          transfers.some(row => row.path === site.regions.templates.other), 'redirect and clicked templates start together');
        held.resolve();
      }
      assert.equal(await redirected, '/other', 'the first link reaches the route chosen by the navigate handler');
      assert.deepEqual(await page.evaluate(() => [
        location.pathname,
        document.querySelector('[data-testid=other]')?.textContent,
        document.querySelector('[data-testid=count]')?.textContent,
      ]), ['/other', 'Other', '1'], 'the first link reaches the route chosen by the navigate handler');
      if (site.regions) {
        const paths = transfers.map(row => row.path);
        assert.equal(paths.filter(path => path === site.regions.templates.other).length, 1,
          'the redirect requests its template once');
        assert.equal(paths.filter(path => path === site.regions.templates.item).length, 1,
          'the click requests its template once');
        if (parallel) {
          assert.equal(paths.length, 4, 'the first link requests the source, click, redirect and continuation');
          console.info('TEMPLATE_REDIRECT_WORK', JSON.stringify({routes:Object.keys(site.regions.templates).length,
            requests:paths.length, ms:performance.now()-start}));
        }
      }
      await page.evaluate(() => navigation.back().finished.then(() => void 0));
      assert.equal(new URL(page.url()).pathname, '/');
      assert.equal(await page.getByTestId('count').textContent(), '1', 'Back restores the departing live view');
    }, {reply: row => parallel && row.path === site.regions.templates.item ? held.promise : reply?.(row)});
  } finally { held.resolve(); }
}

test('a navigate handler redirects the first link/development', () =>
  firstRedirect(variant('redirect-dev', redirectSource, {dev: true})), 15000);
for (const routes of [3, 24]) {
  test(`a navigate handler redirects the first link/release/${routes}`, () => {
    const extra = Array.from({length:routes-3}, (_, i) => `  idle${i} "/idle/${i}" render=build\n`).join('');
    const app = variant('redirect-release', redirectSource.replace('component App:', extra+'component App:'));
    assert.equal(Object.keys(app.regions.templates).length, routes);
    return firstRedirect(app, {parallel:true});
  }, 15000);
}
test('the first link check rejects a missing redirect template seed', async () => {
  const app = variant('redirect-seed', redirectSource);
  const code = readFileSync(join(app.out, app.regions.continuation), 'utf8');
  writeChunk(app.out, app.regions.continuation,
    replaceOnce(code, 'const load=regionLoad(next.stack.at(-1)[1],fetchCode);', 'const load=undefined;'));
  await assert.rejects(() => firstRedirect(app),
    /the first link reaches the route chosen by the navigate handler/);
  console.info('redirect seed refused: the first link reaches the route chosen by the navigate handler');
}, 15000);

export {redirectSource};
