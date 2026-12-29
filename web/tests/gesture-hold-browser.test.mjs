import {expect, setDefaultTimeout, test} from 'bun:test';
import {copyFileSync, mkdirSync, mkdtempSync, rmSync, writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
import {suiteBrowser} from '../../tools/browser/launch.mjs';
import {publishedPage} from './support/browser.mjs';

setDefaultTimeout(60_000);
const app = `component App:
  state said = ""
  state tall = 60
  state shade = 1
  action note(word: string):
    said = said + word
  action grow:
    tall = 80
  action fade:
    shade = 0.5
  action settle(height: number, velocity: number):
    said = said + "h"
  action drop(x: number, y: number, s: number, vx: number, vy: number, vs: number):
    said = said + "t"
  view:
    column width=400:
      text said testId="said" height=20
      button "Grow" testId="grow" press=grow
      button "Fade" testId="fade" press=fade
      box testId="plain" width=300 height=60 gesture="swipe(right, knee=64)" swiperight=note("s") transition="translate 300ms linear":
        button "Plain" press=note("p") width=300 height=60
      box testId="knee" width=300 height=60 gesture="swipe(right, knee=64, cancel-press=knee)" swiperight=note("s"):
        button "Knee" press=note("p") width=300 height=60
      box testId="pan" width=300 height=60 gesture="pan(x)":
        button "Pan" press=note("p") width=300 height=60
      box testId="offset" width=180 height=60 translate="40px 0px" gesture="swipe(both, commit=110)"
      box testId="sheet" width=300 height=tall opacity=shade gesture="detents(height, 60, 80, 200)" heightrelease=settle
      box testId="eased" width=300 height=tall gesture="detents(height, 60, 80, 200)" heightrelease=settle transition="height 200ms linear"
      box testId="photo" width=200 height=120 opacity=shade scale=1 translate="0px 0px" transition="scale 2s linear, translate 2s linear, opacity 2s linear" gesture="photo-transform(cx=100, cy=60)" transformrelease=drop
`;

async function withPage(run, engine) {
  const folder = mkdtempSync(join(tmpdir(), 'exact-gesture-hold-'));
  let browser;
  try {
    const source = join(folder, 'app');
    mkdirSync(source);
    copyFileSync(new URL('../../apps/hello/app.json', import.meta.url), join(source, 'app.json'));
    writeFileSync(join(source, 'app.contract'), app);
    browser = await suiteBrowser(engine);
    const page = await publishedPage(source, join(folder, 'site'), browser);
    const errors = [];
    page.on('pageerror', error => errors.push(error.message));
    await page.waitForFunction(() => [...document.querySelectorAll('[data-exact-gesture]')].every(el => el.$gestureDetach));
    await run(page);
    expect(errors).toEqual([]);
  } finally {
    await browser?.close();
    rmSync(folder, {recursive: true, force: true});
  }
}
const said = page => page.getByTestId('said').textContent();
const height = (page, id) => page.getByTestId(id).evaluate(el => parseFloat(getComputedStyle(el).height));
// The browser's transitions of one element, by property.
const transitions = locator => locator.evaluate(el => el.getAnimations().map(a => a.transitionProperty).filter(Boolean).sort());

test('an unrelated update keeps the touch action of an idle sheet', () => withPage(async page => {
  const sheet = page.getByTestId('sheet');
  const press = () => page.getByRole('button', {name: 'Plain'}).click();
  const look = () => sheet.evaluate(el => [getComputedStyle(el).opacity, el.style.touchAction]);
  const touch = (await look())[1];
  expect(touch).toBeTruthy();
  await sheet.evaluate(el => {
    window.writes = 0;
    new MutationObserver(records => window.writes += records.length).observe(el, {attributeFilter: ['style']});
  });
  await press();
  expect(await said(page)).toBe('p');
  expect(await page.evaluate(() => window.writes)).toBe(0);
  await page.getByTestId('fade').click();
  expect(await look()).toEqual(['0.5', touch]);
  await page.evaluate(() => window.writes = 0);
  await press();
  expect(await page.evaluate(() => window.writes)).toBe(0);
  await sheet.evaluate(el => el.style.opacity = '0.25');
  await press();
  expect(await look()).toEqual(['0.5', touch]);
}));

for (const engine of ['chromium', 'firefox']) test(engine + ': a short move keeps the press of a button in a swipe or pan', () => withPage(async page => {
  let expected = '';
  // The third number lifts where the drag began. Only a card with `cancel-press=knee` keeps that press.
  for (const [id, dx, back, runs] of [
    ['plain', 0, 0, 'p'], ['plain', 8, 8, 'p'], ['plain', 12, 12, ''], ['plain', 12, 0, ''], ['plain', 110, 110, 's'],
    ['pan', 8, 8, 'p'], ['pan', 10, 0, ''], ['pan', 12, 12, ''],
    ['knee', 8, 8, 'p'], ['knee', 12, 12, 'p'], ['knee', 40, 40, 'p'], ['knee', 90, 0, ''], ['knee', 110, 110, 's'],
  ]) {
    const box = await page.getByTestId(id).boundingBox(), x = box.x + 40, y = box.y + 30;
    await page.mouse.move(x, y);
    await page.mouse.down();
    if (dx) await page.mouse.move(x + Math.min(dx, 8), y);
    for (const at of [dx, back]) await page.mouse.move(x + at, y);
    await page.mouse.up();
    // A second press shows that the drag's own click does not come late.
    await page.getByTestId('fade').click();
    expected += runs;
    expect(await said(page), `${id} ${dx} ${back}`).toBe(expected);
    await page.waitForFunction(id => !document.querySelector(`[data-testid=${id}]`).getAnimations().length, id);
  }
}, engine));

for (const engine of ['chromium', 'firefox']) test(engine + ': a height drag starts from the height that an action has set', () => withPage(async page => {
  await page.getByTestId('grow').click();
  for (const id of ['sheet', 'eased']) {
    await page.waitForFunction(id => getComputedStyle(document.querySelector(`[data-testid=${id}]`)).height === '80px', id);
    // The page's own transition is the only one that plays.
    await page.waitForFunction(id => !document.querySelector(`[data-testid=${id}]`).getAnimations().length, id);
    const box = await page.getByTestId(id).boundingBox(), x = box.x + 40, y = box.y + 30;
    await page.mouse.move(x, y);
    await page.mouse.down();
    await page.mouse.move(x, y + 6);
    expect(await height(page, id)).toBe(80);
    await page.mouse.move(x, y - 4);
    expect(await height(page, id)).toBe(70);
    if (id === 'sheet') {
      // An update of another style writes the whole attribute. The finger keeps the height.
      await page.getByTestId('fade').evaluate(button => button.click());
      expect(await height(page, id)).toBe(70);
      await page.mouse.move(x, y - 5);
      expect(await height(page, id)).toBe(69);
    }
    await page.mouse.up();
    await page.waitForFunction(id => !document.querySelector(`[data-testid=${id}]`).getAnimations().length, id);
  }
}, engine));

test('reduced motion returns a swipe and a sheet to rest without a CSS transition', () => withPage(async page => {
  await page.emulateMedia({reducedMotion: 'reduce'});
  for (const [id, dx, dy] of [['plain', 1, 0], ['eased', 0, 1]]) {
    const element = page.getByTestId(id), box = await element.boundingBox();
    const x = box.x + 40, y = box.y + 30;
    await page.mouse.move(x, y);
    await page.mouse.down();
    for (const delta of [6, 56]) await page.mouse.move(x + dx * delta, y + dy * delta);
    const held = await element.boundingBox();
    expect(id === 'plain' ? held.x - box.x : held.height - box.height).toBe(50);
    await page.mouse.up();
    expect(await element.boundingBox()).toEqual(box);
    expect(await element.evaluate(el => el.getAnimations().length)).toBe(0);
  }
}));

test('a hold stops the transitions of what it moves and a release restores them', () => withPage(async page => {
  // The gesture's own spring takes the card back, and no transition moves it again afterwards.
  const card = page.getByTestId('plain'), at = await card.boundingBox();
  await page.mouse.move(at.x + 40, at.y + 30);
  await page.mouse.down();
  for (const dx of [6, 30, 56]) await page.mouse.move(at.x + 40 + dx, at.y + 30);
  expect(await card.evaluate(el => parseFloat(getComputedStyle(el).translate))).toBe(50);
  await page.mouse.up();
  expect(await transitions(card)).toEqual([]);
  expect(await card.evaluate(el => el.getAnimations().length)).toBe(1);

  const photo = page.getByTestId('photo'), box = await photo.boundingBox();
  const cdp = await page.context().newCDPSession(page);
  const y = Math.round(box.y) + 60, x = Math.round(box.x);
  const touch = (type, ...xs) => cdp.send('Input.dispatchTouchEvent', {type, touchPoints: xs.map((at, id) => ({id, x: x + at, y}))});
  await touch('touchStart', 70, 130);
  await page.getByTestId('fade').evaluate(button => button.click());
  for (const apart of [10, 20, 30]) {
    await touch('touchMove', 70 - apart, 130 + apart);
    expect(await transitions(photo)).toEqual(['opacity']);
    const [wanted, shown] = await photo.evaluate(el => [el.style.scale, getComputedStyle(el).scale].map(Number));
    expect(shown).toBeCloseTo(wanted, 4);
    expect(shown).toBeGreaterThan(1);
  }
  await touch('touchEnd');
  await page.waitForFunction(() => document.querySelector('[data-testid=said]').textContent === 't');
  await photo.evaluate(el => { el.style.scale = '3'; });
  expect(await transitions(photo)).toContain('scale');
}));

test('a new swipe on the same card keeps its authored place', () => withPage(async page => {
  await page.emulateMedia({reducedMotion: 'reduce'});
  const card = page.getByTestId('offset');
  const offset = () => card.evaluate(el => parseFloat(getComputedStyle(el).translate));
  async function drag(dx) {
    const {x, y} = await card.boundingBox();
    await page.mouse.move(x + 40, y + 30);
    await page.mouse.down();
    for (const d of [6, 6 + dx]) await page.mouse.move(x + 40 + d, y + 30);
    await page.mouse.up();
  }
  expect(await offset()).toBe(40);
  await drag(100);
  expect(await offset()).toBe(150);
  await card.evaluate(el => el.setAttribute('data-exact-gesture', 'swipe(both, commit=120)'));
  expect(await offset()).toBe(150);
  await drag(-90);
  expect(await offset()).toBe(40);
  await drag(100);
  expect(await offset()).toBe(160);
}));
