// A design's dial that a slider changes (LLP 1172.020 E3). Each seed changes the
// published page and must fail the check it names.
import { afterAll, beforeAll, expect, test } from 'bun:test';
import { mkdtempSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { inBrowsers as inEngines } from './mode-pins/publications.mjs';

const inBrowsers = run => inEngines(run, []);

const prebuilt = process.env.EXACT_DIAL_PREBUILT;
let directory;
beforeAll(async () => {
  directory = prebuilt ?? mkdtempSync(join(tmpdir(), 'exact-dial-'));
  if (prebuilt) return;
  const cargo = Bun.spawn(['cargo', 'test', '-p', 'exact-static-web', '--test', 'all', 'run_time_dial::', '--', '--ignored'], {
    env: { ...process.env, CARGO_INCREMENTAL: '0', EXACT_DIAL_OUT: directory },
    stdout: 'inherit', stderr: 'inherit',
  });
  expect(await cargo.exited).toBe(0);
}, 600000);
afterAll(() => { if (!prebuilt && directory) rmSync(directory, { recursive: true, force: true }); });

/** Open `site` at the root of an origin of its own, with `seed` over its page. */
async function open(browser, site, run, { seed = html => html, options = {}, held } = {}) {
  const base = join(directory, site);
  const policy = held && Bun.file(join(base, 'sdui-csp.json'));
  const headers = { 'content-type': 'text/html' };
  if (policy && await policy.exists()) headers['content-security-policy'] = (await policy.json()).policies['index.html'];
  const server = Bun.serve({
    hostname: '127.0.0.1', port: 0,
    async fetch(request) {
      const { pathname } = new URL(request.url);
      if (pathname === '/index.js') return new Response(Bun.file(join(directory, 'embed/index.js')));
      if (pathname === '/auth/session') {
        const headers = { 'exact-login': 'first-login-of-ann-0000', 'cache-control': 'no-store' };
        return Response.json({ state: 'signed-in', subject: 'ann', error: '' }, { headers });
      }
      const file = Bun.file(join(base, pathname, 'index.html'));
      if (!await file.exists()) return new Response(null, { status: 404 });
      const html = seed(await file.text(), pathname);
      if (!held?.waits) return new Response(html, { headers });
      // The view, and later the scripts that start the page.
      const starts = scripts(html);
      const body = new ReadableStream({
        async start(stream) {
          stream.enqueue(new TextEncoder().encode(html.slice(0, starts)));
          await held.waits;
          stream.enqueue(new TextEncoder().encode(html.slice(starts)));
          stream.close();
        },
      });
      return new Response(body, { headers });
    },
  });
  const page = await browser.newPage(options);
  const errors = [];
  page.on('pageerror', error => errors.push(error.message));
  try {
    await page.goto(server.url.href);
    await page.waitForFunction(() => document.querySelector('[data-testid]') || document.body.dataset.ready === '');
    const result = await run(page);
    expect(errors).toEqual([]);
    return result;
  } finally {
    await page.context().close();
    server.stop(true);
  }
}

/** Where the scripts begin that follow the view. A page has a short one before it. */
const scripts = html => html.indexOf('<script', html.indexOf('data-testid', html.indexOf('<body')));

/** Replace `from`, which the page must hold, with `to`. */
const swap = (from, to) => html => {
  expect(html).toContain(from);
  return html.replaceAll(from, to);
};

/** Give a slider a value as a drag does, within the page. A turn ends before the input event returns. */
const slide = (page, value, id = 'hue') => page.locator(`[data-testid=${id}]`).evaluate((input, value) => {
  input.value = value;
  input.dispatchEvent(new Event('input', { bubbles: true }));
}, String(value));

const press = (page, id) => page.locator(`[data-testid=${id}]`).click();

const look = page => page.evaluate(() => {
  const read = {};
  for (const node of document.querySelectorAll('[data-testid]')) {
    const { color, backgroundColor: ground } = getComputedStyle(node);
    read[node.dataset.testid] = { color, ground, text: node.value || node.textContent };
  }
  read.page = getComputedStyle(document.body).backgroundColor;
  return read;
});

const inks = { 295: 'oklch(0.25 0.03 295)', 120: 'oklch(0.25 0.03 120)' };
const pages = { 295: 'oklch(0.985 0.005 295)', 120: 'oklch(0.985 0.005 120)' };
const fills = { 295: 'oklch(0.54 0.21 295)', 120: 'oklch(0.54 0.11 120)' };
const FIXED = 'rgb(51, 102, 153)';

async function follows(browser, site, seed) {
  await open(browser, site, async page => {
    for (const hue of [295, 120]) {
      if (hue !== 295) await slide(page, hue);
      const read = await look(page);
      expect(read.page).toBe(pages[hue]);
      expect(read.row.ground).toBe(fills[hue]);
      expect(read.plain).toEqual({ color: inks[hue], ground: FIXED, text: 'Plain' });
      expect(read.hue.text).toBe(String(hue));
      expect(read.text.text).toBe(`Hue ${hue}`);
      // It has the value that `bg.page` has at the default.
      expect(read.literal.ground).toBe(pages[295]);
    }
  }, { seed });
}

test('a slider changes the page, its text and its fills, and no colour with an equal value', async () => {
  await inBrowsers(async browser => {
    for (const site of ['plain-false', 'plain-true']) await follows(browser, site);
    for (const seed of [
      // The tokens are on the root, above the element that has the value.
      swap('document.documentElement.style.setProperty', 'document.body.style.setProperty'),
      // The literal is taken for the token.
      swap('oklch(0.985 0.005 295)', 'oklch(0.985 0.005 var(--exact-dial-hue))'),
    ]) await expect(follows(browser, 'plain-false', seed)).rejects.toThrow('toBe');
  });
}, 120000);

/** The largest difference of a channel from the colour that the design's check computes, at every hue. */
const furthest = (browser, expected, seed) => open(browser, 'forms-false', page => page.evaluate(expected => {
  const slider = document.querySelector('[data-testid=hue]');
  const rows = expected.map((_, i) => document.querySelector(`[data-testid=form-${i}]`));
  const canvas = document.createElement('canvas');
  canvas.width = rows.length;
  canvas.height = 361;
  const ink = canvas.getContext('2d', { colorSpace: 'srgb', willReadFrequently: true });
  for (let hue = 0; hue <= 360; hue++) {
    slider.value = hue;
    slider.dispatchEvent(new Event('input', { bubbles: true }));
    rows.forEach((row, i) => {
      ink.fillStyle = getComputedStyle(row).backgroundColor;
      ink.fillRect(i, hue, 1, 1);
    });
  }
  const pixels = ink.getImageData(0, 0, rows.length, 361).data;
  let most = 0, compared = 0;
  expected.forEach((hues, i) => hues.forEach((want, hue) => {
    if (!want) return;
    compared++;
    want.forEach((channel, c) => { most = Math.max(most, Math.abs(pixels[(hue * rows.length + i) * 4 + c] - channel)); });
  }));
  return { most, compared };
}, expected), { seed });

test('each form has the colour the design was checked with, at every hue', async () => {
  const expected = await Bun.file(join(directory, 'forms.json')).json();
  const inGamut = expected.flat().filter(Boolean).length;
  expect(inGamut).toBeGreaterThan(361 * 4);
  await inBrowsers(async browser => {
    const { most, compared } = await furthest(browser, expected);
    expect(compared).toBe(inGamut);
    expect(most).toBeLessThanOrEqual(1);
    // The peak of the lobe is 5° further.
    expect((await furthest(browser, expected, swap('- 295) * 1deg', '- 300) * 1deg'))).most).toBeGreaterThan(1);
  });
}, 120000);

test('an edit of a formula alone shows at the hue that is open', async () => {
  const { styles, sites, edit_css } = await Bun.file(join(directory, 'edited/edit.json')).json();
  await inBrowsers(browser => open(browser, 'edited', async page => {
    await slide(page, 120);
    expect((await look(page)).page).toBe(pages[120]);
    await page.evaluate(edit => document.body.sessionHost.setTokens(...edit), [styles, sites, undefined, edit_css]);
    const { page: ground, text } = await look(page);
    expect([ground, text.text]).toEqual(['oklch(0.985 0.105 120)', 'Hue 120']);
    await slide(page, 295);
    expect((await look(page)).page).toBe(pages[295]);
  }));
}, 60000);

/** What the document's tree and attributes record while `act` runs. */
const changes = (page, act) => page.evaluate(({ id, value }) => {
  const seen = [];
  const note = list => { for (const r of list) seen.push([r.type, r.target.nodeName, r.attributeName].filter(Boolean).join(' ')); };
  const observer = new MutationObserver(note);
  observer.observe(document, { subtree: true, childList: true, characterData: true, attributes: true });
  const node = document.querySelector(`[data-testid=${id}]`);
  if (value === undefined) node.click();
  else {
    node.value = value;
    node.dispatchEvent(new Event('input', { bubbles: true }));
  }
  note(observer.takeRecords());
  observer.disconnect();
  return seen;
}, act);

test('a step is one write of one style, and a turn that sets no new value writes none', async () => {
  await inBrowsers(async browser => {
    const step = seed => open(browser, 'forms-false', async page => {
      const wrote = [await changes(page, { id: 'hue', value: '120' }), await changes(page, { id: 'hue', value: '121' })];
      // The slider reflects the value it already shows.
      return wrote.map(list => list.filter(change => !change.startsWith('attributes INPUT')));
    }, { seed });
    const one = ['attributes HTML style'];
    expect(await step()).toEqual([one, one]);
    for (const write of ["document.body.classList.toggle('dial');", "for(const n of document.querySelectorAll('[data-testid^=form]'))n.style.opacity=v;"]) {
      const [first] = await step(swap('function writeDials(){', `function writeDials(){const v=Math.random();${write}`));
      expect(first).not.toEqual(one);
    }

    const refused = seed => open(browser, 'parts-false', async page => {
      const writes = {};
      await slide(page, 120);
      // `broken` sets 10 and then fails. `nothing` sets a value that is not a number.
      for (const id of ['broken', 'nothing']) writes[id] = await changes(page, { id });
      const { page: ground, text } = await look(page);
      return { writes, ground, text: text.text };
    }, { seed });
    const kept = { writes: { broken: [], nothing: [] }, ground: pages[120], text: 'Hue 120! 120' };
    expect(await refused()).toEqual(kept);
    // The page writes before the turn is accepted.
    const early = await refused(swap('applyWrite(i,v);d0', '{applyWrite(i,v);writeDials();}d0'));
    expect(early.writes.broken.length).toBeGreaterThan(0);
  });
}, 120000);

test('a value is kept on a step of the range, and a child, a function and an initial state read it', async () => {
  await inBrowsers(browser => open(browser, 'parts-false', async page => {
    expect((await look(page)).opened.text).toBe('296');
    // The action adds 0.4 to what the slider gives.
    for (const [value, want] of [[999, 360], [-50, 0], [40, 40], [40.1, 41]]) {
      await slide(page, value);
      const read = await look(page);
      expect(read.text.text).toBe(`Hue ${want}! ${want}`);
      expect(read['swatch-30'].text).toBe(`30 ${want}`);
    }
    await press(page, 'swatch-200');
    expect((await look(page)).page).toBe('oklch(0.985 0.005 200)');
  }));
}, 60000);

test('a mode, a scheme and a pinned subtree each show their own side of the formula', async () => {
  await inBrowsers(async browser => {
    for (const site of ['modes-false', 'modes-true']) for (const colorScheme of ['light', 'dark']) await open(browser, site, async page => {
      const calm = { light: 'oklch(0.54 0.1 200)', dark: 'oklch(0.8 0.1 200)' };
      const vivid = { light: 'oklch(0.6 0.2 200)', dark: 'oklch(0.7 0.2 260)' };
      await slide(page, 200);
      const grounds = async () => {
        const read = await look(page);
        return [read.row.ground, read['dark-row'].ground, read['pin-row'].ground];
      };
      expect(await grounds()).toEqual([calm[colorScheme], calm.dark, vivid[colorScheme]]);
      await press(page, 'vivid');
      expect(await grounds()).toEqual([vivid[colorScheme], vivid.dark, vivid[colorScheme]]);
      // The other dial has half steps, and moves only its own colours.
      await slide(page, 10.5, 'warm');
      expect(await grounds()).toEqual([vivid[colorScheme], vivid.dark, vivid[colorScheme]]);
      const read = await look(page);
      const ink = { light: 'rgb(17, 34, 51)', dark: 'oklch(0.8 0.1 10.5)' };
      expect([read.text.color, read['dark-text'].color]).toEqual([ink[colorScheme], ink.dark]);
    }, { options: { colorScheme } });
  });
}, 120000);

test('a page past its content, a page where nothing reads the dial, and the next route follow', async () => {
  const pixel = async page => {
    const { width, height } = page.viewportSize();
    const shot = await page.screenshot({ clip: { x: width - 4, y: height - 4, width: 1, height: 1 } });
    return page.evaluate(async data => {
      const canvas = new OffscreenCanvas(1, 1).getContext('2d');
      canvas.drawImage(await createImageBitmap(await (await fetch(`data:image/png;base64,${data}`)).blob()), 0, 0);
      return [...canvas.getImageData(0, 0, 1, 1).data];
    }, shot.toString('base64'));
  };
  await inBrowsers(async browser => {
    for (const site of ['silent-false', 'silent-true']) await open(browser, site, async page => {
      const before = await pixel(page);
      await press(page, 'green');
      const read = await look(page);
      expect([read.page, read.row.ground]).toEqual([pages[120], fills[120]]);
      expect(await pixel(page)).not.toEqual(before);
    });
    for (const site of ['routed-false', 'routed-true']) await open(browser, site, async page => {
      await slide(page, 120);
      await press(page, 'about');
      const read = await look(page);
      expect([read.page, read.row.ground, read.text.color]).toEqual([pages[120], fills[120], inks[120]]);
    });
  });
}, 120000);

test('a turn that the browser refuses at its history entry writes no value, nor does the field it leaves', async () => {
  await inBrowsers(async browser => {
    for (const site of ['departing-false', 'departing-true']) for (const refuse of [true, false]) await open(browser, site, async page => {
      const leave = id => page.evaluate(({ id, refuse }) => {
        const written = [], set = CSSStyleDeclaration.prototype.setProperty, push = history.pushState;
        CSSStyleDeclaration.prototype.setProperty = function (name, value) {
          if (name.startsWith('--exact-dial-')) written.push(value);
          return set.call(this, name, value);
        };
        if (refuse) history.pushState = () => { throw new DOMException('Refused', 'SecurityError'); };
        document.querySelector(`[data-testid=${id}]`).click();
        CSSStyleDeclaration.prototype.setProperty = set;
        history.pushState = push;
        return { written, path: location.pathname, text: document.querySelector('[data-testid=text]').textContent };
      }, { id, refuse });
      if (refuse) expect(await leave('green')).toEqual({ written: [], path: '/', text: 'Hue 295' });
      // The field's blur sets 30.
      await page.locator('[data-testid=name]').focus();
      expect(await leave('about')).toEqual(refuse
        ? { written: [], path: '/', text: 'Hue 295' }
        : { written: [30], path: '/about', text: 'Hue 30' });
    });
  });
}, 60000);

/** The light and the dark accent of the design at a hue. */
const accents = { 295: 'oklch(0.565 0.15 295)', 120: 'oklch(0.565 0.15 120)' };
const dark = { 295: 'oklch(0.8 0.15 295)', 120: 'oklch(0.8 0.15 120)' };

const tints = page => page.evaluate(() => {
  const style = id => getComputedStyle(document.querySelector(`[data-testid=${id}]`));
  const read = Object.fromEntries(['box', 'switch', 'level', 'own', 'dark', 'auto', 'alias'].map(id => [id, style(id).accentColor]));
  for (const id of ['done', 'ink', 'own-fill']) read[id] = style(id).backgroundColor;
  return { ...read, link: style('link').color };
});

/** Every control and colour that takes the accent, at `hue`, in a `light` or a dark window. */
const tinted = (hue, scheme) => {
  const accent = (scheme === 'dark' ? dark : accents)[hue];
  const taken = Object.fromEntries(['box', 'switch', 'level', 'done', 'ink', 'link', 'alias'].map(id => [id, accent]));
  return { ...taken, auto: 'auto', own: 'rgb(204, 68, 17)', 'own-fill': 'rgb(204, 68, 17)', dark: dark[hue] };
};

/** The pixels of the checkbox that have a green hue, which the accent has only after the drag. */
const green = async page => {
  const shot = await page.locator('[data-testid=box]').screenshot();
  return page.evaluate(async data => {
    const image = await createImageBitmap(await (await fetch(`data:image/png;base64,${data}`)).blob());
    const canvas = new OffscreenCanvas(image.width, image.height).getContext('2d');
    canvas.drawImage(image, 0, 0);
    const pixels = canvas.getImageData(0, 0, image.width, image.height).data;
    let count = 0;
    for (let i = 0; i < pixels.length; i += 4) if (pixels[i + 1] > pixels[i] + 20 && pixels[i + 1] > pixels[i + 2] + 20) count++;
    return count;
  }, shot.toString('base64'));
};

test('the accent of controls, links and fills follows the slider, and is there in the first frame', async () => {
  const shows = async (page, hue, scheme) => expect(await tints(page)).toEqual(tinted(hue, scheme));
  // Its channels are far above the range for white, and far below it for black.
  const ink = page => page.evaluate(() => {
    const { color } = getComputedStyle(document.querySelector('[data-testid=ink]'));
    return /^color\(xyz\S* -/.test(color) ? 'black' : 'white';
  });
  await inBrowsers(async browser => {
    const follow = (site, colorScheme, seed) => open(browser, site, async page => {
      await shows(page, 295, colorScheme);
      expect(await green(page)).toBe(0);
      await slide(page, 120);
      await shows(page, 120, colorScheme);
      expect(await green(page)).toBeGreaterThan(20);
      // The light accent is lighter at 100 than where the two inks have one contrast, and darker at 270.
      for (const [hue, light] of [[100, 'black'], [270, 'white']]) {
        await slide(page, hue);
        expect(await ink(page)).toBe(colorScheme === 'dark' ? 'black' : light);
      }
    }, { options: { colorScheme }, seed });
    for (const site of ['accent-false', 'accent-true']) for (const scheme of ['light', 'dark']) await follow(site, scheme);
    // The accent of the design's default hue.
    const fixed = html => html.replace(/(--exact-accent:[^;]*;)/g, rule => rule.replaceAll('var(--exact-dial-hue)', '295'));
    await expect(follow('accent-false', 'light', fixed)).rejects.toThrow('toEqual');

    // Only the head's script runs, so the page has what its first frame has.
    const first = seed => open(browser, 'accent-false', async page => {
      await page.evaluate(([key, text]) => localStorage.setItem(key, text), [KEY, '120']);
      await page.reload();
      await shows(page, 120, 'light');
    }, { seed: html => seed(html.slice(0, scripts(html))) });
    await first(html => html);
    await expect(first(fixed)).rejects.toThrow('toEqual');
  });
}, 240000);

test('two copies of an app on one page each keep a value', async () => {
  await inBrowsers(async browser => {
    for (const site of ['fragments', 'shadow', 'light']) await open(browser, site, async page => {
      const copies = () => page.evaluate(() => ['left', 'right'].map(id => {
        const host = document.getElementById(id);
        const row = (host.shadowRoot ?? host).querySelector('[data-testid=row]');
        const { accentColor } = getComputedStyle((host.shadowRoot ?? host).querySelector('[data-testid=box]'));
        return [row.textContent, getComputedStyle(row).backgroundColor, accentColor];
      }));
      const start = ['Hue 295', fills[295], accents[295]];
      expect(await copies()).toEqual([start, start]);
      for (const [side, hue] of [['left', 120], ['right', 30]]) {
        await page.locator(`#${side} [data-testid=hue]`).evaluate((input, hue) => {
          input.value = hue;
          input.dispatchEvent(new Event('input', { bubbles: true }));
        }, String(hue));
      }
      expect(await copies()).toEqual([['Hue 120', fills[120], accents[120]], ['Hue 30', 'oklch(0.54 0.11 30)', 'oklch(0.565 0.15 30)']]);
      expect(await page.evaluate(() => document.documentElement.getAttribute('style'))).toBeNull();
    });
  });
}, 60000);

const KEY = 'exact:persist:v1:dev.exact.dial:#dial.hue';
const saved = page => page.evaluate(key => localStorage.getItem(key), KEY);

/** Record each write of a dial's property and of the storage, from the start of the next document. */
const record = context => context.addInitScript(() => {
  globalThis.writes = { dial: [], storage: [] };
  const property = CSSStyleDeclaration.prototype.setProperty, item = Storage.prototype.setItem;
  CSSStyleDeclaration.prototype.setProperty = function (name, value) {
    if (name.startsWith('--exact-dial-')) writes.dial.push(+value);
    return property.call(this, name, value);
  };
  Storage.prototype.setItem = function (key, value) {
    writes.storage.push(value);
    return item.call(this, key, value);
  };
});

/**
 * Visit `path` with `text` in the storage. `painted` is the row's colour once the browser has drawn a
 * frame, before the page's own scripts arrive, and `started` its colour once they have run.
 */
async function reopen(browser, site, path, text, { seed } = {}) {
  const held = {};
  return open(browser, site, async page => {
    const said = [];
    page.on('console', message => { if (message.text().includes(KEY)) said.push(message.text()); });
    await page.evaluate(([key, text]) => localStorage.setItem(key, text), [KEY, text]);
    await record(page.context());
    const release = Promise.withResolvers();
    held.waits = release.promise;
    const ground = () => getComputedStyle(document.querySelector('[data-testid=row]')).backgroundColor;
    let painted;
    try {
      await page.goto(new URL(path, page.url()).href, { waitUntil: 'commit' });
      await page.waitForFunction(() => performance.getEntriesByName('first-contentful-paint').length, null, { timeout: 8000 });
      painted = await page.evaluate(ground);
    } finally {
      release.resolve();
    }
    await page.waitForFunction(() => document.readyState === 'complete');
    const { text: shown, hue } = await look(page);
    return { painted, started: await page.evaluate(ground), text: shown.text, slider: hue?.text, writes: await page.evaluate(() => writes), said };
  }, { seed, held });
}

const PAGES = [
  ['kept-false', '/'],
  ['kept-true', '/'],
  // It has no slider.
  ['kept-routed-false', '/about'],
  // Nothing in the app sets the dial.
  ['kept-unset-false', '/'],
  // A server rendered it for the request.
  ['kept-request-false', '/products/7'],
  ['kept-policy-false', '/'],
];

test('the first frame has the hue that was picked, on every page', async () => {
  const head = /<script>(?:(?!<\/script>)[^])*?#dial\.hue(?:(?!<\/script>)[^])*?<\/script>(?=(?:(?!<body)[^])*<body)/;
  const without = html => {
    expect(html).toMatch(head);
    return html.replace(head, '');
  };
  await inBrowsers(async browser => {
    const opens = async (site, path, seed) => {
      const { painted, started, writes, said, text, slider } = await reopen(browser, site, path, '120', { seed });
      expect(painted).toBe(fills[120]);
      expect(started).toBe(fills[120]);
      // The head writes the value, and the page that starts finds it there.
      expect(writes).toEqual({ dial: [120], storage: [] });
      expect(said).toEqual([]);
      if (slider) expect([text, slider]).toEqual(['Hue 120', '120']);
    };
    for (const [site, path] of PAGES) await opens(site, path);
    await expect(opens('kept-false', '/', without)).rejects.toThrow('toBe');
    const late = html => without(html).replace('</body>', () => `${html.match(head)[0]}</body>`);
    await expect(opens('kept-false', '/', late)).rejects.toThrow('toBe');
    // Only the document of the slider's route has the script.
    const some = (html, path) => path === '/' ? html : without(html);
    await expect(opens('kept-routed-false', '/about', some)).rejects.toThrow('toBe');
    // The policy names the script by its hash.
    await expect(opens('kept-policy-false', '/', swap('What was saved is not', 'What was kept is not'))).rejects.toThrow('toBe');
  });
}, 240000);

test('a saved value is shown on a step of the range, or not at all', async () => {
  await inBrowsers(async browser => {
    const shows = async (text, hue, seed) => {
      const { painted, text: shown, slider, writes, said } = await reopen(browser, 'kept-false', '/', text, { seed });
      const bright = 0.11 + 0.1 * Math.max(0, Math.cos((hue - 295) * Math.PI / 180)) ** 3;
      const [, l, c, h] = painted.match(/^oklch\((\S+) (\S+) (\S+)\)$/).map(Number);
      expect([l, h % 360]).toEqual([0.54, hue % 360]);
      expect(c).toBeCloseTo(bright, 4);
      expect([shown, slider]).toEqual([`Hue ${hue}`, String(hue)]);
      expect(writes.storage).toEqual([]);
      return { dial: writes.dial, said };
    };
    for (const [text, hue] of [['999', 360], ['-5', 0], ['120.4', 120], ['120.5', 121]]) {
      expect(await shows(text, hue)).toEqual({ dial: [hue], said: [] });
    }
    for (const text of ['"mauve"', 'mauve', '[120]']) {
      const { dial, said } = await shows(text, 295);
      expect(dial).toEqual([]);
      // The head and the page each say so, and neither shows the value.
      expect(said.length).toBe(2);
      for (const line of said) expect(line).not.toMatch(/mauve|\[120/);
    }
    await expect(shows('999', 360, swap('shown(saved)', 'saved'))).rejects.toThrow('toEqual');
  });
}, 240000);

test('a page without storage shows the default and works', async () => {
  await inBrowsers(browser => open(browser, 'kept-false', async page => {
    await page.addInitScript(() => Object.defineProperty(globalThis, 'localStorage', {
      get() { throw new DOMException('Denied', 'SecurityError'); },
    }));
    await page.reload();
    expect((await look(page)).row.ground).toBe(fills[295]);
    await slide(page, 120);
    const { row, text } = await look(page);
    expect([row.ground, text.text]).toEqual([fills[120], 'Hue 120']);
  }));
}, 60000);

test('a change in one tab reaches the colours, the slider and the text of another', async () => {
  await inBrowsers(browser => open(browser, 'kept-false', async page => {
    await record(page.context());
    const other = await page.context().newPage();
    await other.goto(page.url());
    await slide(page, 120);
    expect(await saved(page)).toBe('120');
    await other.waitForFunction(() => document.querySelector('[data-testid=text]').textContent === 'Hue 120');
    const { row, hue, page: ground } = await look(other);
    expect([row.ground, hue.text, ground]).toEqual([fills[120], '120', pages[120]]);
    expect(await other.evaluate(() => writes)).toEqual({ dial: [120], storage: [] });
  }));
}, 60000);

test('a page with sign-in shows the hue of the account once the account is confirmed', async () => {
  await inBrowsers(browser => open(browser, 'kept-account-false', async page => {
    const keys = () => page.evaluate(() => Object.keys(localStorage).filter(key => key.endsWith('#dial.hue')));
    // The page saves nothing before it knows the account.
    await page.waitForFunction(() => {
      const input = document.querySelector('[data-testid=hue]');
      input.value = 120;
      input.dispatchEvent(new Event('input', { bubbles: true }));
      return Object.keys(localStorage).some(key => key.endsWith('#dial.hue'));
    });
    expect((await keys()).includes(KEY)).toBe(false);
    await page.reload();
    await page.waitForFunction(() => document.querySelector('[data-testid=text]').textContent === 'Hue 120');
    const { row, hue } = await look(page);
    expect([row.ground, hue.text]).toEqual([fills[120], '120']);
  }));
}, 60000);

test('a refused turn saves nothing', async () => {
  await inBrowsers(browser => open(browser, 'kept-parts-false', async page => {
    await slide(page, 119.6);
    expect(await saved(page)).toBe('120');
    // `broken` sets 10 and then fails. `nothing` sets a value that is not a number.
    for (const id of ['broken', 'nothing']) {
      await press(page, id);
      expect(await saved(page)).toBe('120');
    }
    await press(page, 'swatch-30');
    expect(await saved(page)).toBe('30');
  }));
}, 60000);
