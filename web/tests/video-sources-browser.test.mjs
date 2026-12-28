import {afterAll, beforeAll, expect, test} from 'bun:test';
import {mkdirSync, mkdtempSync, rmSync, writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
import {suiteBrowser} from '../../tools/browser/launch.mjs';
import clips from './fixtures/clear-clip.json';
import {until, webPublisher} from './support/browser.mjs';

// `clips` holds one film of 64 px as HEVC and as VP9: red, then half-transparent green from 24 px,
// then nothing from 40 px.
const contract = (broken, start) => `component App:
  state shown = true
  state broken = ${broken} persist
  state heard = ""
  action swap:
    broken = !broken
  action hide:
    shown = false
  action fail(message: string):
    heard = heard + message + ";"
  view:
    column background-color="#0000ff" padding=0:
      if shown:
        video ${start} loop=true muted=true playsinline=true width=64 height=64 error=fail testId="clip":
          source (broken ? "assets/none.mov" : "assets/clear.mov") type="video/quicktime; codecs=hvc1"
          source src=(broken ? "assets/none.webm" : "assets/clear.webm") type="video/webm; codecs=vp9"
      button "Swap" press=swap
      button "Hide" press=hide
      text heard testId="heard"
`;

let root, server, failing;
beforeAll(() => {
  root = mkdtempSync(join(tmpdir(), 'exact-video-sources-'));
  for (const [name, broken, start] of [['plays', false, 'paused=false'], ['fails', true, 'autoplay=true']]) {
    const app = join(root, name);
    mkdirSync(join(app, 'assets'), {recursive: true});
    writeFileSync(join(app, 'app.json'), '{"app":{"id":"test.clip","name":"Clip"}}');
    writeFileSync(join(app, 'app.contract'), contract(broken, start));
    for (const type of ['mov', 'webm']) {
      writeFileSync(join(app, 'assets/clear.' + type), Buffer.from(clips[type], 'base64'));
      writeFileSync(join(app, 'assets/none.' + type), 'no film');
    }
    const build = Bun.spawnSync([webPublisher(process.env.EXACT_BIN), '--static-web', 'build', app, '--out', join(app, 'site')]);
    expect(build.exitCode, build.stdout.toString()).toBe(0);
  }
  [server, failing] = ['plays', 'fails'].map(name => Bun.serve({
    hostname: '127.0.0.1',
    port: 0,
    async fetch(request) {
      const {pathname} = new URL(request.url);
      const file = Bun.file(join(root, name, 'site', pathname === '/' ? 'index.html' : pathname));
      if (!await file.exists()) return new Response('', {status: 404});
      // WebKit plays no film from a server without ranges.
      const range = request.headers.get('range')?.match(/bytes=(\d+)-(\d*)/);
      if (!range) return new Response(file);
      const first = +range[1], last = range[2] ? +range[2] : file.size - 1;
      return new Response(file.slice(first, last + 1), {
        status: 206,
        headers: {'content-type': file.type, 'content-range': `bytes ${first}-${last}/${file.size}`},
      });
    },
  }));
}, 60000);
afterAll(() => {
  server?.stop(true);
  failing?.stop(true);
  rmSync(root, {recursive: true, force: true});
});

/** The colours in the red, the green and the empty part of the clip, as the page shows them. */
async function colours(page) {
  const shot = (await page.screenshot({clip: {x: 0, y: 0, width: 64, height: 64}})).toString('base64');
  return page.evaluate(async shot => {
    const image = new Image(), canvas = document.createElement('canvas');
    image.src = 'data:image/png;base64,' + shot;
    await image.decode();
    [canvas.width, canvas.height] = [image.width, image.height];
    const context = canvas.getContext('2d');
    context.drawImage(image, 0, 0);
    return [10, 32, 54].map(x => [...context.getImageData(x * image.width / 64, image.height / 2, 1, 1).data.slice(0, 3)]);
  }, shot);
}

for (const engine of ['chromium', ...(process.platform === 'darwin' ? ['webkit', 'firefox'] : [])]) {
  test(`${engine}: a video plays the first source that it can, and the page shows through it`, async () => {
    const page = await (await suiteBrowser(engine)).newPage();
    page.setDefaultTimeout(5000);
    await page.goto(`http://127.0.0.1:${server.port}/`);
    const clip = page.getByTestId('clip'), heard = () => page.getByTestId('heard').textContent();
    const plays = () => clip.evaluate(n => n.readyState > 2 && !n.paused && n.currentTime > 0);
    await until(plays, 'film');
    expect(await clip.evaluate(n => n.currentSrc.split('.').pop())).toBe(engine === 'webkit' ? 'mov' : 'webm');
    // The colours of a film are not exact: a high part is above 100, a low one below 60.
    const [red, green, page_] = (await colours(page)).map(c => c.map(v => v > 100 ? 1 : v < 60 ? 0 : v));
    expect(red).toEqual([1, 0, 0]);
    // Half of the page's blue is in the green. WebKit mixes it as light, so less is left.
    expect(green[0]).toBe(0);
    expect(green[1]).toBe(1);
    expect(page_).toEqual([0, 0, 1]);
    expect(await heard()).toBe('');

    // Other files are chosen anew, and the player says once that none of them plays.
    await page.getByRole('button', {name: 'Swap'}).click();
    await until(async () => await heard() !== '', 'error');
    await page.getByRole('button', {name: 'Swap'}).click();
    await until(plays, 'film after other files');
    expect(await heard()).toBe('src-not-supported;');

    // A page that opens with stored files plays them, not the published ones.
    await page.getByRole('button', {name: 'Swap'}).click();
    await page.reload();
    await until(async () => await heard() === 'src-not-supported;', 'error of the stored files');
    await page.getByRole('button', {name: 'Swap'}).click();
    await until(plays, 'film after the stored files');

    const left = await clip.elementHandle();
    await page.getByRole('button', {name: 'Hide'}).click();
    await until(() => left.evaluate(n => !n.isConnected && n.readyState === 0 && !n.childElementCount), 'released film');
    await page.close();
  }, 60000);

  test(`${engine}: a player tells that no source plays, also when the browser knows it before the script runs`, async () => {
    const page = await (await suiteBrowser(engine)).newPage();
    await page.goto(`http://127.0.0.1:${failing.port}/`);
    await until(async () => await page.getByTestId('heard').textContent() === 'src-not-supported;', 'error');
    await page.close();
  }, 60000);
}
