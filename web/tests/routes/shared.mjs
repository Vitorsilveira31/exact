import { expect, test } from 'bun:test';
import { readFileSync } from 'node:fs';
import { join } from 'node:path';
import { decodePng } from '../../../tools/browser/png.mjs';

// Photo 2 is red and the others are green. `Twins` shows its name twice.
const source = `routes nav:
  home "/":
    photo "/photo/:id"

component App:
  action show(id: string):
    nav = push(nav, path("photo", id))
  action close:
    nav = back(nav)
  view:
    main navigationKey=\`\${top(nav).id}\` width="100%" height="100%":
      for e in stack(nav) key=e.id:
        if e.name == "home":
          column navigationKey=\`\${e.id}\` position="absolute" inset=0 background-color="#ffffff":
            scroll testId="list" width=60 height=200 overflow="auto":
              column:
                for n in ["1", "2", "3", "4", "5", "6"] key=n:
                  button press=show(n) aria-label=\`Open \${n}\` position="relative" width=60 height=60 flex-shrink=0:
                    box position="absolute" left=10 top=10 sharedElement=\`photo-\${n}\` width=40 height=40 background-color=(n == "2" ? "#ff0000" : "#00ff00")
            button "Twins" press=show("twin")
            box sharedElement="photo-twin" width=20 height=20 background-color="#0000ff"
            box sharedElement="photo-twin" width=20 height=20 background-color="#0000ff"
        if e.name == "photo":
          column navigationKey=\`\${e.id}\` position="absolute" inset=0 padding-top=20 padding-left=10 background-color="#dddddd":
            box testId="large" sharedElement=\`photo-\${e.params.id}\` width=240 height=120 background-color=(e.params.id == "2" ? "#ff0000" : "#0000ff")
            button "Close" press=close margin-top=10
            button "Next" press=show("3")
`;
const manifest = {
  'app.json': JSON.stringify({app: {id: 'dev.exact.photos', name: 'Photos'},
    web_routes: {client_shell: true, transition: 'slide'}}),
};

// The box that holds every pixel of one colour, and how many there are. A cross-fade of two equal
// colours can round by one step.
async function painted(page, colour) {
  const {data} = decodePng(await page.screenshot());
  const box = [Infinity, Infinity, -1, -1];
  let count = 0;
  for (let y = 0; y < 300; y++) for (let x = 0; x < 320; x++) {
    const at = (y * 320 + x) * 4;
    if (colour.some((value, i) => Math.abs(data[at + i] - value) > 2)) continue;
    count++;
    box[0] = Math.min(box[0], x);
    box[1] = Math.min(box[1], y);
    box[2] = Math.max(box[2], x + 1);
    box[3] = Math.max(box[3], y + 1);
  }
  return {box, count};
}
const RED = [255, 0, 0], BLUE = [0, 0, 255];
const whole = box => ({box, count: (box[2] - box[0]) * (box[3] - box[1])});
const middle = (a, b) => whole(a.map((n, i) => (n + b[i]) / 2));

export function sharedElements(build, visit, cli) {
  async function open(name, check, contract = source, edit = script => script, dev = false) {
    const {result, out} = build(name, contract, dev, manifest);
    expect(result.exitCode, result.stdout.toString()).toBe(0);
    const html = readFileSync(join(out, 'index.html'), 'utf8').replace(/ integrity="[^"]+"/, '');
    await visit(html, async (page, url) => {
      const errors = [];
      page.on('pageerror', error => errors.push(error.message));
      await page.setViewportSize({width: 320, height: 300});
      await page.emulateMedia({colorScheme: 'light', reducedMotion: 'no-preference'});
      await page.goto(url.href);
      // Hold each slide at its middle.
      await page.evaluate(() => {
        const start = document.startViewTransition.bind(document);
        document.startViewTransition = update => {
          const trip = window.trip = start(update);
          trip.ready.then(() => {
            trip.held = true;
            for (const a of document.getAnimations()) {
              a.pause();
              a.currentTime = a.effect.getTiming().duration / 2;
            }
          }, () => {});
          return trip;
        };
      });
      await check(page);
      expect(errors).toEqual([]);
    }, path => path.startsWith('/assets/session.')
      ? new Response(edit(readFileSync(join(out, path), 'utf8')), {headers: {'content-type': 'text/javascript'}})
      : undefined);
  }
  const press = (page, name) => page.getByRole('button', {name, exact: true}).press('Enter');
  const held = page => page.waitForFunction(() => window.trip?.held);
  const settle = page => page.evaluate(async () => {
    const trip = window.trip;
    window.trip = undefined;
    for (const a of document.getAnimations()) a.finish();
    await trip.finished;
    await new Promise(requestAnimationFrame);
    return document.querySelectorAll('[style*=view-transition-name],[data-exact-held]').length;
  });

  const small = [10, 70, 50, 110], large = [10, 20, 250, 140];
  for (const dev of [false, true]) test(`route slide moves a shared element between its two places (dev=${dev})`, async () => {
    await open('shared-' + dev, async page => {
      expect(await painted(page, RED)).toEqual(whole(small));
      const open = () => press(page, 'Open 2'), goBack = () => page.goBack();
      for (const [forth, back] of [
        [open, () => press(page, 'Close')], [open, goBack], [() => page.goForward(), goBack],
      ]) {
        await forth();
        await held(page);
        expect(await painted(page, RED)).toEqual(middle(small, large));
        expect(await settle(page)).toBe(0);
        expect(await painted(page, RED)).toEqual(whole(large));
        await back();
        await held(page);
        expect(await painted(page, RED)).toEqual(middle(small, large));
        expect(await settle(page)).toBe(0);
        expect(await painted(page, RED)).toEqual(whole(small));
      }

      // The page beneath also has photo 2, but the opening page does not.
      await press(page, 'Open 2');
      await held(page);
      await settle(page);
      await press(page, 'Next');
      await held(page);
      expect(await painted(page, RED)).toEqual(whole([10, 20, 160, 140]));
      expect(await settle(page)).toBe(0);
      await page.goBack();
      await held(page);
      await settle(page);

      await press(page, 'Close');
      await held(page);
      await settle(page);

      // While its row is scrolled out of view, the photo comes and goes with its page.
      await page.getByTestId('list').evaluate(async list => {
        list.scrollTop = 160;
        await new Promise(requestAnimationFrame);
        list.querySelector('[aria-label="Open 2"]').click();
      });
      for (const move of [() => {}, () => press(page, 'Close')]) {
        await move();
        await held(page);
        expect(await painted(page, RED)).toEqual(whole([170, 20, 320, 140]));
        expect(await settle(page)).toBe(0);
      }

      await press(page, 'Twins');
      await held(page);
      expect((await painted(page, BLUE)).box[2]).toBe(320);
      expect(await settle(page)).toBe(0);
    }, source, script => script, dev);
  });

  const entering = source.replace('component App:', `keyframes appear:
  from opacity=0
style Photo:
  ::view-transition-new:
    animation="appear 400ms linear both"

component App:`)
    .replace(' padding-top=20', ' class=Photo padding-top=20');

  test('route slide keeps the route blocks when capturing a shared element again', async () => {
    await open('shared-blocks', async page => {
      await press(page, 'Open 2');
      await held(page);
      expect(await page.evaluate(() => [...window.trip.types])).toEqual(['exact-enter']);
      expect(await page.evaluate(() => document.querySelectorAll('[style*=view-transition-name]').length)).toBe(1);
      expect(await settle(page)).toBe(0);
      await press(page, 'Close');
      await page.waitForFunction(() => !!window.trip);
      expect(await page.evaluate(() => window.trip.ready.then(() => true, () => false))).toBe(false);
      expect(await settle(page)).toBe(0);
    }, entering);
    await open('shared-cut', async page => {
      await press(page, 'Open 2');
      await page.waitForFunction(() => !!window.trip);
      expect(await page.evaluate(() => window.trip.ready.then(() => true, () => false))).toBe(false);
      expect(await settle(page)).toBe(0);
      expect(await painted(page, RED)).toEqual(whole(large));
    }, entering.replace('appear 400ms linear both', 'none'));
  });

  test('route slide keeps a shared element on its page when the page beneath has scrolled away', async () => {
    const flowing = source.replaceAll('position="absolute" inset=0', 'min-height=600');
    await open('shared-flow', async page => {
      await page.evaluate(async () => {
        scrollTo(0, 50);
        await new Promise(requestAnimationFrame);
        document.querySelector('[aria-label="Open 2"]').click();
      });
      await held(page);
      // The list shows the small photo 50 pixels up, and the large one slides in with its page.
      const {count} = await painted(page, RED);
      expect(count).toBe(40 * 40 + 150 * 120);
      expect(await settle(page)).toBe(0);
      expect(await painted(page, RED)).toEqual(whole(large));
    }, flowing);
  });

  test('route slide shows the open page when a shared element is interrupted', async () => {
    await open('shared-interrupted', async page => {
      const marks = () => page.evaluate(() =>
        document.querySelectorAll('[style*=view-transition-name],[data-exact-held]').length);
      // Leave between the commit of the push and its second capture.
      await page.evaluate(async () => {
        document.querySelector('[aria-label="Open 2"]').click();
        await new Promise(resolve => {
          new MutationObserver(resolve).observe(document.body,
            {subtree: true, attributeFilter: ['data-exact-held']});
        });
        document.querySelector('[data-testid=large] + button').click();
      });
      await held(page);
      await settle(page);
      expect(await marks()).toBe(0);
      expect(await painted(page, RED)).toEqual(whole(small));

      // Reduced motion shows the new page before the browser gives up the second capture.
      await page.evaluate(() => {
        const start = document.startViewTransition;
        document.startViewTransition = update => {
          const first = start(update);
          document.startViewTransition = update => {
            document.startViewTransition = start;
            first.skipTransition();
            // As in a browser, the update of a skipped transition runs in a later task.
            const {promise: finished, resolve} = Promise.withResolvers();
            return {types: new Set(), ready: Promise.resolve(), finished,
              skipTransition: () => setTimeout(() => { update(); resolve(); })};
          };
          return first;
        };
        window.shown = new Promise(resolve => matchMedia('(prefers-reduced-motion: reduce)')
          .addEventListener('change', () => resolve(!document.querySelector('[data-exact-held]')), {once: true}));
        document.querySelector('[aria-label="Open 2"]').click();
      });
      await page.locator('[data-exact-held]').waitFor({state: 'attached'});
      await page.emulateMedia({reducedMotion: 'reduce'});
      expect(await page.evaluate(() => shown)).toBe(true);
      expect(await marks()).toBe(0);
      expect(await painted(page, RED)).toEqual(whole(large));
      await press(page, 'Close');
      await page.getByTestId('large').waitFor({state: 'detached'});
      await page.emulateMedia({reducedMotion: 'no-preference'});

      // A browser can fail either capture.
      for (const last of [0, 1]) {
        await page.evaluate(last => {
          const start = document.startViewTransition;
          let calls = 0;
          document.startViewTransition = update => {
            if (calls++ < last) return start(update);
            document.startViewTransition = start;
            throw Error('capture failed');
          };
        }, last);
        await press(page, 'Open 2');
        await page.waitForURL(/photo\/2$/);
        // Without the second capture, the page still slides.
        if (last) {
          await held(page);
          await settle(page);
        }
        expect(await marks()).toBe(0);
        expect(await painted(page, RED)).toEqual(whole(large));
        await page.emulateMedia({reducedMotion: 'reduce'});
        await press(page, 'Close');
        await page.getByTestId('large').waitFor({state: 'detached'});
        expect(await marks()).toBe(0);
        await page.emulateMedia({reducedMotion: 'no-preference'});
      }
    });
  });

  test('route slide opens a page at once when a shared element is interrupted before its capture', async () => {
    await open('shared-flushed', async page => {
      const interruptions = [
        () => page.evaluate(() => document.querySelector('[aria-label="Open 2"]').click()),
        () => page.emulateMedia({reducedMotion: 'reduce'}),
      ];
      for (const interrupt of interruptions) {
        // The browser has not called the update of the first transition yet.
        await page.evaluate(() => {
          const start = document.startViewTransition;
          window.starts = 0;
          document.startViewTransition = () => {
            window.starts++;
            return {types: new Set(), ready: Promise.resolve(), finished: new Promise(() => {}), skipTransition() {}};
          };
          document.querySelector('[aria-label="Open 2"]').click();
          document.startViewTransition = update => {
            window.starts++;
            return start(update);
          };
        });
        await interrupt();
        await page.waitForURL(/photo\/2$/);
        expect(await page.evaluate(() => ({starts, marks:
          document.querySelectorAll('[style*=view-transition-name],[data-exact-held]').length})))
          .toEqual({starts: 1, marks: 0});
        expect(await painted(page, RED)).toEqual(whole(large));
        await page.emulateMedia({reducedMotion: 'reduce'});
        await press(page, 'Close');
        await page.getByTestId('large').waitFor({state: 'detached'});
        await page.emulateMedia({reducedMotion: 'no-preference'});
      }
    });
  });

  test('route slide opens a route without a page over a shared element', async () => {
    const plain = source.replace('    photo "/photo/:id"', '    photo "/photo/:id"\n    plain "/plain"')
      .replace('  action close:', '  action leave:\n    nav = push(nav, path("plain"))\n  action close:')
      .replace('            button "Next"', '            button "Plain" press=leave\n            button "Next"')
      + `        if e.name == "plain":
          box testId="plain" position="absolute" inset=0 background-color="#0000ff"
`;
    await open('shared-plain', async page => {
      await press(page, 'Open 2');
      await held(page);
      await settle(page);
      await press(page, 'Plain');
      await page.getByTestId('plain').waitFor();
      await page.evaluate(() => window.trip.finished);
      expect(await page.evaluate(() =>
        document.querySelectorAll('[style*=view-transition-name],[data-exact-held]').length)).toBe(0);
      expect((await painted(page, RED)).count).toBe(0);
      expect(await painted(page, BLUE)).toEqual(whole([0, 0, 320, 300]));
    }, plain);
  });

  test('route slide shows two photos to a build that ignores their names', async () => {
    await open('shared-ignored', async page => {
      await press(page, 'Open 2');
      await held(page);
      const {box, count} = await painted(page, RED);
      expect(box).toEqual([10, 20, 320, 140]);
      expect(count).toBeLessThan(whole(box).count);
    }, source, script => {
      const ignored = script.replaceAll('.dataset.exactShared', '.dataset.exactIgnored');
      expect(ignored).not.toBe(script);
      return ignored;
    });
  });

  test('route slide refuses a shared element that it cannot move', () => {
    const outside = source.replace('      for e in stack', '      box sharedElement="logo" width=10 height=10\n      for e in stack');
    // The calls of this component share one body, and only some are on a page.
    const both = source
      .replace('            button "Close"', '            column:\n              Large(id="8")\n              Large(id="9")\n$&')
      .replace('      for e in stack', '      column:\n        Large(id="6")\n        Large(id="7")\n$&')
      + `
component Large(id: string):
  view:
    column sharedElement=id width=240 height=120:
      text id
`;
    const still = {'app.json': JSON.stringify({app: {id: 'dev.exact.photos', name: 'Photos'}})};
    const blocksOnly = JSON.parse(manifest['app.json']);
    delete blocksOnly.web_routes.transition;
    for (const [name, contract, inputs, why] of [
      ['shared-outside', outside, manifest, 'only between two pages of a stack'],
      ['shared-both', both, manifest, 'only between two pages of a stack'],
      ['shared-blocks-only', entering, {'app.json': JSON.stringify(blocksOnly)}, 'only while pages slide'],
      ['shared-still', source, still, 'only while pages slide'],
    ]) {
      const {result, out} = build(name, contract, false, inputs);
      const check = Bun.spawnSync([cli, 'check', 'web', join(out, '../app.contract'), '--json']);
      for (const run of [check, result]) {
        expect(run.exitCode).toBe(1);
        expect(run.stdout.toString()).toContain(why);
      }
      const {range} = JSON.parse(check.stdout.toString()).findings.find(d => d.message.includes(why));
      expect(contract.slice(range.start, range.end)).toContain('sharedElement=');
    }
    // The other hosts take the same files.
    const {out} = build('shared-hosts', source, false, manifest);
    for (const host of ['web', 'ios', 'android'])
      expect(Bun.spawnSync([cli, 'check', host, join(out, '../app.contract')]).exitCode, host).toBe(0);
  });
}
