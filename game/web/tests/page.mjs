import assert from 'node:assert/strict';
import { resolve } from 'node:path';
import { parseArgs } from 'node:util';
import { NIGHTLY, selectGame, serve } from '../build.mjs';
import { decodePng } from '../../../tools/browser/png.mjs';
import { heldDraw } from './held.mjs';
import { Steps } from './steps.mjs';
import { Owner } from '../../scripts/check-owner.mjs';
import { ownedDirectory, ownedServer, reportCleanup } from '../../scripts/check-resources.mjs';

/** The page builds a browser check runs, by profile. */
const BUILDS = { development: ['--development'], nightly: ['--toolchain', NIGHTLY], stable: ['--toolchain', 'stable'] };
/** A profile's build of a page with its check, and the seed, if any, on every profile. */
export const pageBuild = (name, profile, seed) => [process.execPath, 'game/web/build.mjs', '--game', name, ...BUILDS[profile], '--check', ...(seed ? ['--seed', seed] : [])];

export const releases = ['nightly', 'stable'];

/** Run the requested game's releases or return the options for the host acceptance suite. */
export async function checkRequestedGame(seeds) {
  const { values: { game, toolchain, seed = '', record } } = parseArgs({ options: {
    game: { type: 'string' }, toolchain: { type: 'string' }, seed: { type: 'string' }, record: { type: 'boolean' },
  } });
  if (game === undefined) {
    assert(toolchain === undefined, 'pass --game <directory> with --toolchain');
    assert(!seed || seeds.includes(seed), 'unknown seeded failure');
    return { seed, record };
  }
  assert(!record && !seed, 'a release check takes no --record or --seed');
  await checkPage(game, {
    profiles: releases,
    toolchain,
    check: async (browser, origin) => heldDraw(await browser.newPage(), origin),
    summary: digests => ({ digests }),
  });
}

/**
 * Run optional setup once before building the selected profiles. Each profile gets its
 * own browser and the same setup result as the last argument to `check`. After all
 * profiles pass, `agree` compares their results and `summary` supplies the verdict details.
 */
export async function checkPage(name, { check, prepare, profiles = Object.keys(BUILDS), toolchain, build = pageBuild, agree = () => {}, summary = () => ({}) }) {
  const { chromium: choose } = await import('../../../tools/browser/launch.mjs');
  const argv = process.argv, option = flag => (argv.includes(flag) ? argv[argv.indexOf(flag) + 1] : '');
  const owner = new Owner(), seed = option('--seed'), only = toolchain ?? option('--toolchain'), steps = new Steps('', owner), started = performance.now();
  const result = await owner.run(async () => {
    assert(!only || profiles.includes(only), `unknown profile ${only}; fix: pass --toolchain ${profiles.join(', --toolchain ')}`);
    const game = await selectGame(['--game', name]);
    const directory = await ownedDirectory(owner, game.own ? undefined : resolve(game.dist, 'run-')).ready;
    const selected = choose({ needs: ['gpu'] });
    assert(!selected.unavailable, selected.unavailable);
    const prepared = await prepare?.(steps, owner);
    const server = await ownedServer(owner, () => serve(0, directory)).ready;
    const origin = `http://127.0.0.1:${server.port}`, results = {};
    for (const profile of only ? [only] : profiles) {
      await steps.build(build(name, profile, seed), directory);
      const browser = await steps.launch(selected.executable, profile);
      results[profile] = await steps.group(`${profile}.check`, () => check(browser, origin, profile, directory, owner, prepared));
      await steps.close(profile);
    }
    agree(results);
    console.log(JSON.stringify({ status: 'PASS', game: name, seed, profiles: Object.keys(results), ...summary(results), elapsedMs: Math.round(performance.now() - started) }));
  });
  reportCleanup(result);
  process.exit(result.status);
}

export async function captureCanvas(page) {
  return decodePng(await page.locator('canvas').screenshot());
}

/** Read the canvas as presented, with transparent black beyond its edges. */
export async function canvasPixels(page, box) {
  return region(await captureCanvas(page), box);
}

function region({ width, height, data }, box) {
  const pixels = new Uint8Array(box.width * box.height * 4);
  const left = Math.max(0, box.x), right = Math.min(width, box.x + box.width);
  for (let y = Math.max(0, box.y); left < right && y < Math.min(height, box.y + box.height); y++) {
    pixels.set(data.subarray(4 * (y * width + left), 4 * (y * width + right)),
      4 * ((y - box.y) * box.width + left - box.x));
  }
  return { width, height, pixels };
}

/**
 * A picture `draw` returned is of something, and the canvas shows it: its report names rectangles
 * and colours, and at least `share` of the region `box` (in the screenshot's pixels) is within
 * `tolerance` of `rgb` in each channel. A frame encoded and never copied to the canvas fails here,
 * where its digest and the world's hash do not.
 */
export async function assertPresented(page, picture, sample, label) {
  return assertRegion(await captureCanvas(page), picture, sample, label);
}

export function assertRegion(image, picture, { box, rgb, tolerance = 24, share = 0.5 }, label) {
  assert(picture.report.rectangles?.length > 0 && picture.report.colours?.length > 0, `${label}: the drawn report names nothing drawn`);
  const { width, height, pixels } = region(image, box), count = pixels.length / 4;
  let near = 0;
  for (let i = 0; i < count; i++) if (rgb.every((c, k) => Math.abs(pixels[4 * i + k] - c) <= tolerance)) near++;
  assert(near >= share * count, `${label}: ${near} of ${count} pixels of the canvas (${width} by ${height}) at ${JSON.stringify(box)} are within ${tolerance} of rgb(${rgb}), under ${share} of them; the frame drawn is not what the canvas shows`);
  return { near, count, rectangles: picture.report.rectangles.length, colours: picture.report.colours.length };
}
