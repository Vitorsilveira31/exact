import assert from 'node:assert/strict';
import { test } from 'bun:test';
import { readFile } from 'node:fs/promises';
import { pack, page } from '../store.mjs';

// A page's settings are what its host can use: a key table maps codes to action names, a
// volume names its bus. A setter refuses anything else before it writes; a load reports it
// with E0743 and uses the defaults in its place. The save that holds it still loads.

const config = { save: 'save', settings: 'settings' };
const encoded = value => new TextEncoder().encode(JSON.stringify(value));
const defaults = { keys: { KeyA: 'left' }, volumes: {} };

async function host(make = page, blobs = new Map()) {
  const writes = [], dropped = [], aside = [];
  const storage = {
    status: {}, close() {},
    get: async name => blobs.get(name),
    put: async (name, bytes) => { writes.push(name); blobs.set(name, Uint8Array.from(bytes)); },
    drop: async name => { dropped.push(name); blobs.delete(name); },
    refused: async () => aside[0] ?? null,
    putRefused: async (save, identity, bytes) => { aside.push({ save, identity, bytes: Uint8Array.from(bytes) }); },
  };
  const launch = async () => {
    const keeper = await make({ KeyA: 'left' }, config, storage);
    const controls = keeper.controls({
      request: async () => Uint8Array.of(4), release() {}, stop() {},
    });
    return { keeper, ...controls };
  };
  return { launch, writes, dropped, blobs, aside };
}

const badBindings = [
  ['a missing action', { KeyD: undefined }],
  ['a null action', { KeyD: null }],
  ['a number for an action', { KeyD: 5 }],
  ['a list for an action', { KeyD: ['right'] }],
  ['a missing table', undefined],
  ['true', true],
  ['a number', 5],
  ['text', 'KeyD'],
  ['a list', ['right']],
  ['a map', new Map([['KeyD', 'right']])],
];

async function rebindRefused(make = page) {
  for (const [what, value] of badBindings) {
    const h = await host(make), c = await h.launch();
    await assert.rejects(c.rebind(value), /invalid bindings; fix:/, `a rebinding to ${what} is refused`);
    assert.deepEqual(h.writes, [], `a rebinding to ${what} writes nothing`);
    assert.deepEqual(c.settings(), defaults, `a rebinding to ${what} keeps the bindings`);
    assert.deepEqual((await h.launch()).settings(), defaults, `a rebinding to ${what} reopens as before`);
    await c.rebind({ KeyD: 'right' });
    assert.deepEqual((await h.launch()).settings().keys, { KeyD: 'right' }, 'the queue remains usable');
  }
}

test('a rebinding that does not map each code to an action name is refused and keeps the bindings',
  () => rebindRefused());

test('an empty table is a rebinding the caller states, and reopens as one', async () => {
  const h = await host(), c = await h.launch();
  await c.rebind({});
  assert.deepEqual((await h.launch()).settings(), { keys: {}, volumes: {} });
});

async function volumeRefused(make = page) {
  for (const name of [undefined, null, 5, ['master'], {}]) {
    const h = await host(make), c = await h.launch();
    await assert.rejects(c.volume(name, 425), /invalid volume; fix:/, `a volume named ${String(name)} is refused`);
    assert.deepEqual(h.writes, [], `a volume named ${String(name)} writes nothing`);
    assert.deepEqual((await h.launch()).settings(), defaults);
  }
}

test('a volume whose bus is not a name is refused and writes nothing', () => volumeRefused());

// Each with the key table that a save holding it still gives, where that is not the default.
const badSettings = [
  ['keys that are true', { keys: true, volumes: {} }],
  ['keys that are text', { keys: 'ab', volumes: {} }],
  ['keys that are a list', { keys: ['right'], volumes: {} }],
  ['a number for an action', { keys: { KeyD: 5 }, volumes: {} }],
  ['a null action', { keys: { KeyD: null }, volumes: {} }],
  ['volumes that are true', { keys: { KeyD: 'right' }, volumes: true }, { KeyD: 'right' }],
  ['a level that is text', { keys: { KeyD: 'right' }, volumes: { master: 'bad' } }, { KeyD: 'right' }],
  ['settings that are a list', [{ keys: {}, volumes: {} }]],
];

async function loadRefused(make = page) {
  for (const [what, value, keys = defaults.keys] of badSettings) {
    const standalone = await host(make, new Map([['settings', encoded(value)]]));
    let read = await standalone.launch();
    assert.equal(read.keeper.error?.code, 'E0743', `stored settings with ${what} are refused`);
    assert.deepEqual(read.settings(), defaults, `stored settings with ${what} leave the defaults`);
    assert.deepEqual(standalone.dropped, ['settings']);

    const resume = { actions: [], contacts: [], settings: value };
    const bytes = pack(Uint8Array.of(9), resume);
    const older = encoded({ keys: { KeyZ: 'older' }, volumes: { master: 100 } });
    const embedded = await host(make, new Map([['settings', older], ['save', bytes]]));
    read = await embedded.launch();
    assert.equal(read.keeper.error?.code, 'E0743', `a save's settings with ${what} are refused`);
    assert.deepEqual(read.settings(), { ...defaults, keys }, `a save's settings with ${what} leave the defaults, and not older settings, in place of what is invalid`);
    assert.deepEqual(read.keeper.stored?.save, Uint8Array.of(9), `a save whose settings hold ${what} keeps its world`);
    assert.deepEqual([embedded.blobs.get('save'), embedded.writes, embedded.dropped, embedded.aside], [bytes, [], [], []], 'a load leaves the record as it was');
  }
}

// One setting out of range costs that setting alone: the save, its metadata and the other settings stay.
async function recovered(make = page) {
  const library = { active: 'a', rows: [{ id: 'a' }, { id: 'b', data: 'BAUG' }] };
  const settings = { keys: { KeyD: 'right' }, volumes: { master: 5000, music: 300 } };
  const h = await host(make, new Map([['save', pack(Uint8Array.of(9), { settings, library, page: { at: 5 }, wall: -1 })]]));
  let read = await h.launch();
  assert.match(String(read.keeper.error), /E0743: the save's volumes and time cannot be used;.*fix:/);
  assert.deepEqual(read.settings(), { keys: { KeyD: 'right' }, volumes: { music: 300 } }, 'the valid settings are kept');
  assert(Math.abs(Date.now() - read.keeper.stored.resume.wall) < 60_000, 'the time of the load replaces an invalid time');
  await read.volume('master', 500);
  read = await h.launch();
  assert.equal(read.keeper.error, null, 'the next write leaves a valid record');
  assert.deepEqual([...read.keeper.stored.save], [9]);
  assert.deepEqual([read.keeper.stored.resume.library, read.keeper.stored.resume.page], [library, { at: 5 }], 'the metadata is kept');
  assert.deepEqual(read.settings().volumes, { music: 300, master: 500 });
}

test('an invalid volume in a save costs that volume, and not the save or its metadata', () => recovered());

test('a report lists every setting that cannot be used', async () => {
  const resume = { settings: { keys: true, volumes: true }, wall: -1 };
  const { keeper } = await (await host(page, new Map([['save', pack(Uint8Array.of(9), resume)]]))).launch();
  assert.match(String(keeper.error), /the save's key bindings, volumes, and time cannot be used/);
});

test('a report names the invalid setting of a save, whatever an older settings record holds', async () => {
  const bytes = pack(Uint8Array.of(9), { settings: { keys: {}, volumes: { master: 5000 } } });
  const { keeper } = await (await host(page, new Map([['settings', encoded(true)], ['save', bytes]]))).launch();
  assert.match(String(keeper.error), /the save's volumes cannot be used/);
});

test('stored key bindings that cannot be used leave the volumes beside them', async () => {
  const settings = { keys: { KeyD: 5, KeyB: 'jump' }, volumes: { master: 300 } };
  const read = await (await host(page, new Map([['save', pack(Uint8Array.of(9), { settings })]]))).launch();
  assert.match(String(read.keeper.error), /the save's key bindings cannot be used/);
  assert.deepEqual(read.settings(), { ...defaults, volumes: { master: 300 } });
});

test('stored settings a host cannot use are reported with E0743, standalone or in a save',
  () => loadRefused());

test('a save written by the page reopens with its world and settings', async () => {
  const h = await host(), c = await h.launch();
  await c.rebind({ KeyD: 'right' }); await c.volume('master', 725); await c.keep();
  const read = await h.launch();
  assert.equal(read.keeper.error, null);
  assert.deepEqual([...read.keeper.stored.save], [4]);
  assert.deepEqual(read.settings(), { keys: { KeyD: 'right' }, volumes: { master: 725 } });
});

async function rebindSnapshot(make = page) {
  const h = await host(make), c = await h.launch();
  const submitted = { KeyB: 'jump' };
  const rebound = c.rebind(submitted);
  submitted.KeyB = 'duck';
  await rebound;
  assert.deepEqual(c.settings().keys, { KeyB: 'jump' }, 'active settings keep the submitted bindings');
  assert.deepEqual((await h.launch()).settings().keys, { KeyB: 'jump' }, 'persisted settings keep the submitted bindings');

  // Queued behind an earlier update: volume runs first, rebind keeps its snapshot and merges that volume.
  const second = { KeyC: 'dash' };
  const volDone = c.volume('music', 600);
  const rebindDone = c.rebind(second);
  second.KeyC = 'crawl';
  await Promise.all([volDone, rebindDone]);
  assert.deepEqual(c.settings(), { keys: { KeyC: 'dash' }, volumes: { music: 600 } });
  assert.deepEqual((await h.launch()).settings(), { keys: { KeyC: 'dash' }, volumes: { music: 600 } });
}

test('mutating the caller key map after rebind keeps the submitted bindings active and durable',
  () => rebindSnapshot());

test('seeded rebinding that copies its key map inside the queue callback is refused', async () => {
  const make = await mutated(
    'rebind: (value, nextKeys = plain(value) ? { ...value } : null) => enqueue(async () => {\n          const next = { ...settings(), keys: nextKeys };',
    'rebind: value => enqueue(async () => {\n          const next = { ...settings(), keys: plain(value) ? { ...value } : null };',
  );
  await assert.rejects(rebindSnapshot(make), /submitted bindings/);
});

async function mutated(before, after) {
  const source = await readFile(new URL('../store.mjs', import.meta.url), 'utf8');
  assert(source.includes(before), 'the seed changes the implementation');
  return new Function(source.replace(before, after).replace(/^export (default )?/gm, '') + '; return page;')();
}

test('seeded rebinding that reads an action as text is refused', async () => {
  const make = await mutated("typeof text === 'string' && ", '');
  await assert.rejects(rebindRefused(make), /a missing action is refused/);
  await assert.rejects(volumeRefused(make), /named undefined is refused/);
});

test('seeded setting that takes any object for a table is refused', async () => {
  const make = await mutated('const plain = value =>', 'const plain = value => true ||');
  await assert.rejects(loadRefused(make), /keys that are true are refused/);
});

test('seeded load that trusts a save\'s settings is refused', async () => {
  const make = await mutated("if (!keysValid(found?.keys)) invalid.push('key bindings');", '');
  await assert.rejects(loadRefused(make), /a save's settings with keys that are true are refused/);
});

test('seeded load that refuses a save for one setting is refused', async () => {
  const make = await mutated("if (invalid.length) surfaced = refusal('partly', new Intl.ListFormat('en').format(invalid));",
    "if (invalid.length) { surfaced = refusal('partly', new Intl.ListFormat('en').format(invalid)); await storage.drop(config.save); stored = null; }");
  await assert.rejects(loadRefused(make), /keeps its world/);
  await assert.rejects(recovered(make));
});
