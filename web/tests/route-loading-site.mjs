import assert from 'node:assert/strict';
import {afterAll, beforeAll} from 'bun:test';
import {mkdirSync, mkdtempSync, readFileSync, realpathSync, rmSync, writeFileSync} from 'node:fs';
import {join, resolve} from 'node:path';
import {checkHexRegion} from './route-loading/hex-region.mjs';
import {suiteBrowser} from '../../tools/browser/launch.mjs';
import {codeRequestsFail, routeCodeRequests} from './bar-driver.mjs';
import {literalForm} from './route-loading/admission-fixtures.mjs';
import {countDoors, pressModules, seedPress} from './route-loading/literal-browser.mjs';
import {documentFor} from './routes-publication.mjs';

const root = resolve(import.meta.dir, '../..');
const fixture = join(import.meta.dir, 'route-loading');
const executable = process.env.EXACT_ROUTE_LOADING_CLI;
const baseline = process.env.EXACT_ROUTE_LOADING_MAIN;
const source = readFileSync(join(fixture, 'app.contract'), 'utf8');
// A press document imports its app's press loader once it is parsed.
const press = "import(regionPress)";
const clearPress = "press('removeEventListener')";
let work, release, literal, publisher = process.env.EXACT_ROUTE_LOADING_PUBLISHER;

function publish(app, name, cli = executable, {dev = false, deferred = true} = {}) {
  const out = join(work, name);
  const args = cli ? [cli, '--static-web', 'build', app, '--out', out, '--json'] :
    [publisher, 'route_loading_publication', '--ignored', '--exact', '--nocapture'];
  if (cli && dev) args.push('--dev');
  const env = {...process.env, EXACT_ROUTE_LOADING_BUILD:JSON.stringify([app, out, dev, deferred])};
  const run = Bun.spawnSync(args, {cwd:root, env});
  assert.equal(run.exitCode, 0, run.stdout.toString() + run.stderr.toString());
  const output = run.stdout.toString();
  const prefix = 'ROUTE_LOADING_JSON=';
  if (cli) assert.equal(JSON.parse(output).exit_code, 0, output);
  const result = cli ? JSON.parse(output).result :
    JSON.parse(output.split('\n').find(line => line.startsWith(prefix)).slice(prefix.length));
  return {out, regions: result.regions,
    routes: JSON.parse(readFileSync(join(out, 'routes.json'), 'utf8'))};
}

beforeAll(async () => {
  if (!executable && !publisher) {
    const build = Bun.spawn(['cargo', 'test', '-p', 'exact-static-web', '--test', 'cold-entries', '--no-run', '--message-format=json'], {
      cwd: root, env: {...process.env, CARGO_INCREMENTAL: '0'}, stdout: 'pipe', stderr: 'inherit',
    });
    const messages = (await new Response(build.stdout).text()).trim().split('\n').map(line => JSON.parse(line));
    assert.equal(await build.exited, 0);
    publisher = messages.find(message => message.target?.name === 'cold-entries' && message.executable)?.executable;
    assert.ok(publisher, 'Cargo built the route fixture publisher');
  }
  work = realpathSync(mkdtempSync(join(root, 'target/route-loading-')));
  release = publish(fixture, 'release');
  const app = fixtureApp(join(work, 'literal-form'), literalForm(source));
  literal = publish(app, 'literal-release', executable, {deferred: null});
}, 120000);
afterAll(() => { if (work) rmSync(work, {force: true, recursive: true}); });

const html = (site, path) => readFileSync(join(site.out, documentFor(site.routes, path).document), 'utf8');
function selected(site) {
  assert.ok(html(site, '/').includes(press), 'off-route HTML anchor selects a press');
  assert.ok(html(site, '/items/one').includes(press), 'the settled return anchor selects a press');
  assert.ok(!html(site, '/absent').includes(press), 'the generic 404 carries no press');
}

function variant(name, code, options) {
  const app = mkdtempSync(join(work, name + '-'));
  writeFileSync(join(app, 'app.contract'), code);
  writeFileSync(join(app, 'app.json'), readFileSync(join(fixture, 'app.json')));
  return {app, ...publish(app, app.slice(work.length + 1) + '-site', executable, options)};
}

async function checkRegionRepair(site, origin) {
  const template = site.regions.templates.item;
  const path = join(site.out, template);
  const correct = readFileSync(path);
  try {
    writeFileSync(path, 'incomplete');
    const wrong = await fetch(origin + template);
    assert.equal(wrong.status, 200);
    assert.equal(await wrong.text(), 'incomplete');
    assert.equal(wrong.headers.get('cache-control'), 'no-cache', 'a mismatched digest revalidates');
    const tag = wrong.headers.get('etag');
    assert.ok(tag, 'the incomplete file has a validator');
    writeFileSync(path, correct);
    const repaired = await fetch(origin + template, {headers: {'if-none-match': tag}});
    assert.equal(repaired.status, 200);
    assert.equal(repaired.headers.get('cache-control'), 'public, max-age=31536000, immutable');
    assert.deepEqual(Buffer.from(await repaired.arrayBuffer()), correct);
    await checkHexRegion(site, origin, correct);
  } finally {
    writeFileSync(path, correct);
  }
}

function fixtureApp(path, code) {
  mkdirSync(path);
  writeFileSync(join(path, 'app.contract'), code);
  writeFileSync(join(path, 'app.json'), readFileSync(join(fixture, 'app.json')));
  return path;
}

const policies = {
  immutable: 'public, max-age=31536000, immutable',
  validate: 'no-cache',
  revalidateBody: 'no-cache',
  uncacheable: 'no-store',
};
// A seed `{press: edit}` changes the press loader, served at its own path with each document's
// map naming its digest; `press` does so beside a document seed. The press loader is not a
// route transfer: each document load requests it once (the strict-policy suite counts it).
async function serve(site, run, {policy = 'immutable', reply, seed, seedPath = '/', press} = {}) {
  const transfers = [], pressed = (press ?? seed?.press) && seedPress(site.out, press ?? seed.press);
  const loaders = pressModules(site.out);
  if (seed?.press) seed = undefined;
  const server = Bun.serve({hostname: '127.0.0.1', port: 0, async fetch(request) {
    const url = new URL(request.url);
    if (url.pathname === '/favicon.ico') return new Response(null, {status: 204});
    if (!url.pathname.startsWith('/regions/')) {
      const asset = Bun.file(join(site.out, url.pathname));
      if (url.pathname.startsWith('/assets/') && await asset.exists()) return new Response(asset);
      const row = documentFor(site.routes, url.pathname + url.search);
      const file = Bun.file(join(site.out, row.document));
      let body = seed && url.pathname === seedPath ? seed(await file.text(), url.pathname) : file;
      if (pressed) body = pressed.seal(typeof body === 'string' ? body : await file.text());
      return new Response(body, {status: row.status ?? 200,
        headers: {'content-type': 'text/html; charset=utf-8'}});
    }
    if (loaders.has(url.pathname)) {
      const body = pressed?.path === url.pathname ? pressed.body : Bun.file(join(site.out, url.pathname));
      return new Response(body, {headers: {'content-type': 'text/javascript', 'cache-control': policies[policy]}});
    }
    const tag = JSON.stringify(url.pathname);
    const validator = request.headers.get('if-none-match');
    const transfer = {path: url.pathname, search: url.search, validator,
      status: validator === tag ? 304 : 200, bytes: 0};
    transfers.push(transfer);
    const headers = {'content-type': 'text/javascript', 'cache-control': policies[policy],
      ...(policy === 'revalidateBody' ? {} : {etag: tag})};
    const custom = await reply?.(transfer, transfers);
    if (custom) {
      transfer.status = custom.status;
      return custom;
    }
    if (transfer.status === 304) return new Response(null, {status: 304, headers});
    const body = Bun.file(join(site.out, url.pathname));
    transfer.bytes = body.size;
    return new Response(body, {headers});
  }});
  try { return await run(server.url, transfers); }
  finally { server.stop(true); }
}

async function eventually(invariant, description) {
  for (let i = 0; i < 150; i++) {
    if (await invariant()) return;
    await Bun.sleep(20);
  }
  assert.fail(description);
}

async function drive(engine, site, run, options) {
  const browser = await suiteBrowser(engine);
  try {
    await serve(site, async (origin, transfers) => {
      const page = await browser.newPage();
      const finished = [], failed = [], responses = [];
      page.on('response', response => responses.push([new URL(response.url()).pathname, response.status()]));
      page.on('requestfinished', request => finished.push(new URL(request.url()).pathname));
      page.on('requestfailed', request => failed.push(new URL(request.url()).pathname));
      const errors = [];
      page.on('pageerror', error => errors.push(error.message));
      if (options?.consoleErrors) page.on('console', message => {
        if (message.type() === 'error') errors.push(message.text());
      });
      if (options?.init) await page.addInitScript(options.init, options.initArg);
      await page.addInitScript(countDoors);
      await page.goto(origin.href);
      // A guard that refuses the door imports no press loader.
      if (html(site, '/').includes(press)) await page.waitForFunction(() =>
        self.doors > 0 || !self.navigation);
      const open = page.getByTestId('open');
      await open.waitFor();
      const point = await open.boundingBox();
      assert.ok(point, 'the anchor is visible');
      await page.mouse.move(point.x + point.width / 2, point.y + point.height / 2);
      const target = site.regions?.templates.item;
      const requested = () => transfers.filter(row => row.path === target);
      const complete = () => finished.includes(target);
      const ended = () => complete() || failed.includes(target);
      const arrived = () => page.getByTestId('item').waitFor({timeout: 4000});
      await run({page, open, origin, transfers, target, requested, complete, ended, arrived, responses});
      assert.deepEqual(errors, options?.errors ?? []);
    }, options);
  } finally { await browser.close(); }
}

async function nativeDoor(site, capability, form, seed) {
  await drive('chromium', site, async ({page, open, arrived, responses, transfers}) => {
    assert.ok(site.regions, 'the source is a cold deferred document');
    assert.equal(await page.evaluate(() => 'navigation' in window), false);
    if (form) {
      await page.getByTestId('validate').click();
      assert.equal(await page.getByTestId('draft').getAttribute('aria-invalid'), 'true');
      await page.getByTestId('draft').fill('Draft');
      await page.getByTestId('validate').click();
      assert.equal(await page.getByTestId('draft').getAttribute('aria-invalid'), 'false');
    } else {
      await page.getByTestId('increment').click();
      assert.equal(await page.getByTestId('count').textContent(), '1');
    }
    await page.evaluate(() => { window.sourceDocument = true; });
    const codeRequests = [];
    page.on('request', request => { if (new URL(request.url()).pathname.startsWith('/regions/')) codeRequests.push(request.url()); });
    if ((await open.getAttribute('href')).startsWith('#')) await open.evaluate(anchor => { anchor.href = '/items/one'; });
    await open.hover();
    await page.mouse.down();
    await page.mouse.up();
    await arrived();
    if (!form) assert.equal(await page.getByTestId('count').textContent(), '0');
    assert.deepEqual([codeRequests, transfers], [[], []], 'the unsupported door makes no template or continuation requests');
    assert.ok(responses.some(([path, status]) => path === '/items/one' && status === 200),
      'the browser loads the destination document');
    assert.equal(await page.evaluate(() => window.sourceDocument), undefined);
  }, {init: capability => { delete window[capability]; }, initArg: capability, consoleErrors: true, seed});
}

const engines = (process.env.EXACT_ROUTE_LOADING_ENGINES ?? 'chromium,firefox,webkit').split(',');

function replaceOnce(text, anchor, replacement) {
  assert.equal(text.split(anchor).length, 2, 'the mutation has exactly one anchor');
  return text.replace(anchor, () => replacement);
}

const records = page => page.evaluate(() => navigation.entries().map(e => e.getState() ?? null));
function recordDeparture(before, records) {
  assert.equal(records.length, before.length + 1, 'one staged destination');
  assert.deepEqual(records.slice(0, -2), before.slice(0, -1), 'earlier entries are unchanged');
  assert.equal(records.at(-2)?.router.stack.at(-1)[1], 'home', 'departure saves the live route');
  assert.equal(records.at(-1) ?? null, null, 'a pending destination has no authored state');
  return records;
}

async function joinPress(engine, policy, {fail = false, seed, site = release} = {}) {
  const held = Promise.withResolvers();
  const target = site.regions.templates.item;
  try {
    await drive(engine, site, async ({page, transfers, requested, arrived}) => {
      const network = [];
      if (engine === 'chromium' && !seed) {
        const cdp = await page.context().newCDPSession(page);
        for (const method of ['Network.responseReceived', 'Network.dataReceived', 'Network.loadingFailed']) {
          cdp.on(method, params => network.push({method, params}));
        }
        await cdp.send('Network.enable');
      }
      await page.getByTestId('increment').click();
      const form = site === literal;
      if (form) {
        await page.getByTestId('validate').click();
        await page.getByTestId('draft').fill('Retained draft');
      }
      const before = await records(page);
      await page.getByTestId('open').hover();
      const sourceScroll = form ? await page.evaluate(() => scrollY) : 0;
      await page.mouse.down();
      await eventually(() => requested().length > 0, 'the press starts the template');
      try {
        await page.mouse.up();
        await eventually(() => transfers.some(row => row.path === site.regions.continuation),
          'the click starts the continuation while the template is held');
        await page.waitForTimeout(50);
        assert.equal(requested().length, 1, 'the click joins the outstanding press');
        assert.equal(new URL(page.url()).pathname, '/items/one');
        recordDeparture(before, await records(page));
      } finally { held.resolve(); }
      if (fail) await eventually(() => requested().length === 2, 'a failed press releases one click retry');
      await arrived();
      if (!form) assert.equal(await page.getByTestId('count').textContent(), '1');
      assert.deepEqual(requested().map(row => row.status), fail ? [503, 200] : [200],
        'one server request for a pending template, with one retry on failure');
      assert.deepEqual([...new Set(transfers.map(row => row.path))].sort(),
        [site.regions.continuation, site.regions.templates.home, target].sort());
      if (form) {
        await page.getByTestId('home').focus();
        await page.evaluate(() => scrollTo(0, 420));
        await eventually(() => page.evaluate(() => scrollY === 420), 'the destination has a scroll range');
        await page.goBack();
        await eventually(() => page.evaluate(() => scrollY).then(y => y === sourceScroll), 'Back restores the form scroll');
        assert.equal(await page.getByTestId('draft').inputValue(), 'Retained draft');
        assert.equal(await page.getByTestId('count').textContent(), '1');
        assert.equal(await page.getByTestId('draft').getAttribute('aria-invalid'), 'true');
        await eventually(() => page.getByTestId('open').evaluate(anchor => document.activeElement === anchor),
          'Back restores the focus on the form link');
        await page.goForward();
        await arrived();
        await eventually(() => page.evaluate(() => scrollY === 420), 'Forward restores the destination scroll');
        await eventually(() => page.getByTestId('home').evaluate(anchor => document.activeElement === anchor),
          'Forward restores the focus on the return link');
        assert.equal(transfers.length, 3, 'Back and Forward need no additional transfer');
      }
      if (engine === 'chromium' && !seed) {
        const rows = routeCodeRequests(network);
        const delivered = rows.filter(row => row.bytes > 0 && row.status === 200);
        assert.equal(delivered.length, 3, 'the bar counts all three required bodies');
        assert.equal(new Set(delivered.map(row => row.document)).size, 1, 'the bar attributes them to one document');
        assert.deepEqual(codeRequestsFail(rows), []);
      }
    }, {policy, seed, async reply(row, transfers) {
      if (row.path !== target || transfers.find(first => first.path === target) !== row) return;
      await held.promise;
      if (fail) return new Response(null, {status: 503, headers: {'cache-control': 'no-store'}});
    }});
  } finally { held.resolve(); }
}

export {
  root, fixture, executable, baseline, source, press, clearPress, work, release, literal, publish, html,
  selected, variant, checkRegionRepair, fixtureApp, serve, eventually, drive, nativeDoor, engines,
  replaceOnce, records, recordDeparture, joinPress,
};
