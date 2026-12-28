import '../bun-pin.mjs';
import assert from 'node:assert/strict';
import { test } from 'bun:test';
import { cpSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { delimiter, join, resolve } from 'node:path';
import { gameWorker } from './lifecycle-cases.mjs';
import { devicePage, pointer } from './device-harness.mjs';

const SLOTS = ['First', 'Second', 'Third', 'Fourth', 'Fifth', 'Sixth'], PHASES = ['Down', 'Move', 'Up', 'Cancel'];
const finger = (page, type, id, x = id) => page.canvas.dispatch(type, { ...pointer(id, 1, [10 + x, 20]), pointerType: 'touch' });

/** Each contact a page sent, as its slot's index, phase and x in points. */
const read = {
  keys: page => page.sent.filter(m => m.type === 'input' && m.kind.name === 'Contact').map(({ kind }) => [SLOTS.indexOf(kind[0].name), kind[1].phase.name, kind[1].position[0] / 64]),
  devices: page => page.events().filter(e => e.name === 'Pointer').map(e => [e[0][4] >> 2, PHASES[e[0][4] & 3], e[0][0] - 10]),
};

async function five(form, mutate) {
  const page = await devicePage({ devices: form === 'devices', keys: {}, multiTouch: true, mutate });
  try {
    const captured = [];
    page.canvas.setPointerCapture = id => captured.push(id);
    page.clear();
    for (const id of [11, 12, 13, 14, 15]) finger(page, 'pointerdown', id);
    finger(page, 'pointermove', 14, 40);
    finger(page, 'pointerup', 12);
    finger(page, 'lostpointercapture', 12);
    finger(page, 'pointermove', 12, 90);
    finger(page, 'pointerdown', 16);
    finger(page, 'pointercancel', 11, 0);
    assert.deepEqual(captured, [11, 12, 13, 14, 15, 16], 'each finger is captured');
    assert.deepEqual(read[form](page), [
      [0, 'Down', 11], [1, 'Down', 12], [2, 'Down', 13], [3, 'Down', 14], [4, 'Down', 15],
      [3, 'Move', 40], [1, 'Up', 12], [1, 'Down', 16], [0, 'Cancel', 0],
    ]);
    page.clear();
    page.win.dispatch('blur');
    if (form === 'keys') assert.deepEqual(read.keys(page).sort(), [[1, 'Cancel', 16], [2, 'Cancel', 13], [3, 'Cancel', 40], [4, 'Cancel', 15]]);
    page.clear();
    for (let id = 20; id < 37; id++) finger(page, 'pointerdown', id);
    assert.equal(read[form](page).length, 16, 'the page starts again with every slot free');
    assert.match(String(page.errors), /a contact beyond 16 is ignored/);
  } finally { await page.game.close(); }
}

for (const form of ['keys', 'devices']) test(`five fingers keep their slots on a page with ${form}`, () => five(form));

for (const form of ['keys', 'devices']) test(`a pointer that goes down again without its up ends its first contact on a page with ${form}`, async () => {
  const page = await devicePage({ devices: form === 'devices', keys: {}, multiTouch: true });
  try {
    page.clear();
    finger(page, 'pointerdown', 1, 5);
    for (let x = 6; x < 26; x++) finger(page, 'pointerdown', 1, x);
    finger(page, 'pointerup', 1, 26);
    assert.deepEqual(read[form](page), [
      [0, 'Down', 5], ...Array.from({ length: 20 }, (_, n) => [[0, 'Cancel', n + 5], [0, 'Down', n + 6]]).flat(), [0, 'Up', 26],
    ]);
    page.clear();
    for (let id = 20; id < 36; id++) finger(page, 'pointerdown', id);
    assert.equal(read[form](page).length, 16, 'every slot is free again');
    assert.deepEqual(page.errors, []);
  } finally { await page.game.close(); }
});

test('seeded: a page that keeps the first contact alone is refused', async () => {
  const alone = source => source.replace("MULTI_TOUCH ? phase !== 'Down' && !contacts.has(e.pointerId) : ", '').replace("true ? phase !== 'Down' && !contacts.has(e.pointerId) : ", '');
  await assert.rejects(five('keys', alone), /each finger is captured/);
});

test('a page without multiTouch sends its one pointer', async () => {
  const page = await devicePage({ devices: false, keys: {} });
  try {
    page.clear();
    finger(page, 'pointerdown', 1);
    finger(page, 'pointerdown', 2);
    assert.deepEqual(page.sent.map(m => m.kind.name), ['Pointer']);
  } finally { await page.game.close(); }
});

test('multiTouch and captured look are refused together', () =>
  assert.rejects(devicePage({ multiTouch: true, pointerLock: true }), /do not share a page; fix: remove multiTouch/));

test('the look rows of a multi-touch page are described with the slots its world has', () => {
  const dir = mkdtempSync(join(tmpdir(), 'multi touch looks ')), fixture = resolve('game/fixtures/look-rows'), seen = join(dir, 'flags');
  try {
    for (const file of ['Cargo.toml', 'web/index.html', 'content']) cpSync(join(fixture, file), join(dir, file), { recursive: true });
    writeFileSync(join(dir, 'page.mjs'), readFileSync(join(fixture, 'page.mjs'), 'utf8').replace("looks: 'content',", "looks: 'content', multiTouch: true,"));
    writeFileSync(join(dir, 'cargo'), `#!/bin/sh
case "$*" in *'--example description'*) printf %s "$CARGO_ENCODED_RUSTFLAGS" > '${seen}'; exit 1 ;; esac
exec '${Bun.which('cargo')}' "$@"
`, { mode: 0o755 });
    const built = Bun.spawnSync([process.execPath, 'game/web/build.mjs', '--game', dir, '--development'], {
      stdout: 'pipe', stderr: 'pipe', env: { ...process.env, GAME_WEB_DIST: join(dir, 'dist'), PATH: [dir, process.env.PATH].join(delimiter) },
    });
    assert.match(built.stderr.toString(), /--example description/);
    assert.equal(readFileSync(seen, 'utf8'), '--cfg=exact_game_two_contacts\x1f--cfg=exact_game_multi_touch');
  } finally { rmSync(dir, { recursive: true, force: true }); }
}, 60_000);

function loadWorker(load, buttons = []) {
  let epoch = 0;
  return (built, receive) => gameWorker(built['./worker.mjs'], {
    receive, refusalSource: readFileSync('game/web/refusal.mjs', 'utf8'),
    wasm: () => ({
      load() { load(); epoch++; return 0; },
      devices_epoch: () => epoch,
      devices_button(_, code, down) { buttons.push([code, down]); return 0; },
    }),
  });
}

test('loading does not restore the old pointer owner’s mouse button', async () => {
  const buttons = [];
  const page = await devicePage({ multiTouch: true, connect: loadWorker(() => {}, buttons) });
  try {
    page.canvas.dispatch('pointerdown', pointer(1, 1));
    await page.game.load(new Uint8Array());
    assert.deepEqual(buttons, [[0, 1]]);
  } finally { await page.game.close(); }
});

for (const form of ['keys', 'devices']) test(`a refused load keeps the held finger on a ${form} page`, async () => {
  const connect = loadWorker(() => { throw Error('bad save'); });
  const page = await devicePage({ devices: form === 'devices', keys: {}, multiTouch: true, connect });
  try {
    finger(page, 'pointerdown', 1);
    page.clear();
    await assert.rejects(page.game.load(new Uint8Array()), /bad save/);
    assert.deepEqual(page.sent.map(m => m.type), ['load']);
    finger(page, 'pointermove', 1, 8);
    page.canvas.dispatch('pointercancel', {pointerId: 1});
    assert.deepEqual(read[form](page), [[0, 'Move', 8], [0, 'Cancel', 8]]);
    if (form === 'devices') assert.deepEqual(page.events().filter(e => e.name === 'Button').map(e => e[1]), [false]);
  } finally { await page.game.close(); }
});

for (const form of ['keys', 'devices']) test(`loading frees all fingers on a ${form} page`, async () => {
  const page = await devicePage({ devices: form === 'devices', keys: {}, multiTouch: true });
  try {
    for (let id = 1; id <= 16; id++) finger(page, 'pointerdown', id);
    page.clear();
    const loading = page.game.load(new Uint8Array());
    assert.deepEqual(page.sent.map(m => m.type), ['load']);
    await loading;
    assert.deepEqual(page.sent.map(m => m.type), ['load']);
    page.clear();
    finger(page, 'pointerdown', 17);
    for (let id = 1; id <= 16; id++) finger(page, 'pointerup', id);
    finger(page, 'pointerup', 17);
    assert.deepEqual(read[form](page), [[0, 'Down', 17], [0, 'Up', 17]]);
    if (form === 'devices') assert.deepEqual(page.events().filter(e => e.name === 'Button').map(e => e[1]), [true, false]);
  } finally { await page.game.close(); }
});

test('a refused finger cannot own a button', async () => {
  // Seed a full slot table without a button owner so admission alone guards the press.
  const mutate = source => source.replace('Array(16).fill(null)', 'Array.from({length: 16}, (_, id) => ({id}))');
  const page = await devicePage({ devices: true, multiTouch: true, mutate });
  try {
    page.clear();
    finger(page, 'pointerdown', 17);
    finger(page, 'pointerup', 17);
    assert.match(String(page.errors), /beyond 16/);
    assert.deepEqual(page.events(), []);
  } finally { await page.game.close(); }
});
