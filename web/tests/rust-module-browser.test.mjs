import {afterAll, beforeAll, expect, test} from 'bun:test';
import {cpSync, mkdtempSync, readFileSync, rmSync, writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
import {suiteBrowser} from '../../tools/browser/launch.mjs';
import {staticPublication} from '../serve/static-publication.mjs';
import {publishedPage, scriptIn, webPublisher} from './support/browser.mjs';

const fixture = join(import.meta.dir, 'fixtures/rust-module');
let root, site, browser, script, first;

beforeAll(async () => {
  root = mkdtempSync(join(tmpdir(), 'exact-rust-module-'));
  site = join(root, 'site');
  // Cargo's folder in the app is not part of the fixture.
  cpSync(fixture, join(root, 'app'), {recursive: true, filter: path => !path.endsWith('/target')});
  browser = await suiteBrowser();
  first = await publishedPage(join(root, 'app'), site, browser);
  script = scriptIn(site, 'exact-pkg/local/index/*.mjs').slice(site.length);
}, 180_000);
afterAll(async () => {
  await browser?.close();
  rmSync(root, {recursive: true, force: true});
});

/** Opens the page, and one provider of its own beside the page's. `ask` answers with a value or an error. */
async function opened() {
  const page = await browser.newPage();
  page.setDefaultTimeout(5000);
  page.logs = [];
  page.on('console', message => page.logs.push(message.text()));
  await page.route('https://app.test/**', route => {
    const path = new URL(route.request().url()).pathname;
    return route.fulfill({path: join(site, path === '/' ? 'index.html' : path)});
  });
  await page.goto('https://app.test/');
  await page.evaluate(async script => {
    const {implementation} = await import(script);
    window.open = () => {
      const provider = implementation(), abort = new AbortController();
      const ask = (name, args, signal = abort.signal) => provider[name](args, {signal}).catch(error => error.message);
      return {ask, destroy: provider.destroy};
    };
    window.one = window.open();
  }, script);
  return page;
}

test('Contract shows what a module in Rust answers', async () => {
  const shows = text => first.getByTestId('found').and(first.getByText(text, {exact: true})).waitFor();
  await shows('banana');
  await first.getByRole('button', {name: 'Cherry'}).click();
  await shows('cherry');
}, 20_000);

test('a session keeps its own state, and values keep their types', async () => {
  const page = await opened();
  expect(await page.evaluate(async () => {
    const two = window.open();
    const added = [await one.ask('add', {words: ['date', 'elder'], limit: 1}), await one.ask('add', {words: ['é😀"\\\n'], limit: null})];
    const {words, photo, order, total} = await one.ask('summary', {pixels: Uint8Array.of(0, 1, 255)});
    return [added, words, [...photo.pixels], [...photo.mask], order, total, await two.ask('add', {words: [], limit: null}),
      await one.ask('fail', {how: 'refused'}), await one.ask('add', {words: [], limit: null})];
  })).toEqual([[1, 2], ['date', 'é😀"\\\n'], [0, 1, 255], [255, 254, 0], 'as-given', null, 0, 'refused', 2]);
}, 20_000);

test('a panic ends the module for the session and is named in the console', async () => {
  for (const [how, reason] of [['panic', "a provider's bug"], ['clock', 'time not implemented'], ['memory', 'unreachable']]) {
    const page = await opened();
    const answers = await page.evaluate(async how => {
      const {signal} = new AbortController();
      const calls = [one.ask('fail', {how}, signal), one.ask('find', {query: 'a'}, signal)];
      return [...await Promise.all(calls), await one.ask('find', {query: 'a'}), await window.open().ask('find', {query: 'a'})];
    }, how);
    expect(answers).toEqual(['provider panicked', 'provider retired', 'provider retired', 'apple']);
    expect(page.logs.join('\n')).toContain(reason);
  }
}, 40_000);

test('arguments that no worker or JSON takes fail their own call', async () => {
  const page = await opened();
  expect(await page.evaluate(async () => {
    await one.ask('find', {query: 'a'});
    const calls = [{words: Promise.resolve()}, {words: [1n]}, {words: ['date'], limit: null}].map(args => one.ask('add', args));
    return Promise.all(calls);
  })).toEqual([expect.stringContaining('could not be cloned'), expect.stringContaining('BigInt'), 4]);
  expect(page.logs).toEqual([]);
}, 20_000);

test('a call that never returns holds its module and not the page', async () => {
  const page = await opened();
  expect(await page.evaluate(async () => {
    await one.ask('find', {query: 'a'});
    let frames = 0, answered = false;
    const count = () => { frames++; requestAnimationFrame(count); };
    const looping = one.ask('fail', {how: 'loop'}), held = one.ask('find', {query: 'a'}).then(value => { answered = true; return value; });
    count();
    await new Promise(done => setTimeout(done, 400));
    const drew = frames > 5 && !answered, other = await window.open().ask('find', {query: 'a'});
    one.destroy();
    return [drew, other, await looping, await held];
  })).toEqual([true, 'apple', 'provider retired', 'provider retired']);
}, 20_000);

test('a call that runs for a minute ends its module, and a hidden page does not count', async () => {
  const page = await opened();
  expect(await page.evaluate(async () => {
    const every = setInterval;
    window.setInterval = (tick, wait) => every(tick, wait / 100);
    Object.defineProperty(document, 'hidden', {configurable: true, value: true});
    let ended = false;
    const calls = [one.ask('fail', {how: 'loop'}), one.ask('find', {query: 'a'})];
    calls[0].then(() => { ended = true; });
    await new Promise(done => setTimeout(done, 1500));
    const hidden = ended;
    delete document.hidden;
    return [hidden, ...await Promise.all(calls)];
  })).toEqual([false, 'provider took too long', 'provider retired']);
  expect(page.logs.join('\n')).toContain('local/index ended: a call took 60 seconds');
}, 20_000);

test('a cancelled call that waits never starts', async () => {
  const page = await opened();
  expect(await page.evaluate(async () => {
    const abort = new AbortController(), {signal} = new AbortController();
    await one.ask('add', {words: [], limit: null});
    const calls = [one.ask('add', {words: ['a'], limit: null}, signal), one.ask('add', {words: ['b'], limit: null}, abort.signal)];
    // Both calls now stand in the queue. The answer to the first is a task, which cannot run yet.
    for (let turn = 0; turn < 20; turn++) await null;
    abort.abort();
    return [...await Promise.all(calls), (await one.ask('summary', {pixels: new Uint8Array()})).words];
  })).toEqual([1, 'signal is aborted without reason', ['a']]);
}, 20_000);

test('the recorded policy lets a script of the app run the module, and the module needs that policy', async () => {
  const app = join(root, 'wrapped'), out = join(root, 'wrapped-site');
  cpSync(fixture, app, {recursive: true, filter: path => !path.endsWith('/target')});
  const manifest = JSON.parse(readFileSync(join(app, 'app.json'), 'utf8'));
  writeFileSync(join(app, 'app.json'), JSON.stringify({...manifest, host: {web: {csp: {'img-src': ['https://images.example']}}}}));
  writeFileSync(join(app, 'modules/index/web/index.ts'), `import { implementation as rust } from "exact:rust";
export function implementation() {
  const module = rust();
  return { ...module, find: async (args, context) => "found " + await module.find(args, context) };
}
`);
  const built = Bun.spawnSync([webPublisher(process.env.EXACT_BIN), '--static-web', 'build', app, '--out', out, '--json']);
  expect(built.exitCode, built.stdout.toString().slice(0, 1300)).toBe(0);
  writeFileSync(out + '.json', built.stdout);
  const serve = staticPublication(out);
  const provider = scriptIn(out, 'exact-pkg/local/index/*.mjs').slice(out.length);
  for (const [change, answer] of [[policy => policy, /^found apple$/], [policy => policy.replace(" 'wasm-unsafe-eval'", ''), /^provider cannot start: .*Content Security Policy/]]) {
    const page = await browser.newPage();
    page.setDefaultTimeout(5000);
    await page.route('https://app.test/**', async route => {
      const {found} = await serve(new URL(route.request().url()).pathname);
      if (!found) return route.fulfill({status: 404});
      const type = /\.m?js$/.test(found.route) ? 'text/javascript' : /\.wasm$/.test(found.route) ? 'application/wasm' : 'text/html';
      return route.fulfill({body: found.body, headers: {'content-type': type, ...found.policy && {'content-security-policy': change(found.policy)}}});
    });
    const response = await page.goto('https://app.test/');
    expect(response.headers()['content-security-policy']).toContain('; worker-src blob:;');
    expect(await page.evaluate(async provider => {
      const {implementation} = await import(provider), {signal} = new AbortController();
      return implementation().find({query: 'a'}, {signal}).catch(error => error.message);
    }, provider)).toMatch(answer);
  }
  // Only an import runs the module, and a page without one keeps its policy.
  writeFileSync(join(app, 'modules/index/web/index.ts'), '// export * from "exact:rust";\nexport const find = () => "own", add = find, summary = find, fail = find;\n');
  const plain = Bun.spawnSync([webPublisher(process.env.EXACT_BIN), '--static-web', 'build', app, '--out', out + '-plain', '--json']);
  expect(plain.exitCode, plain.stdout.toString().slice(0, 1300)).toBe(0);
  expect(JSON.parse(plain.stdout).result.head_policies['index.html']).toContain("; worker-src 'none';");
  expect(scriptIn(out + '-plain', '**/*.wasm')).toBeUndefined();
}, 60_000);

test('a changed module does not run, and a page that has gone offline still calls', async () => {
  const module = scriptIn(site, 'exact-pkg/local/index/*.wasm'), bytes = readFileSync(module);
  const offline = await opened();
  await offline.evaluate(() => one.ask('add', {words: [], limit: null}));
  await offline.route('**/*', route => route.abort());
  expect(await offline.evaluate(() => window.open().ask('find', {query: 'a'}))).toBe('apple');
  try {
    writeFileSync(module, Buffer.concat([bytes, Buffer.from([0, 1, 0])]));
    const page = await opened();
    expect(await page.evaluate(() => one.ask('find', {query: 'a'}))).toContain('fetch');
  } finally {
    writeFileSync(module, bytes);
  }
}, 20_000);
