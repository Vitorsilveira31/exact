import { assertBunVersion } from '../../../web/bun-pin.mjs';
import assert from 'node:assert/strict';
import { readFile } from 'node:fs/promises';
import { join } from 'node:path';
import { ownedDirectory } from '../../../scripts/check-resources.mjs';
import { call } from '../../../web/tests/browser.mjs';
import { assertRegion, captureCanvas, checkPage } from '../../../web/tests/page.mjs';
import { histories } from '../tests/support/pins.mjs';
import { runWasm } from '../tests/wasm.mjs';

assertBunVersion();

// Counted draws are native only. Exercise the browser with no optional GPU features.
async function coreAdapter(page) {
  await page.route('**/worker.mjs', async route => {
    const response = await route.fetch();
    const seed = `
      Object.defineProperty(GPUAdapter.prototype, 'features', { value: new Set() });
      for (const method of ['drawIndirect', 'drawIndexedIndirect']) {
        GPURenderPassEncoder.prototype[method] = () => { throw Error('expected direct mesh draws'); };
      }
    `;
    await route.fulfill({ response, body: seed + await response.text() });
  });
  await page.addInitScript(() => {
    window.createImageBitmap = () => { throw Error('the page cannot decode screenshots'); };
  });
}

async function prepare(steps, owner) {
  const path = join(await ownedDirectory(owner).ready, 'island.save');
  await steps.build(['cargo', 'run', '--offline', '--quiet', '--manifest-path', 'game/Cargo.toml',
    '-p', 'exact-game-lantern-isle', '--example', 'isle_save', '--', path]);
  return new Uint8Array(await readFile(path));
}

async function check(browser, origin, profile, directory, _owner, native) {
  const wasm = await runWasm(await readFile(join(directory, 'fixture.wasm')));
  assert.deepEqual(wasm, native, 'native and WebAssembly tick 60 saves');
  const start = async () => {
    const page = await browser.newPage();
    if (profile === 'development') await coreAdapter(page);
    await page.goto(`${origin}/index.html?held`);
    const state = () => call(page, 'state');
    const ready = await state();
    assert.equal(ready.ready, true);
    if (profile === 'development') {
      assert.equal(await page.workers()[0].evaluate(() => GPUAdapter.prototype.features.size), 0);
    }
    assert.deepEqual(ready.heightsUm, [375000, 1437500, 2250000, 1389927]);
    assert.equal(await page.locator('output').textContent(), 'Three lanterns on the seeded island');
    return {
      page, state, advance: n => call(page, 'advance', n), save: () => call(page, 'save'),
      load: bytes => call(page, 'load', bytes), close: () => page.close(),
    };
  };
  const endpoint = await histories(start, async ({ page, state }, mode) => {
    const landed = (await state()).heightsUm[3];
    assert.ok(Math.abs(landed - 639927) < 100, `${profile} ${mode} rest height ${landed} µm`);
    const picture = await call(page, 'draw', 1);
    assert.equal(Number(picture.report.tick), 60);
    const image = await captureCanvas(page);
    for (const [x, y] of [[312, 254], [479, 237], [667, 218], [366, 307]]) {
      assertRegion(image, picture, {
        box: { x, y, width: 4, height: 4 }, rgb: [255, 181, 31], tolerance: 28,
      }, `${profile} ${mode} lantern at ${x},${y}`);
    }
    const box = { x: 437, y: 236, width: 32, height: 27 };
    assertRegion(image, picture, { box, rgb: [86, 44, 18], tolerance: 3, share: 0.2 }, `${profile} ${mode} crate brace`);
    assertRegion(image, picture, { box, rgb: [202, 133, 58], tolerance: 3, share: 0.1 }, `${profile} ${mode} crate boards`);
  });
  assert.deepEqual(Uint8Array.from(endpoint), native, 'native and browser tick 60 saves');
}
await checkPage('lantern-isle', { prepare, check });
