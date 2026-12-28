import {afterAll, beforeAll, expect, test} from 'bun:test';
import {mkdirSync, mkdtempSync, rmSync, writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
import {suiteBrowser} from '../../tools/browser/launch.mjs';
import {until, webPublisher} from './support/browser.mjs';

const contract = `component App:
  state file = "" persist
  state heard = ""
  action choose:
    file = "assets/tone.wav"
  action clear:
    file = ""
  action started:
    heard = heard + "play;"
  action stopped:
    heard = heard + "pause;"
  action failed(message: string):
    heard = heard + message + ";"
  view:
    column:
      audio file loop=true muted=true paused=false play=started pause=stopped error=failed testId="chosen"
      video "" autoplay=true muted=true error=failed testId="none"
      button "Choose" press=choose
      button "Clear" press=clear
      text heard testId="heard"
`;

/** One second of silence at 8 kHz. */
function silence() {
  const wav = Buffer.alloc(16044);
  wav.write('RIFF');
  wav.writeUInt32LE(16036, 4);
  wav.write('WAVEfmt ', 8);
  for (const [at, value] of [[16, 16], [24, 8000], [28, 16000]]) wav.writeUInt32LE(value, at);
  for (const [at, value] of [[20, 1], [22, 1], [32, 2], [34, 16]]) wav.writeUInt16LE(value, at);
  wav.write('data', 36);
  wav.writeUInt32LE(16000, 40);
  return wav;
}

let root, server;
beforeAll(() => {
  root = mkdtempSync(join(tmpdir(), 'exact-chosen-sound-'));
  mkdirSync(join(root, 'assets'));
  writeFileSync(join(root, 'app.json'), '{"app":{"id":"test.sound","name":"Sound"}}');
  writeFileSync(join(root, 'app.contract'), contract);
  writeFileSync(join(root, 'assets/tone.wav'), silence());
  const build = Bun.spawnSync([webPublisher(process.env.EXACT_BIN), '--static-web', 'build', root, '--out', join(root, 'site')]);
  expect(build.exitCode, build.stdout.toString()).toBe(0);
  server = Bun.serve({
    hostname: '127.0.0.1',
    port: 0,
    async fetch(request) {
      const {pathname} = new URL(request.url);
      const file = Bun.file(join(root, 'site', pathname === '/' ? 'index.html' : pathname));
      if (!await file.exists()) return new Response('', {status: 404});
      // WebKit plays nothing from a server without ranges.
      const range = request.headers.get('range')?.match(/bytes=(\d+)-(\d*)/);
      if (!range) return new Response(file);
      const first = +range[1], last = range[2] ? +range[2] : file.size - 1;
      return new Response(file.slice(first, last + 1), {
        status: 206,
        headers: {'content-type': file.type, 'content-range': `bytes ${first}-${last}/${file.size}`},
      });
    },
  });
}, 60000);
afterAll(() => {
  server?.stop(true);
  rmSync(root, {recursive: true, force: true});
});

for (const engine of ['chromium', ...(process.platform === 'darwin' ? ['webkit', 'firefox'] : [])]) {
  test(`${engine}: a player whose file is not chosen yet has none, and reports nothing`, async () => {
    const page = await (await suiteBrowser(engine)).newPage();
    page.setDefaultTimeout(5000);
    await page.goto(`http://127.0.0.1:${server.port}/`);
    const chosen = page.getByTestId('chosen'), heard = () => page.getByTestId('heard').textContent();
    const press = name => page.getByRole('button', {name}).click();
    const plays = () => chosen.evaluate(n => n.readyState > 2 && !n.paused);
    const empty = () => chosen.evaluate(n => !n.hasAttribute('src') && !n.networkState && n.paused && !n.error);
    // Clearing an empty player changes nothing. Any report of the opening page came before the press.
    await press('Clear');
    expect(await heard()).toBe('');
    await until(empty, 'no file');
    expect(await page.getByTestId('none').evaluate(n => n.hasAttribute('src'))).toBe(false);

    await press('Choose');
    await until(plays, 'the chosen file');
    await until(async () => await heard() !== '', 'play');
    expect(await heard()).toBe('play;');

    await press('Clear');
    await until(empty, 'no file again');
    await press('Choose');
    await until(plays, 'the file again');
    await until(async () => (await heard()).endsWith('play;play;'), 'second play');
    expect(await heard()).toBe('play;play;');

    // The page was published without a file and opens with the stored one. Chrome does not start a
    // sound there before a press.
    await page.reload();
    await until(() => chosen.evaluate(n => n.readyState > 0), 'the stored file');
    await press('Clear');
    await until(empty, 'no file');
    await page.reload();
    await until(empty, 'no stored file');
    expect(await heard()).toBe('');
    await page.close();
  }, 60000);
}
