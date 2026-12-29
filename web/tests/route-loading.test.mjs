import assert from 'node:assert/strict';
import {test} from 'bun:test';
import {readFileSync, writeFileSync} from 'node:fs';
import {createServer} from 'node:http';
import {join} from 'node:path';
import {serveStatic} from '../serve/serve.mjs';
import {suiteBrowser} from '../../tools/browser/launch.mjs';
import {assertControlPublication, doorGuard, literalDoorGuard, publicationBytes} from './route-loading/publication-bytes.mjs';
import {manyRouteSource} from './route-loading/admission-fixtures.mjs';
import {transferCases} from './route-transfer-cases.mjs';
import {documentFor} from './routes-publication.mjs';
import {contract as routeContract, fixtures as routeFixtures} from './routed-turn-differential/generate.mjs';
import {
  root, fixture, executable, baseline, source, press, clearPress, work, release, literal, publish, html,
  selected, variant, checkRegionRepair, fixtureApp, serve, eventually, drive, nativeDoor, engines,
  replaceOnce, records, recordDeparture, joinPress,
} from './route-loading-site.mjs';
import {redirectSource} from './route-loading-failures.mjs';

test('the publisher selects the press through settled HTML anchors', () => selected(release));

test.skipIf(!!executable)('the full entry carries its session without speculative template requests', () => {
  const site = publish(fixture, 'full', undefined, {deferred: false});
  assert.ok(html(site, '/').includes('function stamp('));
  assert.ok(!html(site, '/').includes(press));
  assert.equal(site.regions, undefined);
});

test('same-route, fragment anchors do not select the press', () => {
  for (const [i, href] of ['path("home")', '"#top"'].entries()) {
    const site = variant('anchor-' + i, source.replace('path("item", "one")', href));
    assert.ok(!html(site, '/').includes(press), 'unused press adds no script');
    assert.ok(html(site, '/items/one').includes(press), 'other document still selects the press');
  }
});

publicationBytes({root, aliasSource, fixtureApp, baseline, executable, work: () => work});

test('the static file handler serves hashed templates as immutable', async () => {
  const site = publish(fixture, 'production-host');
  const template = site.regions.templates.item;
  writeFileSync(join(site.out, 'regions', 'preview.js'), 'preview');
  const server = createServer((request, response) =>
    serveStatic(site.out, request, response).catch(error => response.destroy(error)));
  await new Promise(resolve => server.listen(0, '127.0.0.1', resolve));
  const origin = 'http://127.0.0.1:' + server.address().port;
  try {
    const response = await fetch(origin + template);
    assert.equal(response.status, 200, 'the published template is served');
    assert.equal(response.headers.get('cache-control'), 'public, max-age=31536000, immutable');
    assert.deepEqual(Buffer.from(await response.arrayBuffer()), readFileSync(join(site.out, template)));
    const tag = response.headers.get('etag');
    assert.ok(tag, 'the host sends the template validator');
    const validated = await fetch(origin + template, {headers: {'if-none-match': tag}});
    assert.equal(validated.status, 304);
    assert.equal(validated.headers.get('x-content-type-options'), 'nosniff');
    assert.equal((await validated.arrayBuffer()).byteLength, 0);
    assert.equal((await fetch(origin + '/regions/preview.js')).status, 404);
    const document = await fetch(origin + '/index.html');
    assert.equal(document.status, 200);
    assert.equal(document.headers.get('cache-control'), 'no-cache');
    assert.equal(document.headers.get('referrer-policy'), 'strict-origin-when-cross-origin');
    await document.arrayBuffer();
    await checkRegionRepair(site, origin);
  } finally {
    await new Promise(resolve => server.close(resolve));
  }
});

test('the static server command serves a pressed template as immutable JavaScript', async () => {
  const site = publish(fixture, 'renderer-command');
  const template = site.regions.templates.item;
  writeFileSync(join(site.out, 'regions', 'preview.js'), 'preview');
  const child = Bun.spawn([process.execPath, 'web/serve/serve.mjs', site.out, '--port', '0'],
    {cwd: root, stdout: 'pipe', stderr: 'pipe'});
  const lines = child.stdout.getReader();
  const errors = new Response(child.stderr).text();
  let output = '', browser;
  try {
    while (!output.includes('(serving from ')) {
      const {done, value} = await lines.read();
      if (done) assert.fail('the static server exited before listening: ' + await errors);
      output += new TextDecoder().decode(value);
    }
    assert.match(output, /^http:\/\/127\.0\.0\.1:\d+\/\n  \(serving from /);
    const [origin] = output.split('\n');
    browser = await suiteBrowser('chromium');
    const page = await browser.newPage();
    const document = await page.goto(origin);
    assert.equal(document.status(), 200);
    assert.equal(document.headers()['cache-control'], 'no-cache');
    await page.getByTestId('open').hover();
    const received = page.waitForResponse(response => new URL(response.url()).pathname === template,
      {timeout: 4000});
    await page.mouse.down();
    const response = await received;
    assert.equal(response.status(), 200);
    assert.equal(response.headers()['content-type'], 'text/javascript');
    assert.equal(response.headers()['cache-control'], 'public, max-age=31536000, immutable');
    assert.deepEqual(await response.body(), readFileSync(join(site.out, template)));
    await page.mouse.up();
    await page.getByTestId('item').waitFor({timeout: 4000});
    const preview = await page.request.get(new URL('/regions/preview.js', origin).href);
    assert.equal(preview.status(), 404);
    await checkRegionRepair(site, origin.slice(0, -1));
  } finally {
    if (browser) await browser.close();
    child.kill('SIGTERM');
    await child.exited;
    lines.releaseLock();
  }
}, 15000);

for (const [shape, site] of [['literal form', () => literal], ['request route', () => release]]) {
  test(`${shape} opens a new document without navigation`, () =>
    nativeDoor(site(), 'navigation', shape === 'literal form'), 10000);
}

test('the door without press listeners also falls back without either capability', async () => {
  const site = variant('no-press-door', source.replace('path("item", "one")', '"#current"'));
  assert.ok(html(site, '/').includes('const regionDoor='));
  assert.ok(!html(site, '/').includes(press));
  await nativeDoor(site, 'navigation', false);
}, 10000);

for (const cold of [true, false]) {
  test(`the browser posts a form ${cold ? 'before' : 'after'} the first link`, async () => {
    await drive('chromium', release, async ({page, open, arrived}) => {
      if (!cold) {
        await open.click();
        await arrived();
      }
      const posted = page.waitForRequest(request => request.method() === 'POST', {timeout: 4000});
      await page.evaluate(cold => {
        const form = document.createElement('form');
        if (cold) form.method = 'post';
        form.action = cold ? '/items/one' : '/submit';
        form.innerHTML = '<input name="note" value="first draft"><button formmethod="post">Save</button>';
        document.body.append(form);
        if (cold) form.submit();
        else form.querySelector('button').click();
      }, cold);
      assert.equal((await posted).postData(), 'note=first+draft');
    });
  }, 10000);
}

test('the browser posts a form through the door without press listeners', async () => {
  const site = variant('no-press-post', source.replace('path("item", "one")', '"#current"'));
  assert.ok(html(site, '/').includes('const regionDoor='));
  await drive('chromium', site, async ({page}) => {
    const posted = page.waitForRequest(request => request.method() === 'POST', {timeout: 4000});
    await page.evaluate(() => {
      const form = document.createElement('form');
      form.action = '/items/one';
      form.innerHTML = '<button formmethod="post" name="note" value="kept">Save</button>';
      document.body.append(form);
      form.firstChild.click();
    });
    assert.equal((await posted).postData(), 'note=kept');
  });
}, 10000);

test('a link opens in place inside a form that has a target', async () => {
  await drive('chromium', release, async ({page, open, arrived}) => {
    await open.click();
    await arrived();
    await page.evaluate(() => {
      globalThis.kept = true;
      const form = document.createElement('form'), link = document.createElement('a');
      form.target = '_blank';
      link.href = '/';
      form.append(link);
      document.body.append(form);
      link.click();
    });
    await page.waitForURL(url => url.pathname === '/');
    assert.equal(await page.evaluate(() => globalThis.kept), true);
  });
}, 10000);

test('the native fallback check refuses an unguarded press door', () =>
  assert.rejects(() => nativeDoor(literal, 'navigation', true,
    html => replaceOnce(html, literalDoorGuard, '')),
  /the unsupported door makes no template or continuation requests/), 10000);

for (const engine of engines) {
  for (const policy of ['immutable', 'validate', 'uncacheable']) {
    test(engine + ' counts ' + policy + ' template bytes at the server', async () => {
      await drive(engine, release, async ({page, requested, complete, arrived, target, transfers}) => {
        await page.mouse.down();
        await eventually(complete, 'the press completes the template before click');
        assert.deepEqual(transfers.map(row => [row.path, row.search]), [[target, '']]);
        assert.equal(new URL(page.url()).pathname, '/');
        await page.mouse.up();
        await arrived();
        const rows = requested();
        console.log(JSON.stringify({engine, policy, transfers: rows.map(row => [row.status, row.bytes])}));
        assert.deepEqual(rows.map(row => row.status), [200], 'a content address carries one response in the document');
        assert.deepEqual(rows.map(row => row.bytes), [Bun.file(join(release.out, target)).size]);
      }, {policy});
    }, 15000);
  }
}

async function repeatPress(policy, seed) {
  const held = Promise.withResolvers();
  try {
    await drive('chromium', release, async ({page, requested, arrived, target}) => {
      await page.evaluate(() =>
        addEventListener('click', event => event.preventDefault(), {capture: true, once: true}));
      await page.mouse.down();
      await eventually(() => requested().length === 1, 'the first press reaches the server');
      await page.mouse.up();
      assert.equal(new URL(page.url()).pathname, '/');
      await page.mouse.down();
      await page.waitForTimeout(100);
      assert.equal(requested().length, 1, 'two presses start one pending transfer');
      held.resolve();
      await page.mouse.up();
      await arrived();
      assert.deepEqual(requested().map(row => row.status), [200], 'the click uses the same response');
      assert.equal(await page.getByTestId('item').textContent(), 'Item');
    }, {policy, seed, reply: row => row.path === release.regions.templates.item ? held.promise : undefined});
  } finally { held.resolve(); }
}

for (const policy of ['uncacheable', 'revalidateBody']) {
  test('a second press skips a ' + policy + ' destination and the click still paints', () => repeatPress(policy));
}

test('the repeat check refuses a press that forgets the pending destination', () =>
  assert.rejects(() => repeatPress('uncacheable', {press: bytes => replaceOnce(bytes, 'const w=name[2]=read(name[1])', "const w=name[2]=read(name[1]+'?'+e.timeStamp)")}),
    /two presses start one pending transfer/));

function aliasSource() {
  return source
    .replace('  item "/items/:id" render=request', '  item "/items/:id" render=request\n  other "/other/:id" render=request')
    .replace(/      if top\(nav\).name == "home"[\s\S]*?(?=      button)/, [
      '      link href=path("item", "one") testId="open"',
      '        text "Open item"',
      '      link href=path("other", "one") testId="other"',
      '        text "Other"',
      '',
    ].join('\n'));
}

test('two route patterns with one template address share the pressed text', async () => {
  const site = variant('aliased-template', aliasSource());
  const {home, item, other} = site.regions.templates;
  assert.equal(home, item);
  assert.equal(item, other);
  assert.ok(!html(site, '/').includes('const reads='), 'one content address needs no per-click read table');
  await drive('chromium', site, async ({page, requested, complete}) => {
    await page.evaluate(() =>
      addEventListener('click', event => event.preventDefault(), {capture: true, once: true}));
    await page.mouse.down();
    await eventually(complete, 'the first pattern warms the shared template');
    await page.mouse.up();
    await page.getByTestId('other').click();
    await page.waitForURL('**/other/one');
    assert.equal(await page.getByTestId('count').textContent(), '0');
    assert.equal(requested().length, 1, 'the second pattern uses the first pattern’s press');
  }, {policy: 'uncacheable'});
});

async function authoredHandlers(seed) {
  await drive('chromium', release, async ({page, open, arrived}) => {
    const properties = () => page.evaluate(() =>
      [document.body.onkeydown === self.authoredKey, document.body.onpointerdown === self.authoredPointer]);
    assert.deepEqual(await properties(), [true, true], 'cold setup preserves authored input properties');
    await page.keyboard.press('Escape');
    await open.click();
    await arrived();
    assert.deepEqual(await properties(), [true, true], 'handoff preserves authored input properties');
    await page.keyboard.press('Escape');
    await page.getByTestId('increment').click();
    assert.deepEqual(await page.evaluate(() => self.authoredInput), ['key', 'pointer', 'key', 'pointer']);
    assert.equal(await page.getByTestId('count').textContent(), '1');
  }, {seed(bytes) {
    const opening = '<script>const regionPress=';
    const script = '<script>self.authoredInput=[];document.body.onkeydown=self.authoredKey=e=>{if(e.key==="Escape")authoredInput.push("key")};document.body.onpointerdown=self.authoredPointer=()=>authoredInput.push("pointer")</script>';
    return replaceOnce(bytes, opening, script + opening);
  }, press: seed});
}

test('authored body properties receive input before and after handoff', () => authoredHandlers());

test('authored properties expose a return to handler assignment', () =>
  assert.rejects(() => authoredHandlers(bytes =>
    replaceOnce(bytes, "press('addEventListener');", "navigation.addEventListener('navigate',door);r.onpointerdown=r.onkeydown=warm;")),
    /cold setup preserves authored input properties/));

test('authored properties expose a return to handler clearing', () =>
  assert.rejects(() => authoredHandlers(bytes => replaceOnce(bytes, clearPress,
    clearPress + ';r.onkeydown=r.onpointerdown=null')),
  /handoff preserves authored input properties/));

async function invisiblePress(kind, seed) {
  await drive('chromium', release, async ({page, open, transfers, arrived}) => {
    await open.focus();
    await page.evaluate(kind => {
      const anchor = document.activeElement;
      addEventListener('keydown', () => {
        const parent = anchor.parentElement;
        if (kind === 'display') parent.style.display = 'none';
        else {
          parent.hidden = true;
          parent.style.display = 'block';
        }
      }, {capture: true, once: true});
      addEventListener('click', event => event.preventDefault(), {capture: true, once: true});
    }, kind);
    await page.keyboard.press('Enter');
    await page.waitForTimeout(150);
    assert.deepEqual(transfers, [], 'an anchor hidden during trusted input requests no template');
    await open.evaluate(anchor => {
      anchor.parentElement.hidden = false;
      anchor.parentElement.style.removeProperty('display');
    });
    await open.click();
    await arrived();
  }, {seed});
}

for (const [kind, guard] of [['display', '||!a.checkVisibility()'], ['hidden', "||a.closest('[hidden]')"]]) {
  test(kind + ' suppresses a press when the link becomes hidden during trusted input', () => invisiblePress(kind));
  test(kind + ' check refuses the absent visibility guard', () =>
    assert.rejects(() => invisiblePress(kind, {press: bytes => replaceOnce(bytes, guard, '')}),
      /an anchor hidden during trusted input requests no template/));
}

async function malformedPress(seed) {
  const site = variant('escaped-path', source.replace('/items/:id', '/detail/:id')
    .replace('  item ', '  literal "/items/one" render=build\n  item '));
  await drive('chromium', site, async ({page, open, transfers}) => {
    for (const href of ['/items/%', '/items/%FF']) {
      await open.evaluate((anchor, value) => { anchor.href = value; }, href);
      await open.hover();
      await page.mouse.down();
      await page.mouse.move(0, 0);
      await page.mouse.up();
      assert.equal(new URL(page.url()).pathname, '/');
      assert.deepEqual(transfers, []);
    }
  }, {seed});
}

test('a malformed escape on a cancelled press reports no page error', () => malformedPress());

test('the acceptance check refuses an escaped resolver error', () =>
  assert.rejects(() => malformedPress({press: html =>
    replaceOnce(html, '}catch{}};', '}catch(error){throw error}};')}), /URI malformed/));

test('awaited: a cancelled press leaves a refused path parameter local', () =>
  assert.rejects(() => drive('chromium', release, async ({page, open, transfers}) => {
    await open.evaluate(anchor => { anchor.href = '/items/a%2Fb'; });
    await page.mouse.down();
    await eventually(() => transfers.length > 0, 'the template request reaches the server');
    await page.mouse.move(0, 0);
    await page.mouse.up();
    assert.equal(new URL(page.url()).pathname, '/');
    assert.equal(transfers.length, 0, 'a slash inside a route parameter must not warm the template');
  }), /a slash inside a route parameter must not warm the template/));

// The item view also links a route the first navigation does not load, so a press the
// handoff failed to retire would request it.
let handoff;
const handoffSite = () => handoff ??= variant('handoff', source
  .replace('  item "/items/:id" render=request', '  item "/items/:id" render=request\n  other "/other" render=request')
  .replace('        link href=path("home") testId="home"',
    '        link href=path("other") testId="other"\n          text "Other"\n        link href=path("home") testId="home"'));
async function handedOffPress(engine, seed) {
  await drive(engine, handoffSite(), async ({page, open, arrived, transfers}) => {
    await page.evaluate(() => { self.coldDocument = true; });
    await open.click();
    await arrived();
    assert.equal(await page.evaluate(() => self.coldDocument), true, 'the continuation kept the cold document');
    const home = page.getByTestId('home'), other = page.getByTestId('other');
    transfers.length = 0;
    await other.hover();
    await page.mouse.down();
    await page.mouse.move(0, 0);
    await page.mouse.up();
    await page.evaluate(() => addEventListener('click', event => event.preventDefault(), {once: true, capture: true}));
    await other.press('Enter');
    await page.waitForTimeout(150);
    assert.deepEqual(transfers, [], 'neither press requests a template after the handoff');
    assert.ok(await page.evaluate(() => document.body.onpointerdown === null && document.body.onkeydown === null));
    assert.equal(await page.getByTestId('item').textContent(), 'Item');
    await home.click();
    await page.getByTestId('open').waitFor();
    assert.deepEqual(transfers, [], 'the continuation navigates using the loaded template');
  }, {policy: 'uncacheable', seed});
}

for (const engine of ['chromium', 'firefox']) {
  test(engine + ' ends speculative input at the cold handoff', () => handedOffPress(engine));
}

test('the handoff check refuses a surviving body listener', () =>
  assert.rejects(() => handedOffPress('chromium', {press: html =>
    replaceOnce(html, clearPress + ';rows.length=0', "navigation.removeEventListener('navigate',door)")}),
  /neither press requests a template after the handoff/));

async function primaryTouch(seed) {
  await drive('chromium', release, async ({page, open, transfers, requested}) => {
    const cdp = await page.context().newCDPSession(page);
    await cdp.send('Emulation.setTouchEmulationEnabled', {enabled: true, maxTouchPoints: 2});
    const {x, y, width, height} = await open.boundingBox();
    const onLink = {x: x + width / 2, y: y + height / 2, id: 2};
    const outside = {x: onLink.x, y: y + height + 80, id: 1};
    await page.evaluate(() => {
      self.linkPointers = [];
      addEventListener('pointerdown', e => {
        if (e.target.closest('[data-testid="open"]')) linkPointers.push([e.isTrusted, e.button, e.isPrimary]);
      });
    });
    const touch = (type, ...touchPoints) => cdp.send('Input.dispatchTouchEvent', {type, touchPoints});
    try {
      await touch('touchStart', outside);
      await touch('touchStart', outside, onLink);
      assert.deepEqual(await page.evaluate(() => linkPointers), [[true, 0, false]]);
      await page.waitForTimeout(150);
      assert.deepEqual(transfers, [], 'a second finger makes no request');
    } finally {
      await touch('touchCancel');
    }
    try {
      await touch('touchStart', onLink);
      assert.deepEqual(await page.evaluate(() => linkPointers.at(-1)), [true, 0, true]);
      await eventually(() => requested().length === 1, 'a primary finger warms the template');
    } finally {
      await touch('touchCancel');
    }
    assert.equal(new URL(page.url()).pathname, '/');
  }, {seed});
}

test('awaited: only the primary finger warms the route template', () =>
  assert.rejects(() => primaryTouch(), error =>
    error.code === 'ERR_ASSERTION' && error.message.startsWith('a second finger makes no request')));

test('a primary-pointer guard passes the two-finger browser check', () => primaryTouch({press: html =>
  replaceOnce(html, "e.key!='Enter'&&e.button!=0",
    "e.key!='Enter'&&(!e.isPrimary||e.button!=0)")}));

const openItem = '        link href=path("item", "one") testId="open":\n          text "Open item"';

test('awaited: a settled display-none ancestor still selects unused press bytes', () => {
  const site = variant('display-none', replaceOnce(source, openItem, `        column display="none"
  ${openItem.replace('\n', '\n  ')}`));
  assert.match(html(site, '/'), /display:none/);
  assert.ok(html(site, '/').includes(press), 'the projection still reports the hidden anchor');
});

async function inertPress(site, path, gateId, {cold = false, verify}) {
  const browser = await suiteBrowser('chromium');
  try {
    await serve(site, async (origin, transfers) => {
      const page = await browser.newPage({javaScriptEnabled: !cold});
      await page.goto(new URL(path, origin).href);
      const gate = page.getByTestId(gateId);
      const open = page.getByTestId('open-inert');
      assert.equal(await open.count(), 1, 'the settled anchor is present');
      assert.equal(await gate.getAttribute('inert'), '');
      assert.ok(await open.evaluate(a => { a.focus(); return document.activeElement !== a; }));
      const box = await open.boundingBox();
      assert.ok(box, 'the inert anchor retains its layout');
      await page.mouse.move(box.x + box.width / 2, box.y + box.height / 2);
      await page.mouse.down();
      await page.mouse.up();
      await verify(page);
      assert.deepEqual(transfers, []);
      assert.equal(new URL(page.url()).pathname, path);
      assert.ok(!html(site, path).includes(press), 'inert anchors select no press bytes');
      if (baseline) {
        const main = publish(site.app, gateId + '-inert-main', baseline);
        const before = html(main, path), after = html(site, path);
        if (after !== before) {
          const parts = after.split(doorGuard);
          if (parts.length !== 2 || parts.join('') !== before)
            assertControlPublication('inert ' + gateId, main.out, site.out, [documentFor(site.routes, path).document]);
        }
      }
    }, {policy: 'uncacheable'});
  } finally { await browser.close(); }
}

test('only off-route anchors in a constant inert pane leave document bytes unchanged', () => {
  const site = variant('constant-inert', replaceOnce(source, openItem, `        column inert=true testId="gate"
          link href=path("item", "one") testId="open-inert"
            text "Open item"
          text "[Guide](/items/one)" markup="markdown"`));
  return inertPress(site, '/', 'gate', {async verify(page) {
    await page.getByTestId('increment').click();
    assert.equal(await page.getByTestId('count').textContent(), '1');
  }});
});

test('a covered pane containing the only off-route anchor leaves document bytes unchanged', async () => {
  const fixture = (await routeFixtures()).find(row => row.tabs === 2 && row.rows === 8 && !row.retired);
  assert.ok(fixture);
  const contents = routeContract(fixture, 'https://covering.invalid');
  const code = replaceOnce(contents, '              section testId="section-search"', `              link href="/other" testId="open-inert"
                text "Other"
              section testId="section-search"`);
  const site = variant('covered-inert', code);
  await inertPress(site, '/detail/a/more', 'visit-home', {cold: true, async verify(page) {
    assert.equal(await page.getByTestId('visit-homeMore').isVisible(), true);
  }});
});

test('the only settled Markdown anchor selects bytes and warms its route', async () => {
  const site = variant('markdown-anchor', source.replace(openItem,
    '        text "[Guide](/items/one)" markup="markdown" testId="markup"'));
  const browser = await suiteBrowser('chromium');
  try {
    await serve(site, async (origin, transfers) => {
      const page = await browser.newPage();
      await page.goto(origin.href);
      const guide = page.getByRole('link', {name: 'Guide', exact: true});
      assert.equal(await guide.getAttribute('href'), '/items/one');
      await guide.hover();
      await page.mouse.down();
      await eventually(() => transfers.length > 0, 'the Markdown press requests its template');
      assert.deepEqual(transfers.map(row => row.path), [site.regions.templates.item]);
      assert.equal(new URL(page.url()).pathname, '/');
      await page.mouse.up();
      await page.getByTestId('item').waitFor();
      assert.ok(html(site, '/').includes(press), 'the Markdown entry selects press bytes');
    });
  } finally { await browser.close(); }
}, 10000);

async function refusedInputs(seed) {
  await drive('chromium', release, async ({page, open, transfers, arrived}) => {
    const requests = [];
    page.on('request', request => requests.push(new URL(request.url()).pathname));
    await open.focus();
    await open.dispatchEvent('keydown', {key: 'Enter'});
    await open.dispatchEvent('pointerdown', {button: 0});
    await page.keyboard.press('Space');
    await open.click({button: 'right'});
    assert.equal(transfers.length, 0, 'untrusted, secondary and stray-key inputs make no request');
    await page.evaluate(() => {
      self.blockClick = event => event.preventDefault();
      addEventListener('click', self.blockClick, {capture: true});
    });
    for (const href of ['https://example.test/items/one', '/not-a-route']) {
      await open.hover();
      await open.evaluate((anchor, value) => { anchor.href = value; }, href);
      await page.mouse.down();
      await page.mouse.move(0, 0);
      await page.mouse.up();
    }
    assert.equal(transfers.length, 0, 'outside and unresolved input makes no request');
    assert.deepEqual(requests.filter(path => path !== '/favicon.ico'), [],
      'an unresolved name never becomes a request URL');
    await page.evaluate(() => removeEventListener('click', self.blockClick, {capture: true}));
    await open.evaluate(anchor => { anchor.href = '/items/one'; });
    await open.hover();
    await page.evaluate(() => Object.defineProperty(navigator.connection, 'saveData', {value: true}));
    await page.mouse.down();
    await page.waitForTimeout(80);
    assert.equal(transfers.length, 0, 'Save-Data stops the press');
    await page.mouse.up();
    await arrived();
    assert.ok(transfers.length > 0, 'the click still loads the route');
  }, {seed});
}

test('only eligible native input starts a template and Save-Data leaves the click', () => refusedInputs());
for (const [guard, anchor, replacement, reason] of [
  ['trust', '!e.isTrusted||', '', /untrusted, secondary and stray-key inputs make no request/],
  ['primary button and Enter', "e.key!='Enter'&&e.button!=0||", '', /untrusted, secondary and stray-key inputs make no request/],
  ['same origin', 'if(a?.origin!==location.origin||', 'if(!a||', /outside and unresolved input makes no request/],
  ['resolved name', 'const name=target(a.pathname)', 'const name=target(a.pathname)||[,a.pathname]', /an unresolved name never becomes a request URL/],
  ['Save-Data', '||navigator.connection?.saveData', '', /Save-Data stops the press/],
]) {
  test('the acceptance check refuses a missing ' + guard + ' guard', () =>
    assert.rejects(() => refusedInputs({press: html => replaceOnce(html, anchor, replacement)}), reason));
}

test('trusted Enter warms one address before the click reaches the first frame', () =>
  drive('chromium', release, async ({page, open, target, requested, arrived}) => {
    await open.press('Enter');
    await arrived();
    const starts = await page.evaluate(paths => paths.map(path =>
      performance.getEntriesByName(new URL(path, location.href).href).map(entry => entry.startTime)),
    [target, release.regions.continuation]);
    assert.deepEqual(starts.map(times => times.length), [1, 1], 'one load of the template and the continuation');
    assert.ok(starts[0][0] <= starts[1][0], 'the Enter warm starts the template before the click starts the continuation');
    assert.equal(requested().length, 1);
  }));

test('an SVG use href does not select the press', () => {
  const svg = '        svg width=40 height=20\n          use href="/items/one"';
  const site = variant('svg', replaceOnce(source, openItem, svg));
  const entry = html(site, '/');
  assert.match(entry, /<use\b[^>]*href="\/items\/one"/);
  assert.ok(!entry.includes(press));
});

test('authored template marker text is presented on cold and live arrivals', async () => {
  const text = "navigation.addEventListener('navigate',regionDoor); /*route-delivery{*/ /*region.redirects*/ /*region.source*/ routeGates();deliver();release();schedule();";
  const site = variant('authored', source.replace('text "Item"', 'text ' + JSON.stringify(text)));
  await drive('chromium', site, async ({page, arrived, origin}) => {
    await page.mouse.down();
    await page.mouse.up();
    await arrived();
    assert.equal(await page.getByTestId('item').textContent(), text);
    await page.goto(new URL('/items/one', origin).href);
    assert.equal(await page.getByTestId('item').textContent(), text);
  });
}, 10000);

for (const engine of engines) {
  test(engine + ' joins an immutable template while its response is held', () => joinPress(engine, 'immutable'), 10000);
  test(engine + ' joins a no-store template while its response is held', () => joinPress(engine, 'uncacheable'), 10000);
  test(engine + ' retries a joined press that fails with 503', () => joinPress(engine, 'uncacheable', {fail: true}), 10000);
}

test('split routes carry the shared function on entry and after navigation', async () => {
  const label = 'fn label(n: number) -> string = `Count ${n} on the current page with a shared label`';
  const site = variant('shared-fn', label + '\n' + source.replace('count.toString()', '`${label(count)} / ${label(count + 1)}`'));
  const {home, item} = site.regions.templates;
  await drive('chromium', site, async ({page, open, arrived}) => {
    const shown = n => `Count ${n} on the current page with a shared label`;
    const check = async n => assert.equal(await page.getByTestId('count').textContent(), `${shown(n)} / ${shown(n + 1)}`);
    await check(0);
    await page.getByTestId('increment').click();
    await check(1);
    await open.click();
    await arrived();
    await check(1);
    await page.getByTestId('increment').click();
    await check(2);
  });
  for (const file of [home, item]) {
    assert.equal(readFileSync(join(site.out, file), 'utf8').match(/with a shared label/g)?.length, 1, file);
  }
}, 10000);

test('literal form joins the first press and restores the visited views', () => {
  assert.ok(literal.regions, 'the source is a cold deferred document');
  return joinPress('chromium', 'uncacheable', {site: literal});
}, 10000);

test('the join check refuses independent press and click fetches', () =>
  assert.rejects(() => joinPress('chromium', 'uncacheable', {seed: {press: html =>
    replaceOnce(html, 'read=(path,warmed,s)=>warmed?warmed.catch(()=>(s.throwIfAborted(),loadRegion(path))):loadRegion(path);', "read=(path,warmed)=>import(path+(warmed?'?click':''));")}}),
  /the click joins the outstanding press/), 10000);

test('the retry check refuses a joined press with no click fallback', () =>
  assert.rejects(() => joinPress('chromium', 'uncacheable', {fail: true, seed: {press: html =>
    replaceOnce(html, 'warmed?warmed.catch(()=>(s.throwIfAborted(),loadRegion(path))):loadRegion(path)', 'warmed||loadRegion(path)')}}),
  /a failed press releases one click retry/), 10000);

function manyRoutes(count, literalBuild = false) {
  // Only automatic admission splits routes whose paths are all literals.
  const site = variant('routes-' + count, manyRouteSource(source, count, literalBuild), {deferred: literalBuild ? null : true});
  const item = literalBuild ? '/items/one' : '/items/:id';
  assert.ok(site.routes.some(route => route.pattern === item), 'the press measurement publishes ' + item);
  return {...site, literal: literalBuild};
}

async function countPress(size, site, seed) {
  assert.equal(Object.keys(site.regions.templates).length, size, 'every generated route publishes');
  await drive('chromium', site, async ({page, requested, complete, arrived, transfers}) => {
    assert.equal(await page.getByTestId('retained').count(), size);
    await page.evaluate(() => {
      const stats = {closest: 0, held: 0, visibility: 0, match: 0, rows: 0, decoded: 0, ms: 0};
      self.pressWork = stats;
      const closest = Element.prototype.closest, find = Array.prototype.find;
      const checkVisibility = Element.prototype.checkVisibility;
      const decode = decodeURIComponent;
      let started;
      addEventListener('pointerdown', () => { started = performance.now(); }, {capture: true});
      addEventListener('pointerdown', () => { stats.ms = performance.now() - started; started = undefined; });
      Element.prototype.closest = function (selector) {
        // The page also finds the button a press holds. That lookup is not the router's.
        if (started !== undefined) stats[selector === 'button' ? 'held' : 'closest']++;
        return closest.call(this, selector);
      };
      Element.prototype.checkVisibility = function () {
        if (started !== undefined) stats.visibility++;
        return checkVisibility.call(this);
      };
      Array.prototype.find = function (predicate) {
        if (started === undefined) return find.call(this, predicate);
        stats.match++;
        return find.call(this, (row, i, rows) => {
          stats.rows++;
          return predicate(row, i, rows);
        });
      };
      self.decodeURIComponent = part => {
        if (started !== undefined) stats.decoded++;
        return decode(part);
      };
    });
    await page.mouse.down();
    const counts = await page.evaluate(() => self.pressWork);
    console.log(JSON.stringify({size, literal: site.literal, counts}));
    assert.equal(counts.closest, 2, 'one anchor and one hidden-ancestor lookup per admitted press');
    assert.ok(counts.held <= 1, 'at most one lookup of the held button per press');
    assert.equal(counts.visibility, 1, 'one native visibility check per admitted press');
    assert.equal(counts.match, 0, 'the resolver searches no route rows');
    assert.equal(counts.rows, 0, 'the resolver visits no route rows');
    assert.ok(counts.decoded > 0 && counts.decoded <= 3, 'one resolver pass per admitted press decodes each of 3 components once');
    await eventually(complete, 'the template completes');
    assert.equal(transfers.length, 1, 'at most one speculative fetch');
    await page.evaluate(() => {
      const key = navigation.currentEntry.key;
      self.handoffWrites = 0;
      navigation.addEventListener('currententrychange', () => {
        if (navigation.currentEntry.key === key) handoffWrites++;
      });
    });
    const handoffStarted = performance.now();
    await page.mouse.up();
    await arrived();
    const writes = await page.evaluate(() => handoffWrites);
    console.log(JSON.stringify({size, handoff:{writes, ms:performance.now()-handoffStarted}}));
    assert.equal(writes, 2, 'the first handoff writes the departing entry at most twice');
    assert.equal(requested().length, 1);
    await page.evaluate(() => history.back());
    await page.getByTestId('open').waitFor();
    await page.evaluate(() => history.forward());
    await arrived();
    assert.equal(await page.getByTestId('item').textContent(), 'Item');
  }, {seed});
}

test('8 and 64 routes obey the same per-press bounds', async () => {
  for (const literalBuild of [false, true]) {
    for (const size of [8, 64]) await countPress(size, manyRoutes(size, literalBuild));
  }
}, 20000);
test('an excess resolver pass is refused by the same bound', async () => {
  await assert.rejects(() => countPress(8, manyRoutes(8), {press: document =>
    replaceOnce(document, 'const name=target(a.pathname)', 'const name=(target(a.pathname),target(a.pathname))')}),
    /one resolver pass per admitted press/);
});
test('an extra source entry write is refused by the handoff bound', async () => {
  const site = manyRoutes(8, true);
  const capture = 'if(!again&&!regionCapture(e))return;';
  const press = text => replaceOnce(text, capture, capture+'navigation.updateCurrentEntry({state:navigation.currentEntry.getState()});');
  await assert.rejects(() => countPress(8, site, {press}), /writes the departing entry at most twice/);
});

test.skipIf(!baseline || !process.env.EXACT_ROUTE_LOADING_TIMING)(
  'the mobile lab pairs both journeys with a main against main control', async () => {
    const app = join(root, 'apps/web-fixture');
    const main = publish(app, 'timing-main', baseline);
    const lane = publish(app, 'timing-lane');
    const profile = Bun.TOML.parse(readFileSync(join(app, 'bar.toml'), 'utf8')).profiles.mobile_lab;
    const browser = await suiteBrowser('chromium', {needs: ['perf']});
    async function sample(site, [from, link, destination, ready, route], policy, warm) {
      return serve(site, async (origin, transfers) => {
        const page = await browser.newPage();
        try {
          const cdp = await page.context().newCDPSession(page);
          await cdp.send('Emulation.setDeviceMetricsOverride', {
            width: profile.viewport[0], height: profile.viewport[1], deviceScaleFactor: 1, mobile: true,
          });
          await cdp.send('Emulation.setCPUThrottlingRate', {rate: profile.cpu_slowdown});
          await cdp.send('Network.emulateNetworkConditions', {
            offline: false, latency: profile.rtt_ms, downloadThroughput: profile.down_kbps * 125,
            uploadThroughput: profile.up_kbps * 125, connectionType: 'cellular3g',
          });
          await page.goto(new URL(from, origin).href);
          const target = site.regions.templates[route];
          if (warm) {
            await page.evaluate(path => fetch(path).then(response => response.text()), target);
            assert.equal(transfers.filter(row => row.path === target).length, 1);
            transfers.length = 0;
          }
          await page.evaluate(([destination, ready]) => {
            self.firstFrame = new Promise(resolve => {
              addEventListener('click', event => {
                function frame(stamp) {
                  const node = document.querySelector('[data-testid="' + ready + '"]');
                  if (location.pathname === destination && node?.getClientRects().length &&
                    getComputedStyle(node).visibility === 'visible') {
                    requestAnimationFrame(() => resolve(stamp - event.timeStamp));
                  } else requestAnimationFrame(frame);
                }
                requestAnimationFrame(frame);
              }, {capture: true, once: true});
            });
          }, [destination, ready]);
          await page.getByTestId(link).hover();
          await page.mouse.down();
          await Bun.sleep(120);
          await page.mouse.up();
          await page.getByTestId(ready).waitFor({timeout: 7000});
          const ms = await page.evaluate(() => self.firstFrame);
          assert.ok(Number.isFinite(ms) && ms >= 0);
          return {ms, transfers: transfers.filter(row => row.path === target)
            .map(row => ({status: row.status, bytes: row.bytes}))};
        } finally { await page.context().close(); }
      }, {policy});
    }
    const journeys = [
      ['/counter', 'nav-form', '/form', 'form-page', 'form'],
      ['/form', 'nav-products', '/products', 'product-list', 'products'],
    ];
    console.log(JSON.stringify({browser: browser.browser.version(), profile, holdMs: 120}));
    try {
      for (const journey of journeys) {
        for (const [caseName, policy, warm] of [
          ['cold', 'immutable', false], ['warm', 'immutable', true],
          ['revalidating', 'validate', false], ['uncacheable', 'uncacheable', false],
        ]) {
          const results = [];
          for (let i = 0; i < 5; i++) {
            const pair = {};
            const choices = [['mainA', main], ['lane', lane], ['mainB', main]];
            for (let j = 0; j < choices.length; j++) {
              const [label, site] = choices[(i + j) % choices.length];
              pair[label] = await sample(site, journey, policy, warm);
            }
            results.push(pair);
          }
          console.log(JSON.stringify({from: journey[0], to: journey[2], caseName, results}));
        }
      }
    } finally { await browser.close(); }
  }, 240000);

test('a click uses the source template held by a press', async () => {
  const source = release.regions.templates.home;
  await drive('chromium', release, async ({page, open, arrived, transfers}) => {
    const href = await open.getAttribute('href');
    await open.evaluate(anchor => {
      anchor.href = '/';
      addEventListener('click', event => event.preventDefault(), {capture: true, once: true});
    });
    await page.mouse.down();
    await eventually(() => transfers.some(row => row.path === source), 'the press starts the source transfer');
    await page.mouse.up();
    await open.evaluate((anchor, href) => { anchor.href = href; anchor.click(); }, href);
    await arrived();
    assert.equal(transfers.filter(row => row.path === source).length, 1, 'one transfer for the pressed source');
  }, {policy: 'uncacheable'});
});

for (const development of [true, false]) {
  test(`the first navigation carries request delivery/${development ? 'development' : 'release'}`, async () => {
    const requests = [];
    const effects = Bun.serve({port:0, hostname:'127.0.0.1', fetch(request) {
      requests.push([request.method, new URL(request.url).pathname]);
      return Response.json({label:'Delivered'}, {headers:{'access-control-allow-origin':'*'}});
    }});
    const app = source.replace('component App:', `type Answer = { label: string }
source sendAnswer() -> Answer:
  url "${effects.url.origin}/answer"
  method "POST"

component App:`).replace('  state count = 0', `  state count = 0
  mutation answer as shape Answer
  action submitAnswer:
    send answer = sendAnswer()`).replace('        text "Item" testId="item"', `        text "Item" testId="item"
        button press=submitAnswer testId="send":
          text "Send"
        match answer:
          case some(received):
            text received.label testId="answer"
          case none:
            text "Waiting" testId="answer"`);
    try {
      await drive('chromium', variant('send-live', app, {dev: development}), async ({page, open, arrived}) => {
        const before = await page.evaluate(() => self.sendDocument = crypto.randomUUID());
        await open.click();
        await arrived();
        assert.equal(await page.evaluate(() => self.sendDocument), before, 'the first link keeps the session');
        assert.equal(await page.getByTestId('answer').textContent(), 'Waiting');
        await page.getByTestId('send').click();
        await eventually(async () => await page.getByTestId('answer').textContent() === 'Delivered',
          'the route renders the delivered mutation answer');
        assert.deepEqual(requests, [['POST', '/answer']], 'the browser delivers one real request');
      });
    } finally { effects.stop(true); }
  }, 15000);
}

test('an unlisted path with no fallback reaches the original 404 without warming a template', () =>
  drive('chromium', release, async ({page, open, transfers, responses}) => {
    await open.evaluate(anchor => { anchor.href = '/not-a-route'; });
    await open.click();
    await page.waitForURL('**/not-a-route');
    assert.ok(responses.some(([path, status]) => path === '/not-a-route' && status === 404));
    assert.deepEqual(transfers, []);
  }));

test('a cancelled touch scroll changes the scroll position and keeps the entry and count', () =>
  drive('chromium', variant('scroll', source.replace('        link href=path("item",',
    '        text "Before" height=400\n        link href=path("item",')), async ({page, open, target, transfers, complete}) => {
    const cdp = await page.context().newCDPSession(page);
    await cdp.send('Emulation.setTouchEmulationEnabled', {enabled: true});
    await page.evaluate(() => {
      self.cancelled = false;
      addEventListener('pointercancel', event => { cancelled = event.isTrusted; });
    });
    const box = await open.boundingBox();
    const point = {x: box.x + box.width / 2, y: box.y + box.height / 2};
    await cdp.send('Input.dispatchTouchEvent', {type: 'touchStart', touchPoints: [point]});
    await eventually(complete, 'the cancelled touch can warm its template');
    for (const distance of [30, 60, 90]) {
      await Bun.sleep(35);
      await cdp.send('Input.dispatchTouchEvent', {type: 'touchMove',
        touchPoints: [{x: point.x, y: point.y - distance}]});
    }
    await cdp.send('Input.dispatchTouchEvent', {type: 'touchEnd', touchPoints: []});
    await eventually(() => page.evaluate(() => cancelled && scrollY > 0), 'a trusted scroll cancels the touch');
    assert.equal(new URL(page.url()).pathname, '/');
    assert.equal(await page.getByTestId('count').textContent(), '0');
    assert.deepEqual(transfers.map(row => [row.path, row.search]), [[target, '']]);
  }), 10000);

test('a repeated cancelled press can use the same fresh template', () =>
  drive('chromium', release, async ({page, open, arrived, requested, complete}) => {
    await page.evaluate(() => {
      function keepEntry(event) { event.preventDefault(); }
      addEventListener('click', keepEntry, {capture: true, once: true});
    });
    await page.mouse.down();
    await eventually(complete, 'the first press fills the cache');
    await page.mouse.up();
    assert.equal(new URL(page.url()).pathname, '/');
    await open.click();
    await arrived();
    assert.equal(requested().length, 1);
  }));

test('development uses its original unsplit publication and shows the same route', async () => {
  const dev = publish(fixture, 'development', executable, {dev: true});
  if (baseline) {
    const main = publish(fixture, 'development-control', baseline, {dev: true});
    assertControlPublication('unsplit development', main.out, dev.out);
  }
  assert.ok(!html(dev, '/').includes(press));
  await drive('chromium', dev, async ({page, open, arrived, transfers}) => {
    await page.getByTestId('increment').click();
    await open.click();
    await arrived();
    assert.equal(await page.getByTestId('count').textContent(), '1');
    assert.deepEqual(transfers, []);
  });
});

for (const link of ['modified', 'target', 'download', 'current']) {
  test('a ' + link + ' link keeps its native click after warming', () =>
    drive(['modified', 'target'].includes(link) ? 'firefox' : 'chromium', release, async ({page, open, transfers, target, complete}) => {
      if (link === 'current') await open.evaluate(anchor => { anchor.href = '/#same'; });
      const modifier = process.platform === 'darwin' ? 'Meta' : 'Control';
      try {
        await page.mouse.down();
        if (link === 'current') {
          const home = release.regions.templates.home;
          await eventually(() => transfers.some(row => row.path === home), 'the current route can warm');
          await page.mouse.up();
          await page.waitForURL('**/#same');
          assert.equal(await page.getByTestId('count').textContent(), '0');
          assert.deepEqual(transfers.map(row => row.path), [home]);
        } else {
          await eventually(complete, 'the first template is cached before the click');
          if (link === 'target') await open.evaluate(anchor => { anchor.target = '_blank'; });
          if (link === 'download') await open.evaluate(anchor => { anchor.download = 'item.html'; });
          if (link === 'modified') await page.keyboard.down(modifier);
          const event = link === 'download' ? page.waitForEvent('download', {timeout: 4000}) : page.waitForEvent('popup', {timeout: 4000});
          await page.mouse.up();
          const outcome = await event;
          if (link === 'download') assert.equal(outcome.suggestedFilename(), 'item.html');
          else {
            await outcome.getByTestId('item').waitFor({timeout: 4000});
            await outcome.close();
          }
          assert.equal(new URL(page.url()).pathname, '/');
          assert.deepEqual(transfers.map(row => row.path), [target]);
        }
      } finally {
        if (link === 'modified') await page.keyboard.up(modifier);
      }
    }), 10000);
}

transferCases({records, recordDeparture, source, redirectSource, variant, drive, serve, eventually, replaceOnce, engines, release: () => release});
