import {expect, setDefaultTimeout, test} from 'bun:test';
import {copyFileSync, mkdirSync, mkdtempSync, rmSync, writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
import {suiteBrowser} from '../../tools/browser/launch.mjs';
import {publishedPage} from './support/browser.mjs';

setDefaultTimeout(60_000);
const app = `keyframes fade:
  from opacity=0
  to opacity=1
keyframes dim:
  from opacity=0.5
  to opacity=0.5
style Mark:
  animation="fade 1s linear both"
  animation-timeline="--grade"
  width=20
  height=20
component App:
  state result = "none"
  state shown = true
  state open = 0
  action good:
    result = "Good"
  action toggle:
    shown = !shown
  action settle(target: number, velocity: number):
    open = target
  view:
    column width=400:
      button "Toggle" testId="toggle" press=toggle
      text result testId="result"
      column timeline-scope="--grade":
        if shown:
          box testId="card" width=300 height=100 gesture="swipe(both, knee=64)" swiperight=good -exact-drag-timeline="--grade x":
            box testId="right" class=Mark animation-range="0px 64px":
              box testId="own" width=10 height=10 animation="dim 1s linear both"
            box testId="late" class=Mark animation="fade 1s linear 1s both" animation-range="0px 64px"
            box testId="step" class=Mark animation-range="10px 10px"
        box testId="left" class=Mark opacity=0.75 animation-range="0px -64px"
      box testId="apart" class=Mark opacity=0.75 animation-range="0px 64px"
      box testId="sheet" width=300 height=100 translate=\`0px \${open}px\` gesture="detents(translate, 0, 100)" detentrelease=settle -exact-drag-timeline="--sheet":
        box testId="behind" width=20 height=20 animation="fade 1s linear both" animation-timeline="--sheet" animation-range="0px 100px"
`;

for (const engine of ['chromium', 'firefox', 'webkit']) for (const mode of ['release', 'development']) {
  test(`${engine}/${mode}: an animation follows the drag of its card`, async () => {
    const folder = mkdtempSync(join(tmpdir(), 'exact-drag-timeline-'));
    let browser;
    try {
      const source = join(folder, 'app');
      mkdirSync(source);
      copyFileSync(new URL('../../apps/hello/app.json', import.meta.url), join(source, 'app.json'));
      writeFileSync(join(source, 'app.contract'), app);
      browser = await suiteBrowser(engine);
      const page = await publishedPage(source, join(folder, 'site'), browser, {flags: mode === 'development' ? ['--dev'] : []});
      const errors = [];
      page.on('pageerror', error => errors.push(error.message));
      const look = id => page.getByTestId(id).evaluate(el => Number(getComputedStyle(el).opacity));
      const ready = id => page.waitForFunction(id => document.querySelector(`[data-testid=${id}]`)?.$gestureDetach, id);
      // Reads the element's place and a follower's look after every callback of the same frame.
      const inOneFrame = (id, follower) => page.evaluate(([id, follower]) => new Promise(done => {
        const [box, mark] = [id, follower].map(id => document.querySelector(`[data-testid=${id}]`));
        requestAnimationFrame(() => requestAnimationFrame(() => {
          const [x, y = '0'] = getComputedStyle(box).translate.split(' ');
          done({x: parseFloat(x) || 0, y: parseFloat(y), opacity: Number(getComputedStyle(mark).opacity)});
        }));
      }), [id, follower]);
      const near = (value, wanted) => expect(Math.abs(value - wanted), `${value} is not ${wanted}`).toBeLessThan(0.02);
      const portion = value => Math.min(Math.max(value, 0), 1);
      expect(await look('right')).toBe(0);
      expect(await look('left')).toBe(0);
      await ready('card');
      await ready('sheet');
      // No drag reaches this one, so its own look shows.
      expect(await look('apart')).toBe(0.75);

      const card = await page.getByTestId('card').boundingBox();
      const [x, y] = [card.x + 100, card.y + 80];
      for (const reducedMotion of ['no-preference', 'reduce']) {
        await page.emulateMedia({reducedMotion});
        await page.mouse.move(x, y);
        await page.mouse.down();
        await page.mouse.move(x + 20, y);
        for (const finger of [44, 90, 30, -50]) {
          await page.mouse.move(x + finger, y);
          const at = await inOneFrame('card', 'right');
          expect(Math.abs(at.x)).toBeGreaterThan(5);
          near(at.opacity, portion(at.x / 64));
          near(await look('left'), portion(-at.x / 64));
          near(await look('late'), portion(at.x / 32 - 1));
          expect(await look('step')).toBe(at.x < 10 ? 0 : 1);
          expect(await look('own')).toBe(0.5);
        }
        await page.mouse.move(x, y);
        await page.mouse.up();
        await page.waitForFunction(() => getComputedStyle(document.querySelector('[data-testid=left]')).opacity === '0');
        expect(await page.getByTestId('result').textContent()).toBe('none');
      }

      // The release spring moves the sheet and what follows it in the same frames.
      await page.emulateMedia({reducedMotion: 'no-preference'});
      const sheet = await page.getByTestId('sheet').boundingBox();
      await page.mouse.move(sheet.x + 100, sheet.y + 50);
      await page.mouse.down();
      await page.mouse.move(sheet.x + 100, sheet.y + 70);
      // Past halfway, so that the sheet opens however slowly the pointer moves.
      await page.mouse.move(sheet.x + 100, sheet.y + 140);
      await page.evaluate(() => { window.seenFrames = new Promise(done => {
        const [sheet, behind] = ['sheet', 'behind'].map(id => document.querySelector(`[data-testid=${id}]`));
        const seen = [];
        // Each frame is one step of the clock, so a slow machine sees the whole spring.
        let clock = document.timeline.currentTime;
        Object.defineProperty(document.timeline, 'currentTime', {configurable: true, get: () => clock});
        const sample = () => {
          clock += 16;
          const y = parseFloat(getComputedStyle(sheet).translate.split(' ')[1] ?? '0');
          seen.push([y, Number(getComputedStyle(behind).opacity)]);
          if (sheet.getAnimations().length || seen.length < 3) requestAnimationFrame(sample);
          else {
            delete document.timeline.currentTime;
            done(seen);
          }
        };
        addEventListener('pointerup', () => queueMicrotask(() => requestAnimationFrame(sample)), {once: true});
      }); });
      await page.mouse.up();
      const seen = await page.evaluate(() => window.seenFrames);
      expect(seen.filter(([y]) => y > 60 && y < 99).length).toBeGreaterThan(3);
      for (const [y, opacity] of seen) near(opacity, portion(y / 100));
      expect(seen.at(-1)).toEqual([100, 1]);

      // Without a card nothing drives the mark outside it. A new card drives it again.
      await page.getByTestId('toggle').click();
      await page.waitForFunction(() => getComputedStyle(document.querySelector('[data-testid=left]')).opacity === '0.75');
      await page.getByTestId('toggle').click();
      await ready('card');
      expect(await look('left')).toBe(0);

      await page.mouse.move(x, y);
      await page.mouse.down();
      await page.mouse.move(x + 20, y);
      await page.mouse.move(x + 110, y);
      await page.mouse.up();
      await page.waitForFunction(() => document.querySelector('[data-testid=result]').textContent === 'Good');
      expect(errors).toEqual([]);
    } finally {
      await browser?.close();
      rmSync(folder, {recursive: true, force: true});
    }
  });
}
