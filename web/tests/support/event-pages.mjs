// Published pages for the event tests, with the drags and the clipboard that drive them.
import {expect} from 'bun:test';
import {mkdirSync,mkdtempSync,readFileSync,rmSync,writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {basename,dirname,join} from 'node:path';
import {suiteBrowser} from '../../../tools/browser/launch.mjs';
import {webPublisher} from './browser.mjs';

/** The browser that opens the pages. */
export const engine=process.env.EXACT_EVENTS_BROWSER??'chromium';

/** Puts `to` in place of the only `from` in `source`. */
export function replaceOnce(source,from,to){
  if(source.split(from).length!==2)throw Error(`event seed needs exactly one ${JSON.stringify(from)} hook`);
  return source.replace(from,to);
}

/** Publishes the app for release and for development, and checks the page of each.
 * In Chromium the check must refuse the release page with each seeded fault.
 * `host` is a page that embeds the release build. */
export async function published(contract, check, implementation, seeds = [], {module = 'modules/web/index.mjs', init, grants = [], host} = {}) {
  const app = mkdtempSync(join(tmpdir(), 'exact-field-events-'));
  let owned;
  try {
    const manifest = {app: {id: 'dev.example.events', name: 'Events'}, grants,
      web_live_markdown: true, web_styled_markdown: true};
    if (implementation) {
      mkdirSync(dirname(join(app, module)), {recursive: true});
      writeFileSync(join(app, module), implementation);
      manifest.modules = ['app-sources'];
    }
    writeFileSync(join(app, 'app.json'), JSON.stringify(manifest));
    writeFileSync(join(app, 'app.contract'), contract);
    writeFileSync(join(app, 'a.pdf'), 'x');
    owned = await suiteBrowser(engine);
    const sites = await Promise.all((host ? [['--embed']] : [[], ['--dev']]).map(async flags => {
      const site = join(app, `site${flags}`);
      const build = Bun.spawn([webPublisher(process.env.EXACT_BIN), '--static-web', 'build', app, '--out', site, ...flags],
        {stdout: 'pipe', stderr: 'pipe'});
      const output = await new Response(build.stdout).text() + await new Response(build.stderr).text();
      expect(await build.exited, output).toBe(0);
      return site;
    }));
    // The pages share one clipboard, so they take turns.
    const entry = host ? '/index.js' : '/index.html';
    const visit = async (site, seed) => {
      const context = await owned.newContext(
        engine === 'chromium' ? {permissions: ['clipboard-read', 'clipboard-write']} : {});
      const page = await context.newPage(), errors = [];
      page.setDefaultTimeout(seed ? 500 : 5000);
      page.on('pageerror', error => errors.push(String(error)));
      if (init) await page.addInitScript(init);
      await page.route('https://app.test/**', route => {
        const {pathname} = new URL(route.request().url());
        if (host && pathname === '/') return route.fulfill({contentType: 'text/html', body: host});
        const name = pathname === '/' ? '/index.html' : pathname, path = join(site, name);
        if (!seed || name !== entry) return route.fulfill({path});
        const contentType = host ? 'text/javascript' : 'text/html';
        return route.fulfill({contentType, body: replaceOnce(readFileSync(path, 'utf8'), ...seed)});
      });
      try {
        await page.goto('https://app.test/');
        await check(page, app, errors);
        expect(errors).toEqual([]);
      } finally { await context.close(); }
    };
    for (const site of sites) await visit(site);
    for (const seed of engine === 'chromium' ? seeds : []) {
      expect(readFileSync(join(sites[0], entry), 'utf8').split(seed[0]), seed[0]).toHaveLength(2);
      expect(await visit(sites[0], seed).then(() => 'accepted', () => 'refused'), seed[0]).toBe('refused');
    }
  } finally {
    await owned?.close();
    rmSync(app, {recursive: true, force: true});
  }
}

/** In Firefox and WebKit, a page can start a real drag of its own element, but not of a file from the system.
 * Each trusted event of that drag then offers what `window.offered` holds: its files can only be read at the drop. */
export const offersFiles = engine === 'chromium' ? undefined : `
  for (const type of ['dragenter', 'dragover', 'dragleave', 'drop']) addEventListener(type, ({dataTransfer}) => {
    if (!window.offered) return;
    const made = new DataTransfer();
    for (const [name, type] of offered.files) made.items.add(new File(['x'], name, {type}));
    for (const [type, text] of offered.texts) made.setData(type, text);
    Object.defineProperties(dataTransfer, {types: {value: made.types}, items: {value: made.items},
      files: {value: type === 'drop' ? made.files : new DataTransfer().files}, getData: {value: type => made.getData(type)}});
  }, true);
  // What a page does not cancel, the browser does itself: it opens the file.
  for (const type of ['dragover', 'drop']) addEventListener(type, event => setTimeout(() => {
    window.opensFile = !event.defaultPrevented;
  }), true);`;

/** Drags files or text over `page`, whose app is in `frame`. A step is `dragEnter`, `dragOver` or `drop`. */
export async function dragInput(page, frame = page) {
  if (engine === 'chromium') {
    const client = await page.context().newCDPSession(page);
    return (type, x, y, {files = [], texts = []}) => client.send('Input.dispatchDragEvent', {type, x, y, data: {
      dragOperationsMask: 1, files, items: texts.map(([mimeType, data]) => ({mimeType, data}))}});
  }
  return async (type, x, y, {files = [], texts = []}) => {
    await frame.evaluate(offered => { window.offered = offered; },
      {files: files.map(file => [basename(file), Bun.file(file).type.split(';')[0]]), texts});
    if (type === 'dragEnter') {
      const {width, height} = page.viewportSize();
      await page.mouse.move(width - 20, height - 20);
      // The last drag can have ended without a drop.
      await page.mouse.up();
      await page.evaluate(() => {
        const source = document.createElement('div');
        source.draggable = true;
        source.style.cssText = 'position:fixed;right:0;bottom:0;width:40px;height:40px';
        source.ondragstart = event => {
          event.dataTransfer.effectAllowed = 'copy';
          event.dataTransfer.setData('text/plain', 'dragged');
        };
        source.ondragend = () => source.remove();
        document.documentElement.append(source);
      });
      await page.mouse.down();
      // The drag starts in the document of its element, before it enters a frame.
      await page.mouse.move(width - 10, height - 10);
    }
    await page.mouse.move(x, y);
    if (type !== 'drop') return;
    await page.mouse.up();
    if (await frame.evaluate(() => new Promise(done => setTimeout(() => done(window.opensFile))))) {
      throw Error('the browser opens what was dropped');
    }
  };
}

/** A plain page beside `page` reads and fills the clipboard with the keyboard, which every engine allows. */
export async function clipboardOf(page) {
  const plain = await page.context().newPage(), area = plain.locator('textarea');
  await plain.setContent('<textarea></textarea>');
  const press = async (text, key) => {
    await plain.bringToFront();
    await area.fill(text);
    await area.selectText();
    await plain.keyboard.press(`ControlOrMeta+${key}`);
    const value = await area.inputValue();
    await page.bringToFront();
    return value;
  };
  return {clipboard: () => press('nothing', 'v'), put: text => press(text, 'c')};
}
