// What a person does in a routed data app while its modules load or fail to, and what the page then holds.
import assert from 'node:assert/strict';
import {createHash} from 'node:crypto';
import {readFileSync} from 'node:fs';
import {join} from 'node:path';
import {policyOf, withPublicationHost} from './publication-host.mjs';

const initial = [{id: 1, title: 'Groceries'}, {id: 2, title: 'Ideas'}];
export const sites = {};

export const json = body => ({json: body, headers: {'access-control-allow-origin': '*'}});

// Serves the notes origin; `saves` collects each PATCH body and `reads` each path read.
export async function serveNotes(page, saves = [], reads = []) {
  const notes = structuredClone(initial);
  await page.route('https://notes.example/**', async route => {
    const {pathname} = new URL(route.request().url()), id = Number(pathname.split('/')[2]);
    if (route.request().method() === 'GET') reads.push(pathname);
    if (route.request().method() === 'PATCH') {
      const body = JSON.parse(route.request().postData());
      saves.push(body);
      const note = notes.find(n => n.id === id);
      note.title = body.title;
      return route.fulfill(json(note));
    }
    return route.fulfill(json(Number.isNaN(id) ? notes : notes.find(n => n.id === id)));
  });
}

// Serves the routed fixtures' origin: each item is titled by its id.
export const serveItems = (page, reads) => page.route('https://routes.example/**', route => {
  const id = new URL(route.request().url()).pathname.split('/')[2];
  reads?.push(id);
  return route.fulfill(json({id, title: 'Item ' + id}));
});

export async function openPage(browser) {
  const page = await browser.newPage();
  await page.addInitScript(() => {
    window.violations = [];
    document.addEventListener('securitypolicyviolation', e => window.violations.push(e.violatedDirective + ' ' + e.blockedURI));
  });
  const errors = [];
  page.on('pageerror', error => errors.push(error.message));
  const modules = [];
  page.on('request', request => {
    const path = new URL(request.url()).pathname;
    if (path.startsWith('/regions/')) modules.push(path);
  });
  return {page, errors, modules};
}

export const titled = (page, title) =>
  page.waitForFunction(title => document.querySelector('[data-testid=title]')?.value === title, title);
export const texted = (page, id, text) =>
  page.waitForFunction(([id, text]) => document.querySelector(`[data-testid=${id}]`)?.textContent === text, [id, text]);
export const sorted = paths => [...paths].sort();
export const noViolations = async (page, when) => assert.deepEqual(await page.evaluate(() => window.violations), [], when);

// Serves the runtime as `edit` rewrites it, under an import map that authenticates the edit and
// a policy that names the edited map.
export async function seedRuntime(page, {out, regions}, edit) {
  const original = readFileSync(join(out, regions.continuation.slice(1)), 'utf8');
  const seeded = edit(original);
  assert.notEqual(seeded, original, 'the seed changes the runtime');
  const integrity = text => 'sha256-' + createHash('sha256').update(text).digest('base64url');
  await page.route('**/*', async route => {
    const request = route.request();
    if (new URL(request.url()).pathname === regions.continuation)
      return route.fulfill({body: seeded, contentType: 'text/javascript'});
    if (request.resourceType() !== 'document') return route.fallback();
    const response = await route.fetch();
    const html = (await response.text()).replace(integrity(original), integrity(seeded));
    return route.fulfill({response, body: html, headers: {...response.headers(), 'content-security-policy': policyOf(html)}});
  });
}

// Serves each document as `edit` rewrites it, under a policy that names its edited scripts.
export async function seedDocument(page, edit) {
  await page.route('**/*', async route => {
    if (route.request().resourceType() !== 'document') return route.fallback();
    const response = await route.fetch();
    const original = await response.text(), html = edit(original);
    assert.notEqual(html, original, 'the seed changes the document');
    return route.fulfill({response, body: html, headers: {...response.headers(), 'content-security-policy': policyOf(html)}});
  });
}
export const replaceOnce = (text, anchor, by) => {
  assert.equal(text.split(anchor).length, 2, 'the seed has exactly one anchor: ' + anchor);
  return text.replace(anchor, by);
};

// Types into the detail's title while every module is held, then saves: what the field holds
// after activation and the titles saved. `seed` edits the page first.
export async function typedEarly(browser, seed) {
  let reading;
  await withPublicationHost(sites.notes.out, async origin => {
    const {page, errors} = await openPage(browser);
    const saves = [], reads = [];
    await serveNotes(page, saves, reads);
    await seed?.(page);
    let release;
    const held = new Promise(resolve => { release = resolve; });
    // The held fetch falls back to the seed's handler, which serves the seeded runtime.
    await page.route('**/regions/**', async route => { await held; await route.fallback(); });
    // A held module fetch holds the load event in some engines.
    await page.goto(`${origin}notes/1`, {waitUntil: 'domcontentloaded'});
    await page.getByTestId('title').click();
    await page.keyboard.type('Typed early');
    release();
    // The activated page reads the note it shows.
    for (let wait = 0; wait < 200 && !reads.includes('/notes/1'); wait++) await page.waitForTimeout(50);
    assert.ok(reads.includes('/notes/1'), 'the page activated');
    await page.waitForTimeout(300);
    const value = await page.getByTestId('title').inputValue();
    await page.getByTestId('save').click();
    for (let wait = 0; wait < 40 && !saves.length; wait++) await page.waitForTimeout(50);
    await page.waitForTimeout(200);
    reading = {value, saved: saves.map(s => s.title), errors, seeded: await page.evaluate(() => self.regionSeeded === 1)};
    await page.close();
  });
  return reading;
}

// On a held detail, types `A`, presses Save, then changes the title to `B`, and releases the
// modules: the titles saved and what the field holds.
export async function savedBetween(browser, seed) {
  let reading;
  await withPublicationHost(sites.notes.out, async origin => {
    const {page, errors} = await openPage(browser);
    const saves = [], reads = [];
    await serveNotes(page, saves, reads);
    await seed?.(page);
    let release;
    const held = new Promise(resolve => { release = resolve; });
    await page.route('**/regions/**', async route => { await held; await route.fallback(); });
    await page.goto(`${origin}notes/1`, {waitUntil: 'domcontentloaded'});
    await page.getByTestId('title').click();
    await page.keyboard.type('A');
    await page.getByTestId('save').click();
    await page.getByTestId('title').fill('B');
    release();
    for (let wait = 0; wait < 200 && !saves.length; wait++) await page.waitForTimeout(50);
    await page.waitForTimeout(500);
    reading = {saved: saves.map(s => s.title), value: await page.getByTestId('title').inputValue(), errors};
    await page.close();
  });
  return reading;
}

export async function clickCounts(browser, seed) {
  await withPublicationHost(sites.read.out, async origin => {
    const {page, errors} = await openPage(browser);
    await seed?.(page);
    let release;
    const held = new Promise(resolve => { release = resolve; });
    await page.route('**/regions/**', async route => { await held; await route.fallback(); });
    await page.goto(origin, {waitUntil: 'domcontentloaded'});
    const button = page.getByTestId('clear');
    const box = page.getByTestId('keep');
    const changes = page.getByTestId('changes');
    await box.click();
    await button.dblclick();
    await box.press('Space');
    await box.click();
    await button.press('Space');
    assert.equal(await changes.textContent(), '', 'the checkbox changes are still pending');
    release();
    await page.waitForFunction(() => document.querySelector('[data-testid=changes]').textContent.length === 3);
    assert.deepEqual([await changes.textContent(), await box.isChecked()], ['101', true]);
    await button.click();
    await button.press('Space');
    assert.deepEqual(errors, []);
    const counts = await page.getByTestId('clicks').textContent();
    assert.equal(counts, seed ? '00010' : '12010');
    await page.close();
  });
}

// On a held home, types `A` into the draft, presses Clear, then, when `next`, presses the
// destination field with no edit between, and releases the modules: what the draft holds after
// activation.
export async function clearedEarly(browser, seed, next = false) {
  let reading;
  await withPublicationHost(sites.read.out, async origin => {
    const {page, errors} = await openPage(browser);
    await serveItems(page);
    await seed?.(page);
    let release;
    const held = new Promise(resolve => { release = resolve; });
    await page.route('**/regions/**', async route => { await held; await route.fallback(); });
    await page.goto(origin, {waitUntil: 'domcontentloaded'});
    await page.getByTestId('draft').click();
    await page.keyboard.type('A');
    await page.getByTestId('clear').click();
    if (next) await page.getByTestId('destination').click();
    await page.getByTestId('clear').evaluate(button =>
      button.addEventListener('click', () => { window.clearReplayed = true; }, {once: true}));
    release();
    await page.waitForFunction(() => window.clearReplayed);
    reading = {value: await page.getByTestId('draft').inputValue(), errors};
    await page.close();
  });
  return reading;
}

// From `/about`, pushes `/items/a` while the item module is held, replaces the URL with
// `/people/b` and then `/about`, and releases the module: where the page is, what it draws,
// and where Back goes. A retried push reads the destination when it runs, so the field holds
// `/items/a` again by then, without a press.
export async function replacedWhileOpening(browser, seed) {
  let reading;
  const item = sites.read.regions.templates.item;
  await withPublicationHost(sites.read.out, async origin => {
    const {page, errors} = await openPage(browser);
    await serveItems(page);
    await seed?.(page);
    let release, asked;
    const held = new Promise(resolve => { release = resolve; });
    const fetching = new Promise(resolve => { asked = resolve; });
    await page.route(`**${item}`, async route => { asked(); await held; await route.fallback(); });
    await page.goto(origin);
    const to = async (url, button) => {
      await page.getByTestId('destination').fill(url);
      await page.getByTestId(button).click();
    };
    await to('/about', 'push');
    await page.waitForURL(`${origin}about`);
    await to('/items/a', 'push');
    await fetching;
    await to('/people/b', 'replaceTo');
    await page.waitForURL(`${origin}people/b`);
    await to('/about', 'replaceTo');
    await page.waitForURL(`${origin}about`);
    await page.getByTestId('destination').fill('/items/a');
    const loaded = page.waitForEvent('requestfinished', request => request.url().endsWith(item));
    release();
    await loaded;
    await page.waitForTimeout(500);
    const at = () => page.url().slice(origin.length);
    const url = at(), heading = await page.getByTestId('heading').textContent();
    await page.goBack();
    await page.waitForTimeout(300);
    reading = {url, heading, back: at(), errors};
    await page.close();
  });
  return reading;
}

// From `/about`, pushes `/items/a` while the item module is held, goes Back to `/`, and
// releases the module: where the page is, what it draws, and where Forward goes.
export async function backWhileOpening(browser, seed) {
  let reading;
  const item = sites.read.regions.templates.item;
  await withPublicationHost(sites.read.out, async origin => {
    const {page, errors} = await openPage(browser);
    await serveItems(page);
    await seed?.(page);
    let release, asked;
    const held = new Promise(resolve => { release = resolve; });
    const fetching = new Promise(resolve => { asked = resolve; });
    await page.route(`**${item}`, async route => { asked(); await held; await route.fallback(); });
    await page.goto(origin);
    await page.getByTestId('destination').fill('/about');
    await page.getByTestId('push').click();
    await page.waitForURL(`${origin}about`);
    await page.getByTestId('destination').fill('/items/a');
    await page.getByTestId('push').click();
    await fetching;
    await page.goBack();
    await page.waitForURL(origin);
    const loaded = page.waitForEvent('requestfinished', request => request.url().endsWith(item));
    release();
    await loaded;
    await page.waitForTimeout(500);
    const at = () => page.url().slice(origin.length);
    const url = at(), heading = await page.getByTestId('heading').textContent();
    await page.goForward();
    await page.waitForTimeout(300);
    reading = {url, heading, forward: at(), errors};
    await page.close();
  });
  return reading;
}

// Opens the read-only item, presses Increment while the first fetch of `module` is held and
// then refused, and presses again: the count each press leaves and the fetches of `module`.
export async function heldPress(browser, module, seed) {
  let reading;
  await withPublicationHost(sites.read.out, async origin => {
    const {page, modules, errors} = await openPage(browser);
    await serveItems(page);
    await seed?.(page);
    let pressed;
    const press = new Promise(resolve => { pressed = resolve; });
    let fetches = 0;
    await page.route(`**${module}`, async route => {
      if (fetches++ > 0) return route.continue();
      await press;
      return route.abort();
    });
    // The page reports a failed attempt once it has refused the presses held for it. Only its own
    // report has an argument; the browser reports the failed request too.
    const failed = page.waitForEvent('console', message => message.type() === 'error' && message.args().length);
    await page.goto(`${origin}items/a`, {waitUntil: 'domcontentloaded'});
    await page.getByTestId('increment').click();
    pressed();
    await failed;
    const refused = await page.getByTestId('count').textContent();
    await page.getByTestId('increment').click();
    await page.waitForFunction(() => document.querySelector('[data-testid=count]')?.textContent !== '0');
    await page.waitForTimeout(300);
    reading = {refused, landed: await page.getByTestId('count').textContent(),
      fetches: modules.filter(path => path === module).length, errors};
    await page.close();
  });
  return reading;
}

// Refuses the first fetch of `module`, then lets time pass, types or comes back online: what the
// typed field holds and the titles saved once the page activates. Only `act` moves the clock.
export async function fetchedAgain(browser, module, act, seed) {
  let reading;
  await withPublicationHost(sites.notes.out, async origin => {
    const {page, modules, errors} = await openPage(browser);
    const saves = [], title = page.getByTestId('title');
    await serveNotes(page, saves);
    await seed?.(page);
    await page.clock.install({time: 0});
    await page.clock.pauseAt(1000);
    await page.route('**' + module, route => route.abort(), {times: 1});
    const refused = page.waitForEvent('console', m => m.type() === 'error' && m.args().length > 0);
    await page.goto(`${origin}notes/1`, {waitUntil: 'domcontentloaded'});
    await refused;
    if (act === 'type') await title.fill('Typed early');
    else await title.evaluate(n => { n.value = 'Typed early'; });
    if (act === 'wait') await page.clock.runFor(500);
    if (act === 'online') await page.evaluate(() => { dispatchEvent(new Event('online')); });
    // Activation removes the import map. The data is requested before it, so a read shows nothing.
    const mapped = () => page.locator('script[type=importmap]').count();
    for (let wait = 0; wait < 60 && await mapped(); wait++) await page.waitForTimeout(50);
    const activated = !await mapped();
    await page.clock.resume();
    await page.waitForTimeout(300);
    const value = await title.inputValue();
    await page.getByTestId('save').click();
    for (let wait = 0; wait < 40 && !saves.length; wait++) await page.waitForTimeout(50);
    reading = {activated, value, saved: saves.map(s => s.title),
      fetches: modules.filter(path => path === module).length, errors};
    await page.close();
  });
  return reading;
}

// Presses a copy control and then Research while the modules are held: what each did once the page activates,
// with the browser still remembering the press (`recent`) or not, and what a new press does.
export async function heldCopy(browser, recent, seed, control = 'copy') {
  let reading;
  await withPublicationHost(sites.press.out, async origin => {
    const {page, errors} = await openPage(browser);
    await serveItems(page);
    await seed?.(page);
    await page.addInitScript(recent => {
      window.recent = recent;
      Object.defineProperty(navigator, 'userActivation', {value: {get isActive() { return window.recent; }}});
      navigator.clipboard.writeText = async text => { (window.copied ??= []).push(text); };
    }, recent);
    const warnings = [];
    page.on('console', message => message.type() === 'warning' && warnings.push(message.text()));
    const held = Promise.withResolvers();
    await page.route('**/regions/**', async route => { await held.promise; await route.fallback(); });
    await page.goto(origin, {waitUntil: 'domcontentloaded'});
    await page.getByTestId(control).click();
    await page.getByTestId('research').click();
    held.resolve();
    await texted(page, 'value', 'research');
    const copied = () => page.evaluate(() => window.copied?.length ?? 0);
    reading = {held: await copied(), count: await page.getByTestId('count').textContent(), warnings: warnings.length};
    await page.evaluate(() => { window.recent = true; });
    await page.getByTestId(control).click();
    reading.again = await copied() - reading.held;
    assert.deepEqual(errors, []);
    await page.close();
  });
  return reading;
}
export const ranHeld = reading => assert.deepEqual(reading, {held: 1, count: '1', warnings: 0, again: 1});
export const droppedHeld = reading => assert.deepEqual(reading, {held: 0, count: '1', warnings: 1, again: 1});

// Presses a control inside a row whose own press copies text, too late for the row's command: the
// count, to which the control's own press adds 100, the copies and the warnings.
export async function heldInside(browser, control, seed) {
  let reading;
  await withPublicationHost(sites.press.out, async origin => {
    const {page, errors} = await openPage(browser);
    await serveItems(page);
    await seed?.(page);
    await page.addInitScript(() => {
      Object.defineProperty(navigator, 'userActivation', {value: {isActive: false}});
      navigator.clipboard.writeText = async () => { window.copied = true; };
    });
    let warnings = 0;
    page.on('console', message => { warnings += message.type() === 'warning'; });
    const held = Promise.withResolvers();
    await page.route('**/regions/**', async route => { await held.promise; await route.fallback(); });
    await page.goto(origin, {waitUntil: 'domcontentloaded'});
    await page.getByTestId(control).click();
    await page.getByTestId('research').click();
    held.resolve();
    await texted(page, 'value', 'research');
    reading = {count: await page.getByTestId('count').textContent(), copied: await page.evaluate(() => !!window.copied), warnings};
    assert.deepEqual(errors, []);
    await page.close();
  });
  return reading;
}
export const ranInside = reading => assert.deepEqual(reading, {count: '101', copied: false, warnings: 0});

// Opens the solo view from `control` after its file is gone, and presses Add before the server says
// so: the address, the count and the documents opened.
export async function actedMeanwhile(browser, name, control, seed) {
  let reading;
  const site = sites[name], {solo} = site.regions.templates;
  await withPublicationHost(site.out, async origin => {
    const {page, errors} = await openPage(browser);
    await serveItems(page);
    await seed?.(page);
    let documents = 0;
    page.on('request', request => { documents += request.isNavigationRequest(); });
    const asked = Promise.withResolvers(), answer = Promise.withResolvers(), answered = Promise.withResolvers();
    await page.route('**' + solo, async route => {
      if (route.request().method() !== 'HEAD') return route.fulfill({status: 404});
      asked.resolve();
      await answer.promise;
      await route.fulfill({status: 404});
      answered.resolve();
    });
    await page.goto(origin);
    await page.waitForFunction(() => !!document.querySelector('[data-testid=next]').onclick);
    await page.getByTestId('research').click();
    await texted(page, 'value', 'research');
    await page.getByTestId(control).click();
    await asked.promise;
    await page.getByTestId('add').click();
    await texted(page, 'count', '101');
    answer.resolve();
    await answered.promise;
    await page.waitForTimeout(300);
    reading = {url: page.url().slice(origin.length - 1), count: await page.getByTestId('count').textContent(), documents, errors};
    await page.close();
  });
  return reading;
}
export const keptAct = reading => assert.deepEqual(reading, {url: '/research', count: '101', documents: 1, errors: []});

// Opens the solo view from `control` while its module cannot be fetched (`gone` answers 404, or a page in
// place of the script if it is 'page'): the page after that, and after
// the module is back and the control is pressed again.
export async function failedView(browser, name, control, gone, seed) {
  let reading;
  const site = sites[name], {solo} = site.regions.templates;
  await withPublicationHost(site.out, async origin => {
    const {page, errors, modules} = await openPage(browser);
    await serveItems(page);
    await seed?.(page);
    let documents = 0, lost = true;
    page.on('request', request => { documents += request.isNavigationRequest(); });
    await page.route('**' + solo, route => !lost ? route.fallback() : !gone ? route.abort() :
      route.fulfill(gone === 'page' ? {contentType: 'text/html', body: '<!doctype html>'} : {status: 404}));
    await page.goto(origin);
    await page.waitForFunction(() => !!document.querySelector('[data-testid=next]').onclick);
    await page.getByTestId('research').click();
    await texted(page, 'value', 'research');
    const count = () => page.getByTestId('count').textContent();
    const state = async () => [page.url().slice(origin.length - 1), await page.evaluate(() => navigation.currentEntry.index),
      await count(), await page.getByTestId('solo').count(), documents];
    const failed = page.waitForEvent('console', message => message.type() === 'error' && message.args().length);
    // The new document is the first request that finds the file again.
    if (gone) page.on('request', request => { if (request.isNavigationRequest()) lost = false; });
    await page.getByTestId(control).click();
    await failed;
    if (gone) await page.getByTestId('solo').waitFor({timeout: 5000}).catch(() => {});
    else await page.waitForTimeout(300);
    const after = await state();
    lost = false;
    if (!gone) {
      await page.getByTestId(control).click();
      await page.getByTestId('solo').waitFor();
    }
    reading = {after, again: await state(), asked: modules.includes(solo), errors};
    await page.close();
  });
  return reading;
}
export const failedAsStated = (reading, control, gone) => {
  // A press on Next adds one to the count when it lands.
  const landed = control === 'next' ? '2' : '1', solo = control === 'part' ? '/solo#part' : '/solo';
  const after = gone ? [solo, 2, '0', 1, 2] : ['/research', 1, '1', 0, 1];
  assert.deepEqual(reading, {after, again: gone ? after : ['/solo', 2, landed, 1, 1], asked: true, errors: []});
};

export const adoptedAgain = reading => assert.deepEqual(reading,
  {activated: true, value: 'Typed early', saved: ['Typed early'], fetches: 2, errors: []});
export const typedKept = ({value, saved, errors}) => assert.deepEqual({value, saved, errors}, {value: 'Typed early', saved: ['Typed early'], errors: []});
export const savedInOrder = reading => assert.deepEqual(reading, {saved: ['A'], value: 'B', errors: []});
export const stayedCleared = reading => assert.deepEqual(reading, {value: '', errors: []});
export const stayedReplaced = reading => assert.deepEqual(reading, {url: 'about', heading: 'About', back: '', errors: []});
export const stayedBack = reading => assert.deepEqual(reading, {url: '', heading: 'Home', forward: 'about', errors: []});
export const landedOnce = reading => assert.deepEqual(reading, {refused: '0', landed: '1', fetches: 2, errors: []});

/** Leaves the waiting item for a page whose script is loaded, says what that dropped, and opens item 2. */
export async function wentAway(page, dropped) {
  const drop = page.waitForEvent('requestfailed', {timeout: 1000}).catch(() => {});
  await page.getByTestId('leave').click();
  await drop;
  const gone = [...dropped];
  await page.getByTestId('open-2').click();
  return gone;
}

/** Opens item 1 from the list while the item's script is held, does `act`, and releases the script. */
export async function readsWhileOpening(browser, {act, seed, fail = false, hang} = {}) {
  let reading;
  const {out, regions} = sites.opening, item = regions.templates.item;
  await withPublicationHost(out, async origin => {
    const {page, errors} = await openPage(browser);
    const asked = [], dropped = [];
    let name = 'Old', release, waiting;
    const held = new Promise(resolve => { release = resolve; });
    const fetching = new Promise(resolve => { waiting = resolve; });
    const path = request => request.method() + ' ' + new URL(request.url()).pathname;
    page.on('requestfailed', request => dropped.push(path(request)));
    await page.route('https://opening.example/**', route => {
      const [, kind, id] = new URL(route.request().url()).pathname.split('/');
      asked.push(path(route.request()));
      if (route.request().method() === 'PATCH') name = 'New';
      if (id && id === hang) return;
      const reply = json({name: id ? `${name} ${kind} ${id}` : 'List'});
      return route.fulfill(fail && kind === 'items' ? {...reply, status: 503} : reply);
    });
    await seed?.(page);
    await page.route(`**${item}`, async route => { waiting(); await held; await route.fallback(); });
    await page.goto(origin);
    await texted(page, 'names', 'List');
    asked.length = 0;
    await page.getByTestId('open-1').click();
    await fetching;
    await page.evaluate(() => new Promise(resolve => setTimeout(resolve)));
    const early = [...asked];
    await act?.(page, dropped);
    const before = [...dropped], sent = asked.length;
    release();
    await page.getByTestId('item').waitFor();
    await page.waitForFunction(() => document.querySelector('[data-testid=pending]').textContent === 'false');
    reading = {early, before, late: asked.slice(sent), shown: await page.getByTestId('item').textContent(),
      url: page.url().slice(origin.length), errors};
    await page.close();
  });
  return reading;
}
