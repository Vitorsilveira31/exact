import {expect, test} from 'bun:test';
import {mkdtempSync, readFileSync, rmSync, writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {resolve} from 'node:path';
import {suiteBrowser} from '../../tools/browser/launch.mjs';
import {webPublisher} from './support/browser.mjs';

const root = resolve(import.meta.dir, '../..');
const fixture = name => readFileSync(resolve(import.meta.dir, 'fixtures/viewport', name + '.contract'), 'utf8');

async function publications(source, manifest, run, files = {}) {
  const app = mkdtempSync(resolve(tmpdir(), 'exact-viewport-'));
  let site, browser, server;
  try {
    writeFileSync(resolve(app, 'app.contract'), source);
    for (const [name, text] of Object.entries(files)) writeFileSync(resolve(app, name), text);
    writeFileSync(resolve(app, 'app.json'), JSON.stringify({name:'Viewport', app:{id:'dev.exact.viewport',name:'Viewport'}, ...manifest}));
    server = Bun.serve({hostname:'127.0.0.1', port:0, fetch(request) {
      const path = new URL(request.url).pathname;
      return new Response(Bun.file(resolve(site, path === '/' ? 'index.html' : path.slice(1))));
    }});
    browser = await suiteBrowser();
    for (const development of [false, true]) {
      site = resolve(app, development ? 'development' : 'release');
      const p = Bun.spawnSync([webPublisher(process.env.EXACT_BIN), '--static-web', 'build', app,
        '--out', site, ...(development ? ['--dev'] : [])], {cwd:root});
      expect(p.exitCode, p.stdout.toString()+p.stderr.toString()).toBe(0);
      const page = await browser.newPage({reducedMotion:'no-preference'});
      try { await run(page, server.url.href, site, development); } finally { await page.close(); }
    }
  } finally { await browser?.close(); server?.stop(true); rmSync(app,{recursive:true,force:true}); }
}

test('a derive refuses a comparison when a saved zero makes its slot infinite on reload', async () => {
  const source = `type Device = { width: number }
component App:
  resource device = exactViewport() as shape Device
  state denom = 1 persist
  state rate = 10 / denom
  state compared = false
  state high = false
  derive reading = rate
  action decrement:
    denom = denom - 1
  action compare:
    compared = true
    high = reading > 100
  view:
    column:
      text \`\${device.width} / \${denom}\`
      text (compared ? (high ? "High" : "Low") : "Unchecked") testId="result"
      button "Decrement" press=decrement
      button "Compare" press=compare
`;
  await publications(source, {}, async (page, url) => {
    const compare = page.getByRole('button', {name:'Compare'});
    const result = page.getByTestId('result');
    const zero = page.getByText(`${page.viewportSize().width} / 0`, {exact:true});
    await page.goto(url);
    await compare.click();
    expect(await result.textContent()).toBe('Low');
    await page.getByRole('button', {name:'Decrement'}).click();
    await zero.waitFor();
    await page.reload();
    await zero.waitFor();
    await compare.click();
    expect(await result.textContent()).toBe('Unchecked');
  });
}, 30000);

test('a routed TypeScript read follows a viewport declared after it', async () => {
  const appTs = 'export async function label(width: number, url: string) { return url + " at " + width }';
  await publications(fixture('routed-source'), {}, async (page, url) => {
    const link = name => page.getByRole('link', {name, exact:true});
    page.setDefaultTimeout(10000);
    await page.setViewportSize({width:600, height:480});
    await page.goto(url);
    await link('/ at 600').waitFor();
    await page.setViewportSize({width:720, height:480});
    await link('/ at 720').click();
    await link('/detail at 720').waitFor();
  }, {'app.ts': appTs});
}, 30000);

test('a resize keeps the final scroll before removing a pane and a virtualized list', async () => {
  await publications(`type Window = { width: number }
component App:
  resource viewport = exactViewport() as shape Window
  state offset = 0
  state first = ""
  state reports = 0
  action moved(x: number, y: number):
    offset = y
    reports = reports + 1
  action listed(x: number, y: number, e: ScrollEvent):
    first = \`\${e.firstVisibleKey ?? "-"} at \${e.firstVisibleOffset}\`
    reports = reports + 1
  view:
    column:
      if viewport.width >= 640:
        scroll id="pane" height=100 scrollTop=offset scroll=moved:
          box height=500 flex-shrink=0
        list id="items" virtualized=true listStyle="none" height=100 scroll=listed:
          for i in range(32) key=i:
            row height=20:
              text i.toString()
      else:
        text \`\${first} (\${reports})\` id="narrow"
`, {}, async (page, url) => {
    const wide = {width:800, height:600};
    await page.setViewportSize(wide);
    await page.goto(url);
    await page.locator('#items [aria-posinset="1"]').waitFor();
    const resize = async (target, y) => {
      await page.locator(target).evaluate((node, y) => {
        addEventListener('resize', () => node.scrollTop = y, {once:true});
      }, y);
      await page.setViewportSize({width:480, height:600});
      const report = await page.locator('#narrow').textContent();
      await page.setViewportSize(wide);
      return report;
    };
    // A move under 35% of the list height waits for the next band update.
    expect(await resize('#items', 25)).toBe('1 at 5 (1)');
    expect(await resize('#pane', 75)).toBe('1 at 5 (2)');
    expect(await page.locator('#pane').evaluate(node => node.scrollTop)).toBe(75);
  });
}, 30000);

test('world and platform observations stay mounted alongside a declared fetch', async () => {
  await publications(fixture('world'), {worlds:{world:'exact-game-vector-swarm'}}, async (page, url) => {
    const requests = [];
    await page.route('https://viewport.example/**', route => {
      requests.push(route.request().url());
      return route.fulfill({json:'ready'});
    });
    await page.addInitScript(() => {
      globalThis.mounts = [];
      globalThis.exact = {gpu:{
        surface: (id, name) => mounts.push([id,name]), destroy: id => mounts.push(['destroy',id]),
      }};
    });
    await page.goto(url);
    await page.waitForFunction(() => document.querySelector('[data-testid=reply]')?.textContent === 'ready' && mounts.length === 1);
    const original = await page.evaluate(() => [...mounts]);
    expect(original[0][1]).toBe('world');
    await page.evaluate(() => exact.surfaceRecord('world', '{"time":23}'));
    expect(await page.getByTestId('hud').textContent()).toBe('23');
    await page.emulateMedia({reducedMotion:'reduce'});
    await page.waitForFunction(() => getComputedStyle(document.querySelector('[data-testid=card]')).transitionDuration === '0s');
    await page.emulateMedia({reducedMotion:'no-preference'});
    await page.waitForFunction(() => getComputedStyle(document.querySelector('[data-testid=card]')).transitionDuration === '0.11s');
    expect(await page.evaluate(() => mounts)).toEqual(original);
    expect(requests).toEqual(['https://viewport.example/label']);
  });
}, 30000);

test('a new smooth scroller starts at its declared offsets, and later offsets slide together', async () => {
  await publications(fixture('smooth-offset'), {}, async (page, url) => {
    page.setDefaultTimeout(5000);
    await page.goto(url);
    const press = id => page.evaluate(async id => {
      document.querySelector(`[data-testid="${id}"]`).click();
      await Promise.resolve();
      const {scrollLeft, scrollTop} = document.querySelector('[data-testid="pager"]');
      return [scrollLeft, scrollTop];
    }, id);
    const before = await page.getByTestId('pager').elementHandle();
    expect(await press('grow')).toEqual([400, 300]);
    expect(await before.evaluate(node => node.isConnected)).toBe(false);
    const [left, top] = await press('move');
    expect(left).toBeLessThan(500);
    expect(top).toBeLessThan(350);
    await page.waitForFunction(() => {
      const {scrollLeft, scrollTop} = document.querySelector('[data-testid="pager"]');
      return scrollLeft === 500 && scrollTop === 350;
    });
  });
}, 30000);

test('both scope retirement paths release the removed row’s nested viewport cache', async () => {
  for (const labels of [0, 44]) {
    // This page selects fast cleanup in release with local state and at least 48 nodes.
    const source = fixture('keyed-motion') + '      text "x"\n'.repeat(labels);
    await publications(source, {}, async (page, url, site, development) => {
      const file = resolve(site, 'index.html');
      const html = readFileSync(file, 'utf8');
      expect(html.includes('function scopeRetire(old,next){if(!old)')).toBe(labels === 44 && !development);
      const mark = 'const viewportRegions=new Map(),viewportJournals=[];';
      expect(html.split(mark).length).toBe(2);
      writeFileSync(file, html.replace(mark, mark+'globalThis.liveRegions=()=>[...viewportRegions.keys()].sort();'));
      await page.goto(url);
      const select = name => page.getByRole('button',{name,exact:true}).click();
      const keys = () => page.evaluate(() => liveRegions());
      await select('a');
      expect(await page.getByTestId('selected').textContent()).toBe('a');
      const before = await keys();
      expect(before.length).toBe(3);
      await page.emulateMedia({reducedMotion:'reduce'});
      await page.waitForFunction(() => getComputedStyle([...document.querySelectorAll('button')].find(b => b.textContent === 'b')).transitionDuration === '0s');
      await select('b');
      expect(await page.getByTestId('selected').textContent()).toBe('b');
      await select('Count b 0');
      await select('Remove');
      expect(await page.getByRole('button',{name:'Count b 1',exact:true}).count()).toBe(1);
      expect(await page.getByRole('button',{name:'a',exact:true}).count()).toBe(0);
      const after = await keys();
      expect(after.length).toBe(before.length - 1);
      expect(after.every(key => before.includes(key))).toBe(true);
    });
  }
}, 30000);

test('a recycled shelf keeps the books from a component shared with the header', async () => {
  await publications(fixture('shared-shelves'), {}, async (page, url) => {
    const errors = [];
    page.on('pageerror', error => errors.push(error.message));
    await page.goto(url);
    const list = page.getByTestId('shelves');
    const row = shelf => list.locator(`[aria-posinset="${shelf + 1}"]`);
    const pick = async shelf => {
      const kept = await row(shelf).getByRole('button', {name:`Book ${shelf}.2`}).evaluate(button => {
        button.click();
        return button.isConnected;
      });
      expect(await page.getByTestId('picked').textContent()).toBe(`${shelf}.2`);
      expect(kept).toBe(true);
      expect(await row(shelf).getByText(`Book ${shelf}.4`).count()).toBe(0);
    };
    await pick(0);
    const slots = await list.evaluateHandle(node => new Set(node.querySelectorAll('[role=listitem]')));
    expect(await row(13).count()).toBe(0);
    for (const shelf of [13, 0]) {
      await list.evaluate((node, y) => new Promise(resolve => {
        node.addEventListener('scroll', () => requestAnimationFrame(resolve), {once:true});
        requestAnimationFrame(() => { node.scrollTop = y; });
      }), shelf * 100);
      expect(errors).toEqual([]);
      const books = row(shelf).locator('[data-testid=books] > *');
      expect(await books.allTextContents()).toEqual([1,2,3,4].map(book => `Book ${shelf}.${book}`));
      expect(await row(shelf).evaluate((node, slots) => slots.has(node), slots)).toBe(true);
      expect(await row(shelf).evaluate(node => node.firstElementChild.offsetHeight)).toBe(100);
      await pick(shelf);
    }
  });
}, 30000);

test('keyboard and display listeners survive a cached hide and retire without an abort error', async () => {
  await publications(`type Viewport = { keyboardHeight: number, displayMode: string }
component App:
  resource viewport = exactViewport() as shape Viewport
  view:
    text (viewport.keyboardHeight == 0 ? viewport.displayMode : "inset")
`, {}, async (page, url) => {
    await page.addInitScript(() => {
      const add = EventTarget.prototype.addEventListener;
      EventTarget.prototype.addEventListener = function(type, listener, options) {
        if (this === visualViewport && type === 'resize') window.keyboardSignal = options.signal;
        if (this instanceof MediaQueryList && this.media.includes('display-mode')) window.displaySignal = options.signal;
        return add.call(this, type, listener, options);
      };
    });
    await page.goto(url);
    await page.getByText('browser', {exact:true}).waitFor();
    const hide = persisted => page.evaluate(persisted => {
      dispatchEvent(new PageTransitionEvent('pagehide', {persisted}));
      return [keyboardSignal, displaySignal].map(signal => signal.aborted ? signal.reason : 'live');
    }, persisted);
    expect(await hide(true)).toEqual(['live', 'live']);
    await page.evaluate(() => dispatchEvent(new PageTransitionEvent('pageshow', {persisted:true})));
    expect(await hide(false)).toEqual([null, null]);
  });
}, 30000);

test('a page without a canvas observes fractional display density independently of its width', async () => {
  const source = fixture('pixel-ratio');
  await publications(source, {}, async (page, url) => {
    await page.addInitScript(() => {
      const match = window.matchMedia.bind(window), listeners = new Map();
      window.matchMedia = query => {
        const media = match(query);
        if (!query.startsWith('(resolution:')) return media;
        const callbacks = new Set();
        listeners.set(media, callbacks);
        const add = media.addEventListener.bind(media), remove = media.removeEventListener.bind(media);
        media.addEventListener = (kind, callback, options) => {
          if (kind === 'change') callbacks.add(callback);
          return add(kind, callback, options);
        };
        media.removeEventListener = (kind, callback, options) => {
          if (kind === 'change') callbacks.delete(callback);
          return remove(kind, callback, options);
        };
        return media;
      };
      globalThis.resolutionListeners = () => [...listeners.values()].reduce((n, set) => n + set.size, 0);
    });
    const cdp = await page.context().newCDPSession(page);
    const density = async deviceScaleFactor => {
      await cdp.send('Emulation.setDeviceMetricsOverride', {
        width:700, height:420, deviceScaleFactor, mobile:false,
      });
      // Headless metrics update the window value before Chromium reevaluates media queries.
      await cdp.send('Emulation.setEmulatedMedia', {features:[{name:'resolution', value:deviceScaleFactor+'dppx'}]});
    };
    await density(1.5);
    await page.goto(url);
    for (const ratio of [1.5, 2.25, 1.75]) {
      await density(ratio);
      await page.waitForFunction(ratio => document.querySelector('[data-testid=ratio]')?.textContent === String(ratio), ratio, {timeout:5000});
      expect(await page.getByTestId('width').textContent()).toBe('700');
      expect(await page.getByTestId('optional').textContent()).toBe(String(ratio));
      expect(await page.evaluate(() => resolutionListeners())).toBe(1);
    }
    await page.evaluate(() => dispatchEvent(new PageTransitionEvent('pagehide')));
    expect(await page.evaluate(() => resolutionListeners())).toBe(0);
    await density(3);
    expect(await page.getByTestId('ratio').textContent()).toBe('1.75');
  });
  const widthOnly = source.split('\n').filter(line => !line.includes('testId="ratio"') && !line.includes('testId="optional"')).join('\n');
  await publications(widthOnly, {}, async (page, url, site) => {
    const html = readFileSync(resolve(site, 'index.html'), 'utf8');
    expect(html).not.toContain('watchViewportResolution');
    await page.goto(url);
    await page.waitForFunction(() => Number(document.querySelector('[data-testid=width]').textContent) === window.innerWidth);
  });
}, 30000);

test("the body takes the color of the app's root", async () => {
  // Enough script for a release to leave the session out until the first press.
  const lines = Array.from({length:60}, (_, i) => `        text \`Line ${i}: \${night ? "dark" : "light"}\``);
  await publications(`routes nav:
  home "/"
  about "/about"

component App:
  state night = false
  action follow(url: string):
    nav = go(nav, url)
  action flip:
    night = !night
  view:
    column testId="root" navigationKey=\`\${top(nav).id}\` navigate=follow color-scheme=(night ? "dark" : "light") background-color=(night ? "#102a43" : "#f0b429"):
      if top(nav).name == "home":
        link "About" href="/about"
${lines.join('\n')}
      if top(nav).name == "about":
        text "About us"
      button "Change" press=flip
`, {}, async (page, url) => {
    const errors = [];
    page.on('pageerror', error => errors.push(error.message));
    page.setDefaultTimeout(10000);
    const colors = () => page.evaluate(() => [document.body, document.querySelector('[data-testid=root]')].map(n => {
      const {backgroundColor, colorScheme} = getComputedStyle(n);
      return backgroundColor + ' ' + colorScheme;
    }));
    const day = 'rgb(240, 180, 41) light', night = 'rgb(16, 42, 67) dark';
    await page.goto(url);
    expect(await colors()).toEqual([day, day]);
    await page.getByRole('button', {name:'Change'}).click();
    await page.getByText('Line 0: dark').waitFor();
    expect(await colors()).toEqual([night, night]);
    await page.getByRole('link', {name:'About'}).click();
    await page.getByText('About us').waitFor();
    expect(await colors()).toEqual([night, night]);
    await page.getByRole('button', {name:'Change'}).click();
    await page.waitForFunction(() => getComputedStyle(document.querySelector('[data-testid=root]')).colorScheme === 'light');
    expect(await colors()).toEqual([day, day]);
    expect(errors).toEqual([]);
  });
}, 30000);

const groundTheme = `forma ground

axes
  tone = day | night

theme
  paper = #f0b429 scheme=fixed
    when tone=night: #102a43
`;

const backgrounds = page => page.evaluate(() => [document.body, document.querySelector('[data-testid=root]')]
  .map(node => getComputedStyle(node).backgroundColor));

test('a large page behind the viewport guard shows its color and skips the layout of its rows', async () => {
  const rows = Array.from({length:1200}, (_, i) => `        text "Row ${i}"`);
  await publications(`type Window = { width: number }
component App:
  resource viewport = exactViewport() as shape Window
  view:
    column background-color="#103060":
      text (viewport.width >= 640 ? "Wide" : "Narrow")
      if viewport.width < 640:
${rows.join('\n')}
`, {}, async (page, url, site, development) => {
    // Keep only the guard and stop its fallback timer, so the page stays as it is before the session starts.
    const html = readFileSync(resolve(site, 'index.html'), 'utf8')
      .replace(/<script[\s\S]*?<\/script>/g, script => script.includes('exactViewportPending') ? script : '');
    await page.route(url, route => route.fulfill({contentType:'text/html', body:html}));
    await page.addInitScript('window.setTimeout = () => 0');
    await page.goto(url);
    expect(await page.locator('style[data-exact-viewport-pending]').count()).toBe(1);
    expect(await page.evaluate('document.documentElement.scrollHeight === innerHeight')).toBe(true);
    // A development page takes its color from the session.
    if (development) return;
    const pending = await page.screenshot();
    await page.setContent('<body style="background:#103060">');
    expect(pending.equals(await page.screenshot())).toBe(true);
  });
}, 30000);

test('the page resolves the background in the root’s own mode', async () => {
  await publications(`component App:
  state night = false
  action flip:
    night = !night
  view:
    column testId="root" -exact-mode=(night ? "tone=night" : "tone=day") background-color="paper":
      button "Change" press=flip
      text (night ? "Night" : "Day")
      column background-color="paper":
        text "First"
      column background-color="paper":
        text "Second"
`, {}, async (page, url) => {
    await page.goto(url);
    expect(await backgrounds(page)).toEqual(['rgb(240, 180, 41)', 'rgb(240, 180, 41)']);
    for (const [label, color] of [['Night', 'rgb(16, 42, 67)'], ['Day', 'rgb(240, 180, 41)']]) {
      await page.getByRole('button').click();
      await page.getByText(label).waitFor();
      expect(await backgrounds(page)).toEqual([color, color]);
    }
    await page.addStyleTag({content:'body{background-color:#123456}'});
    await page.getByRole('button').click();
    await page.getByText('Night').waitFor();
    expect(await backgrounds(page)).toEqual(['rgb(18, 52, 86)', 'rgb(16, 42, 67)']);
  }, {'app.forma':groundTheme});
}, 30000);

test('a window mode changes the page background with a full-width root', async () => {
  await publications(`component App:
  action flip:
    setMode("tone", "night")
  view:
    column width="100%" testId="root" background-color="paper":
      button "Change" press=flip
`, {}, async (page, url, site, development) => {
    if (!development) expect(readFileSync(resolve(site, 'index.html'), 'utf8')).not.toContain('MutationObserver');
    await page.goto(url);
    await page.getByRole('button').click();
    await page.waitForFunction(() => document.body.dataset.exactMode === 'tone=night');
    expect(await backgrounds(page)).toEqual(['rgb(16, 42, 67)', 'rgb(16, 42, 67)']);
  }, {'app.forma':groundTheme});
}, 30000);

const clear = 'rgba(0, 0, 0, 0)';

test('a pinned root can clear and restore a system background', async () => {
  await publications(`component App:
  state on = false
  action flip:
    on = !on
  view:
    column testId="root" -exact-mode=(on ? "tone=night" : "tone=day") background-color=(on ? "transparent" : "-exact-grouped-background"):
      button (on ? "Restore" : "Clear") press=flip color="light-dark(#000, #fff)"
`, {}, async (page, url) => {
    await page.emulateMedia({colorScheme:'light'});
    await page.goto(url);
    const light = 'rgb(242, 242, 247)';
    expect(await backgrounds(page)).toEqual([light, light]);
    await page.getByRole('button', {name:'Clear'}).click();
    const restore = page.getByRole('button', {name:'Restore'});
    await restore.waitFor();
    expect(await backgrounds(page)).toEqual([clear, clear]);
    await restore.click();
    await page.getByRole('button', {name:'Clear'}).waitFor();
    expect(await backgrounds(page)).toEqual([light, light]);
    await page.emulateMedia({colorScheme:'dark'});
    expect(await backgrounds(page)).toEqual(['rgb(0, 0, 0)', 'rgb(0, 0, 0)']);
  }, {'app.forma':groundTheme});
}, 30000);

for (const [what, styles, first, last] of [
  ['color', 'background-color=(on ? "" : "#102a43")', 'rgb(16, 42, 67)', clear],
  ['scheme', 'class=(on ? Plain : Dark) background-color="light-dark(#fff, #102a43)"', 'rgb(16, 42, 67)', 'rgb(255, 255, 255)'],
]) test(`a root that clears its ${what} leaves none on the page`, async () => {
  await publications(`style Dark:
  color-scheme="dark"

style Plain:
  padding=4

component App:
  state on = false
  action flip:
    on = !on
  view:
    column testId="root" ${styles}:
      button (on ? "Restore" : "Clear") press=flip
`, {}, async (page, url) => {
    await page.emulateMedia({colorScheme:'light'});
    await page.goto(url);
    expect(await backgrounds(page)).toEqual([first, first]);
    for (const [press, next, color] of [['Clear', 'Restore', last], ['Restore', 'Clear', first]]) {
      await page.getByRole('button', {name:press}).click();
      await page.getByRole('button', {name:next}).waitFor();
      expect(await backgrounds(page)).toEqual([color, color]);
    }
  });
}, 30000);

test('a route background stays inside its pane after navigation', async () => {
  await publications(`routes nav:
  home "/"
  about "/about"

component App:
  action follow(url: string):
    nav = go(nav, url)
  view:
    column navigationKey=\`\${top(nav).id}\` navigate=follow:
      if top(nav).name == "home":
        column testId="root" background-color="#102a43":
          link "Next" href="/about"
      else:
        column testId="root" background-color="#f0b429":
          text "About"
`, {}, async (page, url) => {
    await page.goto(url);
    expect(await backgrounds(page)).toEqual([clear, 'rgb(16, 42, 67)']);
    await page.getByRole('link').click();
    await page.getByText('About').waitFor();
    expect(await backgrounds(page)).toEqual([clear, 'rgb(240, 180, 41)']);
  });
}, 30000);

test('the page follows a development paint edit without adding an adoption row', async () => {
  await publications(`component App:
  state value = ""
  action change(s: string):
    value = s
  view:
    column testId="root" background-color="#102a43":
      input value=value input=change aria-label="Name"
`, {}, async (page, url, site, development) => {
    if (development) await page.addInitScript(() => { globalThis.exactSessionCold = true; });
    await page.goto(url);
    expect(await backgrounds(page)).toEqual(['rgb(16, 42, 67)', 'rgb(16, 42, 67)']);
    if (development) {
      expect(await page.locator('body > *').count()).toBe(1);
      await page.evaluate(() => {
        const host = document.body.sessionHost;
        const root = host.inspect('root');
        host.setTokens({0:'display:flex;flex-direction:column;background-color:#f0b429ff;'}, [root]);
        host.inspect('root');
      });
      expect(await backgrounds(page)).toEqual(['rgb(240, 180, 41)', 'rgb(240, 180, 41)']);
    }
  });
}, 30000);

test('a page keeps its colors in both schemes and builds', async () => {
  const design = `forma t

axes
  density = compact | roomy

theme
  ink = #ff0000
    when density=roomy: light-dark(#ff0000, #0000ff)
`;
  const colors = page => page.evaluate(() => Object.fromEntries([...document.querySelectorAll('[data-testid]')]
    .map(node => [node.dataset.testid, getComputedStyle(node).color])));
  await publications(`component App
  action flip
    setMode("density", "roomy")
  view
    column color="ink" testId="ink"
      button "Flip" press=flip
`, {}, async (page, url) => {
    for (const [colorScheme, last] of [['light', 'rgb(255, 0, 0)'], ['dark', 'rgb(0, 0, 255)']]) {
      await page.emulateMedia({colorScheme});
      await page.goto(url);
      expect(await colors(page)).toEqual({ink:'rgb(255, 0, 0)'});
      await page.getByRole('button').click();
      expect(await colors(page)).toEqual({ink:last});
    }
  }, {'app.forma': design});
  await publications(`component App
  view
    column background-color="-exact-platform-color(ios systemBackgroundColor, light-dark(#ffffff, #102a43))" testId="root"
      column color="#123456" testId="around"
        link "Go" href="https://example.org" role="button" testId="link"
        link href="https://example.org" testId="row"
          row
            text "Row"
`, {}, async (page, url) => {
    for (const [colorScheme, ground] of [['light', 'rgb(255, 255, 255)'], ['dark', 'rgb(16, 42, 67)']]) {
      await page.emulateMedia({colorScheme});
      await page.goto(url);
      expect(await page.evaluate(() => getComputedStyle(document.documentElement).colorScheme)).toBe('light dark');
      expect(await backgrounds(page)).toEqual([ground, ground]);
      const {around, link, row} = await colors(page);
      expect([link, row]).toEqual([around, around]);
    }
  });
}, 30000);

/** The WCAG contrast of each named element's text with the nearest ground painted behind it. */
const contrasts = page => page.evaluate(() => {
  const context = document.createElement('canvas').getContext('2d', {willReadFrequently:true});
  const bytes = color => {
    context.clearRect(0, 0, 1, 1);
    context.fillStyle = color;
    context.fillRect(0, 0, 1, 1);
    return [...context.getImageData(0, 0, 1, 1).data];
  };
  const luminance = color => bytes(color).slice(0, 3)
    .map(byte => byte / 255 <= .04045 ? byte / 255 / 12.92 : ((byte / 255 + .055) / 1.055) ** 2.4)
    .reduce((sum, light, i) => sum + light * [.2126, .7152, .0722][i], 0);
  const probe = document.documentElement.appendChild(document.createElement('i'));
  probe.style.color = 'Canvas';
  const canvas = getComputedStyle(probe).color;
  probe.remove();
  return Object.fromEntries([...document.querySelectorAll('[data-testid]')].map(node => {
    let ground = canvas;
    for (let at = node; at; at = at.parentElement) {
      const {backgroundColor} = getComputedStyle(at);
      if (bytes(backgroundColor)[3]) { ground = backgroundColor; break; }
    }
    const [dark, light] = [getComputedStyle(node).color, ground].map(luminance).sort((a, b) => a - b);
    return [node.dataset.testid, (light + .05) / (dark + .05)];
  }));
});

test('a page of system colors or a material follows the system and stays readable', async () => {
  const ground = page => page.getByTestId('ground').evaluate(node => getComputedStyle(node).backgroundColor);
  await Promise.all([
    [`column background-color="Canvas" color="CanvasText" testId="ground"
      text "Fill" background-color="AccentColor" color="AccentColorText" testId="fill"
      text "Accent" color="AccentColor" testId="accent"
      text "Link" color="-exact-link" testId="link"
      text "Symbol" color="-exact-symbol" testId="symbol"`, 'light dark'],
    [`column backgroundMaterial="glass" testId="ground"
      text "Glass" testId="text"`, 'light dark'],
    [`column background-color="#ffffff" color="CanvasText" testId="ground"
      text "Fixed" testId="text"`, 'normal'],
  ].map(([view, scheme]) => publications(`component App
  view
    ${view}
`, {}, async (page, url) => {
    await page.goto(url);
    const grounds = [];
    for (const colorScheme of ['light', 'dark']) {
      await page.emulateMedia({colorScheme});
      expect(await page.evaluate(() => getComputedStyle(document.documentElement).colorScheme)).toBe(scheme);
      for (const [name, ratio] of Object.entries(await contrasts(page)))
        expect(ratio, `${name} in ${colorScheme}`).toBeGreaterThanOrEqual(4.5);
      grounds.push(await ground(page));
    }
    expect(new Set(grounds).size).toBe(scheme === 'normal' ? 1 : 2);
  })));
}, 30000);

test('a fragment with a fixed scheme is readable inside a page of the other scheme', async () => {
  const app = mkdtempSync(resolve(tmpdir(), 'exact-fragment-scheme-'));
  let browser;
  try {
    writeFileSync(resolve(app, 'app.contract'), `component App
  view
    column background-color="light-dark(#ffffff, #102a43)" testId="root"
      text "Page" testId="text"
`);
    browser = await suiteBrowser();
    const page = await browser.newPage();
    for (const [own, around] of [['dark', 'light'], ['light', 'dark']]) {
      writeFileSync(resolve(app, 'app.json'), JSON.stringify({name:'Fragment', app:{id:'dev.exact.fragment', name:'Fragment'}, userInterfaceStyle:own}));
      const site = resolve(app, own);
      const p = Bun.spawnSync([webPublisher(process.env.EXACT_BIN), '--static-web', 'build', app, '--out', site, '--fragment', 'mount'], {cwd:root});
      expect(p.exitCode, p.stdout.toString()+p.stderr.toString()).toBe(0);
      const text = '<p data-testid="around">Around</p>';
      const host = `<!doctype html><html style="color-scheme:${around}">${text}`;
      await page.setContent(host);
      const before = await page.getByTestId('around').evaluate(node => getComputedStyle(node).color);
      await page.setContent(`${host}<div id="mount">${readFileSync(resolve(site, 'index.html'), 'utf8')}</div>`);
      expect(await page.getByTestId('around').evaluate(node => getComputedStyle(node).color)).toBe(before);
      for (const [name, ratio] of Object.entries(await contrasts(page)))
        expect(ratio, `${name}, ${own} in ${around}`).toBeGreaterThanOrEqual(4.5);
    }
  } finally { await browser?.close(); rmSync(app,{recursive:true,force:true}); }
}, 30000);

test('an embed with a fixed scheme keeps it inside a page of the other scheme', async () => {
  const app = mkdtempSync(resolve(tmpdir(), 'exact-embed-scheme-'));
  let server, browser;
  try {
    writeFileSync(resolve(app, 'app.contract'), `component App
  view
    column background-color="light-dark(#ffffff, #102a43)" testId="root"
      text "Page"
`);
    writeFileSync(resolve(app, 'app.json'), JSON.stringify({name:'Embed', app:{id:'dev.exact.embed', name:'Embed'}, userInterfaceStyle:'dark'}));
    const site = resolve(app, 'site');
    const p = Bun.spawnSync([webPublisher(process.env.EXACT_BIN), '--static-web', 'build', app, '--out', site, '--embed'], {cwd:root});
    expect(p.exitCode, p.stdout.toString()+p.stderr.toString()).toBe(0);
    server = Bun.serve({hostname:'127.0.0.1', port:0, fetch(request) {
      const path = new URL(request.url).pathname;
      if (path !== '/') return new Response(Bun.file(resolve(site, path.slice(1))));
      return new Response('<!doctype html><html style="color-scheme:light"><link rel="icon" href="data:,"><div></div>', {headers:{'content-type':'text/html'}});
    }});
    browser = await suiteBrowser();
    const page = await browser.newPage({colorScheme:'light'});
    for (const shadow of [true, false]) {
      await page.goto(server.url.href);
      await page.evaluate(async shadow => {
        const {mount} = await import('/index.js');
        mount(document.querySelector('div'), {shadow});
      }, shadow);
      const reading = await page.getByTestId('root').evaluate(node => {
        const {colorScheme, color, backgroundColor} = getComputedStyle(node);
        return [colorScheme, color, backgroundColor];
      });
      expect(reading, `shadow ${shadow}`).toEqual(['dark', 'rgb(255, 255, 255)', 'rgb(16, 42, 67)']);
    }
  } finally { await browser?.close(); server?.stop(true); rmSync(app,{recursive:true,force:true}); }
}, 30000);

test('a drag region of an installed app leaves its controls out', async () => {
  const source = `component App:
  state held = false
  action hold:
    held = !held
  view:
    main:
      row testId="library"
      column app-region=(held ? "no-drag" : "drag") testId="player":
        text "Episode one" testId="title"
        button "Hold" press=hold testId="hold"
        input type="range" min=0 max=9 value=3 aria-label="Volume" testId="volume"
        row app-region="no-drag" testId="wave":
          row app-region="drag" tabindex=0 testId="handle"
`;
  await publications(source, {display_override:['window-controls-overlay']}, async (page, url) => {
    await page.goto(url);
    const regions = async () => Object.fromEntries(await Promise.all(
      ['library', 'player', 'title', 'hold', 'volume', 'wave', 'handle'].map(async id =>
        [id, await page.getByTestId(id).evaluate(node => getComputedStyle(node).getPropertyValue('app-region'))])));
    const controls = {library:'none', hold:'no-drag', volume:'no-drag', wave:'no-drag', handle:'drag'};
    expect(await regions()).toEqual({...controls, player:'drag', title:'drag'});
    await page.getByTestId('hold').click();
    await page.locator('[data-testid=player][data-exact-app-region=no-drag]').waitFor();
    expect(await regions()).toEqual({...controls, player:'no-drag', title:'no-drag'});
  });
});

// The published rows are those of a narrow window. A row with a field stays in the document until
// the whole patch is written, so a wide window marks its lists around rows that leave.
test('a page starts when rows of its nested lists are not in the view', async () => {
  const all = ['a', 'b', 'c'], full = ['xa', 'xb', 'xc', 'ya', 'yb', 'yc'];
  const cases = {
    first: [['x'], `["b", "c"]`, ['xb', 'xc']],
    last: [['x'], `["a", "b"]`, ['xa', 'xb']],
    every: [['x'], 'empty', []],
    neighbors: [['x', 'y'], `["b"]`, ['xb', 'yb']],
    group: [['x', 'y'], `(group == "x" ? empty : ["a", "b", "c"])`, ['ya', 'yb', 'yc']],
    reversed: [['x', 'y'], `["c", "b"]`, ['xc', 'xb', 'yc', 'yb']],
  };
  const list = ([id, [groups, wide]]) => `      column testId="${id}":
        for group in ${JSON.stringify(groups)} key=group:
          for name in (wide ? ${wide} : ${JSON.stringify(all)}) key=name:
            column:
              input value=draft input=edit aria-label=\`\${group}\${name}\`
`;
  const source = `type Facts = { width: number }

component App:
  resource window = exactViewport() as shape Facts
  derive wide = window.width > 600
  state draft = ""
  state empty: string[] = []
  action edit(value: string):
    draft = value
  view:
    column:
${Object.entries(cases).map(list).join('')}      text (wide ? "wide" : "narrow") testId="shown"
`;
  await publications(source, {}, async (page, url) => {
    const errors = [];
    page.on('pageerror', error => errors.push(error.message));
    page.setDefaultTimeout(10000);
    const shown = () => page.evaluate(ids => Object.fromEntries(ids.map(id =>
      [id, [...document.querySelectorAll(`[data-testid=${id}] input`)].map(input => input.ariaLabel)])), Object.keys(cases));
    const wide = Object.fromEntries(Object.entries(cases).map(([id, row]) => [id, row[2]]));
    const narrow = Object.fromEntries(Object.entries(cases).map(([id, [groups]]) => [id, full.slice(0, groups.length * 3)]));
    const resize = async (width, name) => {
      await page.setViewportSize({width, height:800});
      await page.getByTestId('shown').getByText(name, {exact:true}).waitFor();
    };
    await page.setViewportSize({width:1280, height:800});
    await page.goto(url, {waitUntil:'commit'});
    await page.getByTestId('shown').getByText('wide', {exact:true}).waitFor();
    expect(await shown()).toEqual(wide);
    await resize(400, 'narrow');
    expect(await shown()).toEqual(narrow);
    await resize(1280, 'wide');
    expect(await shown()).toEqual(wide);
    expect(errors).toEqual([]);
  });
}, 60000);

test('when a nested list moves later, leave the following lists and their focus in place', async () => {
  await publications(`type Window = { width: number }
component App:
  resource viewport = exactViewport() as shape Window
  state shifted = false
  action rotate:
    shifted = !shifted
  view:
    column:
      text \`\${viewport.width}\`
      button "Rotate" press=rotate
      for group in (shifted ? ["b","c","d","a"] : ["a","b","c","d"]) key=group:
        for name in ["1","2"] key=name:
          input aria-label=\`\${group}\${name}\`
`, {}, async (page, url) => {
    // The first group can move to the end unless it contains the active field.
    for (const [label, removed] of [['c1',['a1','a2']], ['a1',['b1','b2','c1','c2','d1','d2']]]) {
      await page.goto(url);
      const draft = page.getByLabel(label);
      await draft.fill('draft');
      await draft.evaluate(el => el.setSelectionRange(2, 4));
      const result = await page.evaluate(() => {
        const fields = () => [...document.querySelectorAll('input')];
        const original = fields(), active = document.activeElement;
        const moves = new MutationObserver(() => {});
        moves.observe(active.parentNode, {childList:true});
        document.querySelector('button').click();
        const removed = moves.takeRecords().flatMap(record => [...record.removedNodes]);
        moves.disconnect();
        return [fields().map(field => original.indexOf(field)), active === document.activeElement,
          active.value, active.selectionStart, active.selectionEnd,
          original.filter(field => removed.includes(field)).map(field => field.ariaLabel)];
      });
      expect(result).toEqual([[2,3,4,5,6,7,0,1], true, 'draft', 2, 4, removed]);
    }
  });
}, 30000);

test('swapping unequal nested lists moves just the shorter list in either direction', async () => {
  await publications(`type Window = { width: number }
component App:
  resource viewport = exactViewport() as shape Window
  state shifted = false
  action swap:
    shifted = !shifted
  view:
    column:
      text \`\${viewport.width}\`
      button "Swap" press=swap
      for size in (shifted ? [1,256] : [256,1]) key=size:
        for section in ["Items"] key=section:
          for item in range(size) key=item:
            input aria-label=\`\${section} \${size} \${item}\`
`, {}, async (page, url) => {
    await page.goto(url);
    const swaps = await page.evaluate(() => {
      const button = document.querySelector('button');
      button.focus();
      // Both lists have one section, but moving a section moves all its fields.
      const fields = document.getElementsByTagName('input');
      const small = fields[256];
      const moves = new MutationObserver(() => {});
      moves.observe(small.parentNode, {childList:true});
      function swap() {
        button.click();
        const removed = moves.takeRecords().flatMap(record => [...record.removedNodes]);
        return [[...fields].indexOf(small), removed.filter(node => node.localName === 'input').length];
      }
      const result = [swap(), swap()];
      moves.disconnect();
      return result;
    });
    expect(swaps).toEqual([[0,1], [256,1]]);
  });
}, 30000);
