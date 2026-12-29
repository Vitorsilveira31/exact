import assert from 'node:assert/strict';
import { test } from 'bun:test';
import { copyFile, mkdtemp, readFile, rm, writeFile } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { gameWorker, turns } from './lifecycle-cases.mjs';
import { pageSeams } from '../pages.mjs';
import { assertResumeExport } from '../build.mjs';

test('Starter 2D with app-managed saves exports live resume in the built Wasm', async () => {
  const dir = await mkdtemp(join(tmpdir(), 'starter-resume-'));
  try {
    await copyFile('game/starter/2d/Cargo.toml', join(dir, 'Cargo.toml'));
    const page = await readFile('game/starter/2d/page.mjs', 'utf8');
    await writeFile(join(dir, 'page.mjs'), page.replace("html: 'web/index.html'", 'resume: true'));
    const dist = join(dir, 'dist');
    const child = Bun.spawn([process.execPath, 'game/web/build.mjs', '--game', dir, '--development'], {
      env: { ...process.env, GAME_WEB_DIST: dist }, stdout: 'ignore', stderr: 'pipe',
    });
    const error = await new Response(child.stderr).text();
    assert.equal(await child.exited, 0, error);
    const wasm = await WebAssembly.compile(await readFile(join(dist, 'fixture.wasm')));
    assert(WebAssembly.Module.exports(wasm).some(e => e.name === 'resume_live' && e.kind === 'function'));
  } finally {
    await rm(dir, { recursive: true, force: true });
  }
}, 600_000);

test('only a page with a store or app-managed saves exports live resume', () => {
  assertResumeExport({}, []);
  assert.throws(() => assertResumeExport({}, ['resume_live']), /resume_live export linked/);
  for (const page of [{ resume: true }, { store: {} }]) {
    assertResumeExport(page, ['resume_live']);
    assert.throws(() => assertResumeExport(page, []), /resume_live export missing/);
  }
});

const read = file => readFile('game/web/' + file, 'utf8');
const host = await read('host.mjs'), worker = await read('worker.mjs'), refusalSource = await read('refusal.mjs');
function page(options) {
  const sources = { './host.mjs': host, './worker.mjs': worker };
  pageSeams(sources, { keys: {}, startText: '{}', ...options });
  return sources['./worker.mjs'];
}

const app = page({ resume: true });
async function start(source, resume, refuse, world) {
  let loaded;
  const h = gameWorker(source, { refusalSource, flags: { BRIDGE: !!world },
    env: { decode: () => world, messagesIn: { add: 'U8' } }, wasm: memory => ({
    load: () => {
      loaded = [...new Uint8Array(memory.buffer, 8192, 3)];
      if (refuse === 'load') throw Error('incompatible save');
      return 0;
    },
    resume_live: () => {
      if (refuse === 'resume_live') throw Error('cannot resume');
      return 0;
    },
  }) });
  const id = h.send('start', { canvas: {}, facts: { width: 100, height: 100, ratio: 1 }, options: { held: true, resume } });
  await turns();
  const calls = () => h.calls.map(([name]) => name).filter(name => ['load', 'resume_live', 'frame'].includes(name));
  return { h, calls, loaded, error: h.reply(id).error };
}

async function resumed(source, bytes) {
  const { h, calls, loaded, error } = await start(source, bytes);
  assert.equal(error, '');
  assert.deepEqual(calls(), ['load', 'resume_live', 'frame']);
  assert.deepEqual(loaded, [4, 2, 1]);
  const id = h.send('load', { bytes: [4, 2, 1] });
  await turns();
  assert.equal(h.reply(id).error, '');
  assert.deepEqual(calls(), ['load', 'resume_live', 'frame', 'load']);
  await h.stop();
}

test('a selected slot resumes before the first frame and a later load stays exact', async () => {
  assert.doesNotMatch(app, /store\.mjs/);
  assert.doesNotMatch(page({}), /resume_live/);
  assert.deepEqual((await start(app)).calls(), ['frame']);
  await resumed(app, [4, 2, 1]);
  await resumed(app, Uint8Array.of(0, 4, 2, 1, 0).subarray(1, 4));
});

test('a bridge counts saved messages but leaves startup releases to the session', async () => {
  const bytes = [4, 2, 1];
  const kind = { name: 'Message', 0: { topic: 'add', payload: [1] } };
  const world = [{ player: 0, kind: { name: 'Pressed', 0: 'move' } }, ...Array(64).fill({ at: 1n, kind })];
  const { h, error } = await start(app, bytes, null, world);
  assert.equal(error, '');
  const inputs = () => h.calls.filter(([name]) => name === 'input').length;
  assert.equal(inputs(), 0);
  const sent = h.send('input', { kind });
  await turns();
  assert.match(h.reply(sent).error, /64 messages/);
  const id = h.send('load', { bytes });
  await turns();
  assert.equal(h.reply(id).error, '');
  assert.equal(inputs(), 1);
  await h.stop();
});

test('a refused slot or failed reconciliation stops startup before drawing', async () => {
  for (const [refuse, reason] of [['load', /incompatible save/], ['resume_live', /cannot resume/]]) {
    const bytes = [4, 2, 1], result = await start(app, bytes, refuse);
    assert.match(result.error, reason);
    assert.deepEqual(result.calls(), refuse === 'load' ? ['load'] : ['load', 'resume_live']);
    assert.deepEqual(bytes, [4, 2, 1]);
    assert.equal(result.h.frames.size, 0);
  }
});

test('seeded startup without releasing saved input is refused', async () => {
  const seeded = app.replace("invoke('resume_live');", '');
  assert.notEqual(seeded, app);
  await assert.rejects(resumed(seeded, [4, 2, 1]), assert.AssertionError);
});

test('malformed bytes cannot become a different save through conversion', async () => {
  for (const bytes of [null, {}, [4, , 1], [4, -1, 1], [4, 256, 1], [4, 2.5, 1]]) {
    const result = await start(app, bytes);
    assert.match(result.error, /resume.*fix:.*save\(\)/);
    assert.deepEqual(result.calls(), []);
  }
});

test('a slot with an away clock carries the wall time saved with its world', async () => {
  const source = page({ resume: true, away: { topic: 'away', most: 1000 } });
  const bytes = [4, 2, 1];
  for (const invalid of [bytes, { bytes, wall: -1 }]) {
    const result = await start(source, invalid);
    assert.match(result.error, /resume.*fix:.*wall/);
    assert.deepEqual(result.calls(), []);
  }
  const { h, error, loaded } = await start(source, { bytes, wall: 123 });
  assert.equal(error, '');
  assert.deepEqual(loaded, bytes);
  const id = h.send('save');
  await turns();
  assert.equal(h.reply(id).result.wall, 123);
  await h.stop();
});
