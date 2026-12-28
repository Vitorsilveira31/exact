import assert from 'node:assert/strict';
import { mkdtemp, rm, writeFile } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { test } from 'bun:test';
import { loadPageShellOptions, startWebReloadServer } from '../../dev/loop.mjs';
import { assertContentExports, assertUnbundledDev, bundleJs, gateSeams, readSource } from '../build.mjs';
import { presentationPath, presentationSource } from '../../dev/presentation.mjs';
import { instrument, probing } from './inject.mjs';
import { deferred, gameWorker, turns } from './lifecycle-cases.mjs';

const host = await readSource('game/web/host.mjs');
const worker = await readSource('game/web/worker.mjs');
const refusalSource = await readSource('game/web/refusal.mjs');
const game = { name: 'sheet', presentation: 'web/sheet.mjs', keys: {}, startText: '{}' };
function source(page) {
  const sources = { './host.mjs': host, './worker.mjs': worker };
  gateSeams(sources, page, false, false);
  return sources['./worker.mjs'];
}
const start = { canvas: {}, facts: { width: 32, height: 32, ratio: 1 }, options: { held: true } };

test('the build pairs a presentation loader with its Wasm export and omits both by default', () => {
  assert.equal(presentationPath({ presentation: './web/sheet.mjs' }), game.presentation);
  assert.throws(() => presentationPath({ presentation: '../sheet.mjs' }), /presentation.*fix:/);
  assertContentExports(game, ['presentation'], false);
  assert.throws(() => assertContentExports(game, [], false), /presentation.*fix:/);
  assert.throws(() => assertContentExports({}, ['presentation'], true), /presentation.*fix:/);
  assert.doesNotMatch(source({ ...game, presentation: undefined }), /presentation/i);
});

test('both check workers resolve the loader one level above the check page', async () => {
  const built = source({ ...game, startText: '{ value: 3 }' });
  const loader = presentationSource("export default () => Uint8Array.of(11);");
  const entry = './check/worker.mjs';
  const shared = {
    './check/schema.mjs': 'export const input = {}, argumentsShape = {}, tickRate = 60, seed = 1n;',
    './check/protocol.mjs': 'export const messages = {};',
    './ring/shared/replies.mjs': await readSource('gpu/web/shared/replies.mjs'),
  };
  for (const name of ['refusal', 'wire', 'record']) shared[`./check/${name}.mjs`] = await readSource(`game/web/${name}.mjs`);
  for (const name of ['ring', 'command-reader', 'reply-schema']) shared[`./ring/${name}.mjs`] = await readSource(`gpu/ring/${name}.mjs`);
  for (const script of [instrument(host, built, '').worker, probing(host, built, '').worker]) {
    const sources = { ...shared, [entry]: script, './presentation.mjs': loader };
    const { main } = await bundleJs(entry, sources, { marks: true });
    assert(main.modules.includes('./presentation.mjs'));
    assert.match(main.code, /Uint8Array\.of\(11\)/);
    assert(script.includes("loadPresentation, new URL('../', import.meta.url)"));
  }
  const plain = source({ ...game, presentation: undefined });
  const without = { ...shared, [entry]: probing(host, plain, '').worker };
  const before = await bundleJs(entry, { ...without, './presentation.mjs': loader });
  const after = await bundleJs(entry, without);
  assert.deepEqual(before.chunks, after.chunks);
  assertUnbundledDev(['presentation.mjs'], [], game);
  assert.throws(() => assertUnbundledDev([], [], game), /missing: presentation.mjs/);
});

// Run the served worker with only the Wasm instance and its supporting modules doubled.
async function warm(url, gen) {
  const path = url + '/dev/web-worker.mjs';
  const script = await (await fetch(path)).text();
  const loader = new Bun.Transpiler({ loader: 'js' }).scanImports(script).find(row => row.kind === 'import-statement');
  const code = await (await fetch(new URL(loader.path, path))).text();
  const load = (await import('data:text/javascript;base64,' + Buffer.from(code).toString('base64'))).default;
  const memory = new Uint8Array(8), received = [];
  const wasm = {
    memory, session_new: () => 1, panicked: () => false, allocate: () => 1,
    presentation() { received.push(memory[1]); return 0; },
  };
  const api = { compileStreaming: async () => ({}), instantiate: async () => ({ exports: wasm }) };
  const body = script.replace(/^import .*;$/m, '').replaceAll('import.meta.url', JSON.stringify(path)).replaceAll('import(', 'moduleFor(');
  const handlers = new Function('self', 'loadPresentation', 'WebAssembly', 'moduleFor', 'fetch', body + '\nreturn handlers;')(
    {}, load, api, () => ({ encode: () => [] }), async () => ({ ok: true }));
  await handlers.warm({ gen });
  return received;
}

test('preview validates each snapshot before replacing the running loader', async () => {
  const dir = await mkdtemp(join(tmpdir(), 'sheet-'));
  let server;
  try {
    await writeFile(join(dir, 'page.mjs'), "export default { presentation: './web/sheet.mjs' };");
    const page = await loadPageShellOptions(dir);
    server = startWebReloadServer({ ...page, cacheRoot: dir });
    const publish = source => server.setPage(new Map([[game.presentation, Buffer.from(source)]]), 'sheet');
    assert.throws(() => publish('export const sheet = 1;'), /default loader/);
    publish("export default base => Uint8Array.of(base.pathname === '/' ? 11 : 0);");
    assert.deepEqual(await warm(server.url, 1), [11]);
    assert.throws(() => publish("import './other.mjs'; export default () => 1;"), /no imports/);
    assert.deepEqual(await warm(server.url, 2), [11]);
    publish('export default () => Uint8Array.of(22);');
    assert.deepEqual(await warm(server.url, 3), [22]);
  } finally {
    server?.stop();
    await rm(dir, { recursive: true, force: true });
  }
});

test('sheet loading overlaps compilation and device setup and crosses once before make', async () => {
  const compiled = deferred(), adapter = deferred(), sheet = deferred();
  const loads = [], copied = [];
  const h = gameWorker(source(game), { compiled, adapter, refusalSource,
    env: { loadPresentation(base, signal) { loads.push({ base, signal }); return sheet.promise; } },
    wasm: memory => ({ presentation() { copied.push([...new Uint8Array(memory.buffer, 8192, 4)]); return 0; } }),
  });
  await turns();
  assert.equal(loads.length, 1);
  assert.equal(String(loads[0].base), 'https://example.test/');
  assert.equal(loads[0].signal, h.fetches[0].init.signal);
  const id = h.send('start', start);
  compiled.resolve({});
  adapter.resolve({ info: {}, requestDevice: async () => h.raw });
  await turns();
  const calls = () => h.calls.map(([name]) => name).filter(name => ['set_capabilities', 'presentation', 'make', 'frame'].includes(name));
  assert.deepEqual(calls(), ['set_capabilities']);
  sheet.resolve(Uint8Array.of(0, 11, 22, 33, 255, 0).subarray(1, 5));
  await turns();
  assert.equal(h.reply(id)?.error, '');
  assert.deepEqual(calls(), ['set_capabilities', 'presentation', 'make', 'frame']);
  assert.deepEqual(copied, [[11, 22, 33, 255]]);
  await h.stop();
});

test('rejected, empty or invalid results and cancellation stop before registration', async () => {
  const oversized = new (class extends Uint8Array { get length() { return 2 ** 31; } })(1);
  for (const result of ['missing', undefined, new Uint8Array(), new Uint32Array(1), oversized, 'cancel']) {
    const sheet = deferred();
    const h = gameWorker(source(game), { refusalSource, env: { loadPresentation: () => sheet.promise } });
    const id = h.send('start', start);
    if (result === 'missing') sheet.reject(Error('missing sheet'));
    else if (result === 'cancel') {
      await turns();
      await h.stop();
      assert(h.fetches[0].init.signal.aborted);
      sheet.resolve(Uint8Array.of(1));
    } else sheet.resolve(result);
    await turns();
    assert.match(h.reply(id)?.error, result === 'cancel' ? /stopped/ : result === 'missing' ? /missing sheet/ : /presentation.*fix:/);
    assert(!h.calls.some(([name, freed]) => freed || ['presentation', 'make', 'frame'].includes(name)));
    await h.stop();
  }
});
