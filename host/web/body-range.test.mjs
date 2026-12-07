// `fetch(url, {exactBodyFrom, exactBodyRange})` on the web, in a real browser
// with its own IndexedDB: the wasm host's request (http-body.js) sends the part
// of the app file the range names, read by storage-fs.js `requestBody` as a
// slice of the stored Blob, and refuses a range past the file's end, or one of
// the wrong shape, before anything is sent.
import { expect, test } from 'bun:test';
import { EXE } from '../../scripts/paths.mjs';
import { mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { resolve } from 'node:path';
import { spawnSync } from 'node:child_process';
import { suiteBrowser } from '../../scripts/agent-launch.mjs';

const ROOT = resolve(import.meta.dirname, '../..');
const built = spawnSync('cargo', ['build', '-q', '-p', 'exact-web-js'], { cwd: ROOT, encoding: 'utf8' });
if (built.status !== 0) throw new Error(built.stderr || 'grant normalizer build failed');

// The grant set as the build makes it (the exact-web-js normalizer).
function normalized(spec) {
  const scratch = mkdtempSync(resolve(tmpdir(), 'exact-grants-'));
  try {
    writeFileSync(resolve(scratch, 'grants.txt'), spec);
    const bin = resolve(process.env.CARGO_TARGET_DIR || resolve(ROOT, 'target'), `debug/exact-web-js${EXE}`);
    const run = spawnSync(bin, ['normalize-grants', resolve(scratch, 'grants.txt')], { cwd: ROOT, encoding: 'utf8' });
    if (run.status !== 0) throw new Error(run.stderr || 'grant normalizer failed');
    return JSON.parse(run.stdout);
  } finally { rmSync(scratch, { recursive: true }); }
}

test('the wasm host sends the part of the app file a range names, and refuses one past its end unsent', async () => {
  const received = [];
  const server = Bun.serve({ hostname: '127.0.0.1', port: 0, async fetch(request) {
    const path = new URL(request.url).pathname;
    if (path.endsWith('.js')) return new Response(readFileSync(resolve(import.meta.dirname, path.slice(1))), { headers: { 'content-type': 'text/javascript' } });
    if (path === '/part') { received.push(await request.text()); return new Response('stored'); }
    return new Response('<!doctype html>', { headers: { 'content-type': 'text/html' } });
  } });
  const origin = `http://127.0.0.1:${server.port}`;
  const grants = normalized(`net.fetch ${origin}\nfs.read app:/data`);
  const browser = await suiteBrowser();
  try {
    const page = await browser.newPage();
    await page.goto(origin);
    const out = await page.evaluate(async ({ grants, origin }) => {
      const { request } = await import('/http-body.js');
      const { createFileStore, requestBody } = await import('/storage-fs.js');
      const store = createFileStore('body-range');
      try { await store.writeFile('app:/data/file', new TextEncoder().encode('0123456789')); } finally { store.close(); }
      const host = { grantSet: grants, controllers: new Set(), localAssetURL: u => u, bodyFile: (path, g, range) => requestBody('body-range', g, path, range) };
      const put = bodyRange => request({ method: 'PUT', url: origin + '/part', headers: [], body: '', bodyFrom: 'app:/data/file', bodyRange }, host)
        .then(r => ({ kind: r.kind, status: r.status, body: new TextDecoder().decode(r.body) }));
      return [await put([3, 4]), await put([10, 0]), await put(undefined), await put([8, 4]), await put([1]), await put([2 ** 52, 2 ** 52])];
    }, { grants, origin });
    expect(out.slice(0, 3)).toEqual(Array(3).fill({ kind: 0, status: 200, body: 'stored' }));
    expect(received).toEqual(['3456', '', '0123456789']);
    expect(out[3]).toMatchObject({ kind: 2, body: expect.stringContaining("exactBodyFrom app:/data/file: the range ends at byte 12, past the file's 10") });
    const shape = 'exactBodyRange is {offset, length}, two integers from 0 whose sum is at most 9007199254740991';
    expect(out.slice(4)).toEqual([{ kind: 2, status: 0, body: shape }, { kind: 2, status: 0, body: shape }]);
  } finally { await browser.close(); server.stop(true); }
}, 60_000);
