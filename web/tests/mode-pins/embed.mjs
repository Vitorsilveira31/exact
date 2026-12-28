import { expect, test } from 'bun:test';

const plain = { compact: ['4px', 'rgb(17, 34, 51)'], roomy: ['8px', 'rgb(170, 187, 204)'] };
const dial = { compact: ['4px', 'oklch(0.3 0.1 295)'], roomy: ['8px', 'oklch(0.8 0.1 295)'] };

/** Mount an app twice, as the page around it does. `seed` changes what its module holds. */
async function mountTwice({ module, shadow, seed }) {
  let source = await (await fetch(module)).text();
  if (seed) {
    const seeded = source.replaceAll(new RegExp(seed, 'g'), '');
    if (seeded === source) throw Error('The seed changes nothing');
    source = seeded;
  }
  const { mount } = await import(URL.createObjectURL(new Blob([source], { type: 'text/javascript' })));
  document.body.innerHTML = '<section id="left"></section><section id="right"></section>';
  for (const host of document.body.children) mount(host, { shadow });
}

export function embedModeTests(publish, inBrowsers, fixtures) {
  test('an embedded app opens in its first mode, and each mount keeps its own', async () => {
    await publish('window_embed_publications');
    await inBrowsers(async browser => {
      const follows = async (name, development, shadow, seed) => {
        const page = await browser.newPage();
        try {
          page.setDefaultTimeout(10000);
          const errors = [];
          page.on('pageerror', error => errors.push(error.message));
          await page.goto(new URL('away', fixtures().server.url).href);
          await page.evaluate(mountTwice, { module: `/window-embed-${name}-${development}/index.js`, shadow, seed });
          const read = () => page.evaluate(() => ['left', 'right'].map(id => {
            const host = document.getElementById(id);
            return ['reader', 'pinned'].flatMap(id => {
              const node = (host.shadowRoot ?? host).querySelector(`[data-testid=${id}]`);
              return node ? [[getComputedStyle(node).rowGap, getComputedStyle(node).color]] : [];
            });
          }));
          const { compact, roomy } = name === 'dial' ? dial : plain;
          const mount = mode => name === 'press' ? [mode] : [mode, roomy];
          expect(await read()).toEqual([mount(compact), mount(compact)]);
          await page.locator('#left [data-testid=flip]').click();
          expect(await read()).toEqual([mount(roomy), mount(compact)]);
          await page.locator('#right [data-testid=flip]').click();
          expect(await read()).toEqual([mount(roomy), mount(roomy)]);
          if (name !== 'press') {
            await page.locator('#left [data-testid=flip]').click();
            expect(await read()).toEqual([mount(compact), mount(roomy)]);
          }
          expect(await page.evaluate(() => document.body.dataset.exactMode)).toBeUndefined();
          expect(errors).toEqual([]);
        } finally {
          await page.close();
        }
      };
      const failures = [];
      for (const name of ['press', 'turns', 'dial']) for (const development of [false, true]) for (const shadow of [true, false]) {
        await follows(name, development, shadow).catch(error => failures.push(`${name} ${development} ${shadow}: ${error.message}`));
      }
      expect(failures).toEqual([]);
      // The mount writes no first mode.
      const unwritten = 'r\\.dataset\\.exactMode="[^"]*";';
      // The rules name only what is below the app's root.
      const below = ':scope\\[data-exact-mode[^{},]*\\],';
      for (const [shadow, seed] of [[true, unwritten], [false, unwritten], [false, below]]) {
        // `expect(…).rejects` holds up the replies of the browser.
        const failure = await follows('turns', false, shadow, seed).catch(error => error.message);
        expect(failure).toContain('toEqual');
      }
    }, []);
  }, 120000);
}
