import { expect, test } from 'bun:test';
import { join } from 'node:path';
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { withDelayedWebModule, withWebModule } from './support/browser.mjs';

test.each(['input', 'change', 'input change'])('a hidden file picker reports %s when the same file is chosen twice', async events => {
  const kinds = events.split(' ');
  await withDelayedWebModule('Files', `export const implementation = () => ({
    pickFiles: files => Array.from(files, f => ({ path: 'picked', name: f.name, type: f.type, size: f.size })),
    saveFile: (path, name) => (window.saved ??= []).push([path, name]),
  });`, `component App:
  state result = ""
  state shown = true
  action toggle:
    shown = !shown
  action pick:
    showPicker("files")
  action receive(kind: string, files: Picked[]):
    match first(files)
      case some(f)
        result = f.name + " " + f.type
        saveFile("files", f.path, kind + " " + f.name)
      case none
  view:
    column:
      button "Attach" press=pick
      button "Toggle picker" press=toggle
      if shown:
        input id="files" aria-label="Files" type="file" multiple=true display="none" ${kinds.map(k => `${k}=receive("${k}")`).join(' ')}
      text result
`, async (page, app) => {
    const html = readFileSync(join(app, 'site/index.html'), 'utf8');
    // A file path lets the browser compare choices. A buffer always fires both events.
    writeFileSync(join(app, 'memo.txt'), 'memo');
    await page.evaluate(() => {
      const show = HTMLInputElement.prototype.showPicker;
      HTMLInputElement.prototype.showPicker = function () {
        window.pickerEvent = window.event?.type;
        return show.call(this);
      };
    });
    async function pick(name) {
      const chooser = page.waitForEvent('filechooser');
      await page.getByRole('button', { name: 'Attach' }).click();
      const files = await chooser;
      expect(await page.evaluate(() => window.pickerEvent)).toBe('click');
      expect(files.isMultiple()).toBe(true);
      expect(await files.element().isVisible()).toBe(false);
      await files.setFiles(join(app, name));
    }
    expect(html.includes('dataTransfer')).toBe(false);
    await pick('app.json');
    const toggle = page.getByRole('button', { name: 'Toggle picker' });
    await toggle.click();
    await page.locator('input[type=file]').waitFor({ state: 'detached' });
    await toggle.click();
    // Neither choice can depend on a timer running between them.
    await page.clock.install({ time: new Date(0) });
    await page.clock.pauseAt(new Date(10000));
    await pick('memo.txt');
    expect(await page.locator('#files').inputValue()).toBe('');
    await pick('memo.txt');
    await page.clock.resume();
    await page.waitForFunction(() => typeof window.loadProvider === 'function');
    await page.evaluate(() => window.loadProvider());
    await page.getByText('memo.txt text/plain').waitFor();
    const choice = kinds.map(kind => ['picked', `${kind} memo.txt`]);
    await page.waitForFunction(n => window.saved?.length === n, 2 * choice.length);
    expect(await page.evaluate(() => window.saved)).toEqual([...choice, ...choice]);
  });
}, 30000);

test('a web module can show a MediaSource and picked files through object URLs', async () => {
  await withWebModule('Preview', `export const implementation = () => ({
      stream() {
        const source = new MediaSource();
        source.addEventListener('sourceopen', () => window.streamOpened = true);
        return URL.createObjectURL(source);
      },
      pickFiles: files => Array.from(files, f => ({ path: URL.createObjectURL(f), name: f.name, type: f.type, size: f.size })),
    });`, `component App:
  resource clip = stream() as shape string
  state photo = ""
  state sound = ""
  action receive(files: Picked[]):
    match first(files)
      case some(file)
        if file.type == "image/svg+xml":
          photo = file.path
        else:
          sound = file.path
      case none
  view:
    column:
      input aria-label="Files" type="file" change=receive
      if photo != "":
        image photo alt="Photo"
      if sound != "":
        video src=sound
        audio src=sound controls=true
      elif current(clip):
        video src=clip
`, async page => {
    await page.waitForFunction(() => window.streamOpened);
    const pick = (name, mimeType, buffer) => page.getByLabel('Files').setInputFiles({ name, mimeType, buffer });
    await pick('photo.svg', 'image/svg+xml', Buffer.from('<svg xmlns="http://www.w3.org/2000/svg" width="20" height="10"/>'));
    await page.waitForFunction(() => document.images[0]?.naturalWidth === 20);
    // One second of mono silence at 8,000 unsigned bytes per second.
    const wave = Buffer.alloc(8044, 128);
    wave.write('RIFF', 0);
    wave.writeUInt32LE(8036, 4);
    wave.write('WAVEfmt ', 8);
    wave.writeUInt32LE(16, 16);
    wave.writeUInt16LE(1, 20);
    wave.writeUInt16LE(1, 22);
    wave.writeUInt32LE(8000, 24);
    wave.writeUInt32LE(8000, 28);
    wave.writeUInt16LE(1, 32);
    wave.writeUInt16LE(8, 34);
    wave.write('data', 36);
    wave.writeUInt32LE(8000, 40);
    await pick('sound.wav', 'audio/wav', wave);
    await page.waitForFunction(() => document.querySelector('video')?.duration === 1 && document.querySelector('audio')?.duration === 1);
    expect(await page.locator('img,video,audio').evaluateAll(nodes => nodes.map(node => new URL(node.src).protocol))).toEqual(['blob:', 'blob:', 'blob:']);
  });
}, 30000);

test('a file drop reaches only the nearest mounted receiver when the picker loads', async () => {
  await withDelayedWebModule('Files', `export function implementation() {
    const files = new Map();
    window.picked = [];
    return {
      pickFiles: list => Array.from(list, f => {
        const path = 'doc:/' + (files.size + 1);
        files.set(path, f);
        window.picked.push(f.name);
        return { path, name: f.name, type: f.type, size: f.size };
      }),
      saveFile: (path, name) => (window.saved ??= []).push([files.get(path).name, files.get(path).size, name]),
    }
  }`, `component App:
  state result = ""
  state shown = true
  action toggle:
    shown = !shown
  action got(zone: string, e: DragEvent):
    let detail = zone + " " + e.files.map(f => f.path).join(",") + " " + e.types.join(",") + " " + e.offsetX.toString() + "," + e.offsetY.toString()
    result = detail + " " + e.clientX.toString() + "," + e.clientY.toString() + (e.shiftKey && !e.ctrlKey && e.altKey && !e.metaKey ? " shift-alt" : "")
    match first(e.files)
      case some(p)
        saveFile("files", p.path, "copy.txt")
      case none
  view:
    column:
      button "Toggle" height=44 press=toggle
      if shown:
        column padding=10 drop=got("outer"):
          column width=200 height=200 testId="zone" drop=got("inner")
      input type="file" aria-label="Upload"
      text result testId="result"
`, async (page, app) => {
    const html = readFileSync(join(app, 'site/index.html'), 'utf8');
    expect(html.includes('target.files')).toBe(false);
    const zone = page.getByTestId('zone');
    const client = await page.context().newCDPSession(page);
    async function drop(names) {
      const box = await zone.boundingBox();
      const x = box.x + 20, y = box.y + 30;
      const files = names.map(name => join(app, name));
      for (const path of files) writeFileSync(path, 'memo');
      for (const type of ['dragEnter', 'dragOver', 'drop']) {
        await client.send('Input.dispatchDragEvent', {
          type, x, y, modifiers: 9, data: { items: [], files, dragOperationsMask: 1 },
        });
      }
      return [x, y];
    }
    await drop(['retired.txt']);
    const toggle = page.getByRole('button', { name: 'Toggle' });
    await toggle.click();
    await zone.waitFor({ state: 'detached' });
    await toggle.click();
    await zone.evaluate(node => {
      for (const type of ['dragover', 'drop']) {
        node.addEventListener(type, e => { window[type] = e.defaultPrevented; }, { once: true });
      }
    });
    const point = await drop(['memo.txt', 'second.txt']);
    expect(await page.evaluate(() => [window.dragover, window.drop])).toEqual([true, true]);
    await page.waitForFunction(() => typeof window.loadProvider === 'function');
    await page.evaluate(() => window.loadProvider());
    await page.waitForFunction(() => window.saved);
    expect(await page.evaluate(() => [window.picked, window.saved])).toEqual([
      ['memo.txt', 'second.txt'], [['memo.txt', 4, 'copy.txt']],
    ]);
    expect(await page.getByTestId('result').textContent()).toBe(`inner doc:/1,doc:/2 Files 20,30 ${point} shift-alt`);
    expect(await zone.evaluate(node => {
      const transfer = new DataTransfer();
      transfer.setData('text/plain', 'a native text edit');
      return ['dragover', 'drop'].map(type =>
        node.dispatchEvent(new DragEvent(type, { bubbles: true, cancelable: true, dataTransfer: transfer })));
    })).toEqual([true, true]);
  });
}, 30000);

test('picked, pasted and dropped files wait for the app and reach only a mounted target', async () => {
  // The app answers each choice when the test says so, and calls an array method on what it is given.
  await withWebModule('Files', `export const implementation = () => ({
    pickFiles: files => new Promise((resolve, reject) => {
      window.answer = refusal => refusal ? reject(Error(refusal))
        : resolve(files.map(f => ({ path: f.name, name: f.name, type: f.type, size: f.size })));
    }),
  });`, `component App:
  state log = ""
  state over = false
  state shown = true
  action toggle:
    shown = !shown
  action enter:
    over = true
  action leave:
    over = false
  action picked(files: Picked[]):
    log = log + "picked " + files.map(f => f.name + "/" + f.type + "/" + f.size.toString()).join(",") + ";"
  action pasted(e: ClipboardEvent):
    log = log + "pasted " + e.files.map(f => f.name + "/" + f.type + "/" + f.size.toString()).join(",") + ";"
  action dropped(e: DragEvent):
    over = false
    log = log + "dropped " + e.files.map(f => f.name + "/" + f.type + "/" + f.size.toString()).join(",") + ";"
  view:
    column:
      button "Toggle" press=toggle
      text log testId="log"
      text (over ? "over" : "idle") testId="over"
      if shown:
        column testId="zone" dragenter=enter dragleave=leave drop=dropped:
          input type="file" multiple=true aria-label="Files" change=picked
          textarea aria-label="Note" paste=pasted
`, async page => {
    const errors = [];
    page.on('pageerror', error => errors.push(error.message));
    const names = ['b.txt', 'a.txt'];
    const transfer = (target, types) => target.evaluate((node, [names, types]) => {
      const data = new DataTransfer();
      for (const name of names) data.items.add(new File(['x'], name, { type: 'text/plain' }));
      for (const type of types) node.dispatchEvent(type === 'paste'
        ? new ClipboardEvent(type, { bubbles: true, cancelable: true, clipboardData: data })
        : new DragEvent(type, { bubbles: true, cancelable: true, dataTransfer: data }));
    }, [names, types]);
    const sources = {
      picked: () => page.getByLabel('Files').setInputFiles(names.map(name => ({ name, mimeType: 'text/plain', buffer: Buffer.from('x') }))),
      pasted: () => transfer(page.getByLabel('Note'), ['paste']),
      dropped: () => transfer(page.getByTestId('zone'), ['dragenter', 'dragover', 'drop']),
    };
    const choose = async source => {
      await page.evaluate(() => { window.answer = null; });
      await sources[source]();
      await page.waitForFunction(() => window.answer);
    };
    // The page runs its continuations of the answer before the next task.
    const answer = refusal => page.evaluate(async refusal => {
      window.answer(refusal);
      await new Promise(resolve => setTimeout(resolve));
    }, refusal);
    const text = id => page.getByTestId(id).textContent();
    let log = '';
    for (const source in sources) {
      await choose(source);
      expect(await text('log')).toBe(log);
      await answer();
      log += `${source} b.txt/text/plain/1,a.txt/text/plain/1;`;
      expect(await text('log')).toBe(log);
    }
    const toggle = page.getByRole('button', { name: 'Toggle' });
    for (const source in sources) {
      await choose(source);
      await toggle.click();
      await page.getByTestId('zone').waitFor({ state: 'detached' });
      await answer();
      await toggle.click();
      await page.getByTestId('zone').waitFor();
      expect(await text('log')).toBe(log);
    }
    expect(errors).toEqual([]);
    await choose('dropped');
    expect(await text('over')).toBe('over');
    await answer('no room');
    expect([await text('over'), await text('log')]).toEqual(['idle', log]);
    expect(errors).toEqual(['no room']);
  });
}, 30000);

// Keeps the path in the folder, as an app's own module does.
const folderModule = `export const implementation = () => ({
  pickFiles: files => Array.from(files, f => ({
    path: f.name, name: f.name, type: f.type, size: f.size, relativePath: f.webkitRelativePath,
  })),
});`;

// Whether the published app has the code that reads a folder.
const readsFolders = app => [...new Bun.Glob('**/*.{html,js,mjs}').scanSync(join(app, 'site'))]
  .some(file => readFileSync(join(app, 'site', file), 'utf8').includes('10000'));

test('a file input offers the kinds that its state names when it opens', async () => {
  await withWebModule('Kinds', folderModule, `component App:
  state kinds = "image/*"
  state log = ""
  action books:
    kinds = ".epub, .mobi"
  action picked(files: Picked[]):
    log = files.map(f => f.name).join(",")
  view:
    column:
      button "Books" press=books
      text log testId="log"
      input type="file" accept=kinds change=picked aria-label="Files"
`, async (page, app) => {
    expect(readsFolders(app)).toBe(false);
    const input = page.getByLabel('Files');
    const offered = async () => {
      const [chooser] = await Promise.all([page.waitForEvent('filechooser'), input.click()]);
      const kinds = await chooser.element().getAttribute('accept');
      await chooser.setFiles([{ name: 'a.epub', mimeType: 'application/epub+zip', buffer: Buffer.from('x') }]);
      return kinds;
    };
    expect(await offered()).toBe('image/*');
    await page.getByRole('button', { name: 'Books' }).click();
    expect(await offered()).toBe('.epub, .mobi');
    await page.waitForFunction(() => document.querySelector('[data-testid=log]')?.textContent === 'a.epub');
  });
}, 30000);

test('a development build names the entries of a computed list that nothing can read', async () => {
  // `file_filter` in kernel/schema/src/control.rs answers the same for each entry of this table.
  const table = JSON.parse(readFileSync(new URL('../../kernel/schema/tests/accept.json', import.meta.url), 'utf8'));
  const refused = ['nonsense', 'image/png?x', 'a=b/c', 'text/*', '.a/b'];
  await withWebModule('Unread', folderModule, `component App:
  state kinds = "${refused.join(', ')}, .EPUB, image/*, application/epub+zip"
  state log = ""
  action picked(files: Picked[]):
    log = files.map(f => f.name).join(",")
  view:
    column:
      text log testId="log"
      input type="file" accept=kinds change=picked aria-label="Files"
`, async page => {
    const warnings = [];
    page.on('console', message => message.type() === 'warning' && warnings.push(message.text()));
    const input = page.getByLabel('Files');
    await input.setInputFiles([{ name: 'a.epub', mimeType: 'application/epub+zip', buffer: Buffer.from('x') }]);
    await page.waitForFunction(() => document.querySelector('[data-testid=log]')?.textContent === 'a.epub');
    const warning = `exact: a file input ignores this in \`accept\`: ${refused.join(', ')}`;
    expect(warnings).toEqual([warning]);
    // The browser sends this when a person closes the picker without a choice.
    await input.evaluate(input => input.dispatchEvent(new Event('cancel', { bubbles: true })));
    expect(warnings).toEqual([warning, warning]);
    warnings.length = 0;
    for (const entry of [...table.read, ...table.ignored]) await input.evaluate((input, entry) => {
      input.accept = entry;
      input.dispatchEvent(new Event('cancel', { bubbles: true }));
    }, entry);
    expect(warnings).toEqual(table.ignored.map(entry => `exact: a file input ignores this in \`accept\`: ${entry}`));
  }, { flags: ['--dev'] });
}, 30000);

test('a folder hands over every file that the input takes, with its path', async () => {
  await withWebModule('Folder', folderModule, `component App:
  state kinds = ""
  state log = ""
  state problem = ""
  state failures = 0
  action pictures:
    kinds = "image/*, image/png?x"
  action picked(files: Picked[]):
    log = files.length.toString() + " " + files.map(f => f.relativePath + "=" + f.name).join(",")
  action count(files: Picked[]):
    log = files.length.toString()
  action failed(message: string):
    let next = failures + 1
    failures = next
    problem = message + " " + next.toString()
  view:
    column:
      button "Pictures" press=pictures
      text log testId="log"
      text problem testId="problem"
      input type="file" webkitdirectory=true accept=kinds change=picked error=failed aria-label="Folder"
      input type="file" webkitdirectory=true input=count change=count error=failed aria-label="Both"
      input type="file" multiple change=count aria-label="Several"
`, async (page, app) => {
    expect(readsFolders(app)).toBe(true);
    const album = join(app, 'photos');
    mkdirSync(join(album, '2026'), { recursive: true });
    const files = [];
    for (let i = 0; i < 30; i++) {
      const path = `${i % 2 ? '2026/' : ''}${String(i).padStart(2, '0')}.${i % 3 ? 'txt' : 'png'}`;
      writeFileSync(join(album, path), 'x');
      files.push(`photos/${path}=${path.split('/').at(-1)}`);
    }
    files.sort();
    const input = page.getByLabel('Folder');
    const choose = async (folder, id, expected) => {
      await input.setInputFiles(folder);
      await page.waitForFunction(([id, expected]) =>
        document.querySelector(`[data-testid=${id}]`)?.textContent === expected, [id, expected]);
    };
    await choose(album, 'log', `30 ${files.join(',')}`);
    await page.getByRole('button', { name: 'Pictures' }).click();
    const pictures = files.filter(file => file.endsWith('.png'));
    await choose(album, 'log', `10 ${pictures.join(',')}`);
    const chooseMany = (label, kinds) => page.getByLabel(label).evaluate((input, kinds) => {
      const files = Array.from({ length: 10001 }, (_, i) => new File([], `${i}.png`, { type: 'image/png' }));
      Object.defineProperty(input, 'files', { configurable: true, value: files });
      for (const kind of kinds) input.dispatchEvent(new Event(kind, { bubbles: true }));
    }, kinds);
    const shows = (id, expected) => page.waitForFunction(([id, expected]) =>
      document.querySelector(`[data-testid=${id}]`)?.textContent === expected, [id, expected]);
    await chooseMany('Folder', ['change']);
    await shows('problem', 'too-many-files 1');
    expect(await page.getByTestId('log').textContent()).toStartWith('10 ');
    // One choice reports once, however many of its events have an action.
    for (const failures of [2, 3]) {
      await chooseMany('Both', ['input', 'change']);
      await shows('problem', `too-many-files ${failures}`);
    }
    // The limit is the folder's.
    await chooseMany('Several', ['change']);
    await shows('log', '10001');
    expect(await page.getByTestId('problem').textContent()).toBe('too-many-files 3');
  });
}, 30000);
