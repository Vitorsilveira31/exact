import {expect} from 'bun:test';
import {press, publishedPages} from './support/published-pages.mjs';

const {published} = publishedPages();

// Each card has a solid shadow that ends 8 pixels below it, and stands above 40 pixels of the page.
const shelf = (name, margin, indent) => `scroll testId="${name}" display="flex" flex-direction="row" gap=12 height=120 overflow-x="scroll" overflow-y="hidden" scrollbar-width="none" scroll-snap-type="x mandatory" ${margin}:
  for i in range(5) key=i:
    view width=175 height=120 flex-shrink=0 scroll-snap-align="start" background-color="#00ff00" box-shadow="0 8px 0 0 #ff0000"`
  .replaceAll(/^/gm, ' '.repeat(indent));
const margin = '-exact-scroll-clip-margin=8';
const source = `component App:
  view:
    column background-color="#ffffff":
      view height=40
${shelf('plain', '', 6)}
      view height=40 testId="afterPlain"
${shelf('wide', margin, 6)}
      view height=40 testId="afterWide"
      view height=124 flex-shrink=0 overflow="hidden":
${shelf('pane', margin, 8)}
      view height=2000 flex-shrink=0
`;

published('a shelf shows the shadows below it, and a drag there moves the page', 'scroll-clip', source, '/', async page => {
  await page.setViewportSize({width: 300, height: 600});
  const top = id => page.getByTestId(id).evaluate(node => node.getBoundingClientRect().top + scrollY);
  const at = Object.fromEntries(await Promise.all(['plain', 'afterPlain', 'afterWide'].map(async id => [id, await top(id)])));
  // The three shelves are 120 high, whatever they paint.
  expect(at).toEqual({plain: 40, afterPlain: 160, afterWide: 320});

  const shot = (await page.screenshot()).toString('base64');
  const colours = await page.evaluate(async ([shot, rows]) => {
    const image = await createImageBitmap(await (await fetch(`data:image/png;base64,${shot}`)).blob());
    const canvas = new OffscreenCanvas(image.width, image.height).getContext('2d');
    canvas.drawImage(image, 0, 0);
    return rows.map(y => [...canvas.getImageData(80, y, 1, 1).data.slice(0, 3)].map(c => c > 127 ? 1 : 0).join(''));
  }, [shot, [159, 160, 319, 320, 327, 328, 479, 483, 484]]);
  expect(colours).toEqual([
    '010', '111', // without the margin the shelf cuts the shadow
    '010', '100', '100', '111', // with it the 8 pixels show
    '010', '100', '111', // the pane around the shelf still cuts at its own edge
  ]);

  const input = await page.context().newCDPSession(page);
  const drag = async (x, y, dx, dy) => {
    await page.evaluate(() => scrollTo(0, 0));
    const touch = (type, ...touchPoints) => input.send('Input.dispatchTouchEvent', {type, touchPoints});
    await touch('touchStart', {x, y});
    for (let i = 1; i <= 10; i++) await touch('touchMove', {x: x + dx * i / 10, y: y + dy * i / 10});
    await Bun.sleep(100); // A finger that rests before it lifts does not fling.
    await touch('touchEnd');
    await page.waitForFunction(async () => {
      const read = () => [scrollY, ...[...document.querySelectorAll('[data-testid=plain],[data-testid=wide]')].map(n => n.scrollLeft)].join();
      const before = read();
      for (let i = 0; i < 20; i++) await new Promise(requestAnimationFrame);
      return before === read();
    });
    return page.evaluate(() => ({
      page: scrollY,
      plain: document.querySelector('[data-testid=plain]').scrollLeft,
      wide: document.querySelector('[data-testid=wide]').scrollLeft,
    }));
  };
  // 4 pixels below the shelf, on the shadow.
  expect(await drag(80, 324, -150, 0)).toEqual({page: 0, plain: 0, wide: 0});
  expect((await drag(80, 324, 0, -100)).page).toBeGreaterThan(50);
  // On a card, and then between two cards, a drag moves the shelf to the same places as without the margin.
  await drag(80, 100, -150, 0);
  expect(await drag(80, 260, -150, 0)).toEqual({page: 0, plain: 187, wide: 187});
  await drag(181, 100, -150, 0);
  expect(await drag(181, 260, -150, 0)).toEqual({page: 0, plain: 374, wide: 374});
  // Seed: a shelf that took the pointer in its whole box would move from the shadow below it.
  await page.getByTestId('wide').evaluate(node => { node.scrollLeft = 0; node.style.pointerEvents = 'auto'; });
  expect((await drag(80, 324, -150, 0)).wide).toBe(187);
});

// A snap would rest each shelf past its padding.
const loose = (...of) => shelf(...of).replace('scroll-snap-type="x mandatory" ', '');
const padded = 'padding-left=16 padding-right=30 -exact-scroll-clip-margin=8';
published('a shelf takes the pointer in all of its own box and nowhere else', 'scroll-clip-hits', `component App:
  state open = false
  action show:
    open = !open
  view:
    column:
      button "Show" press=show
${loose('ltr', padded, 6)}
${loose('rtl', `direction="rtl" ${padded}`, 6)}
      if open:
${loose('late', padded, 8)}
`, '/', async page => {
  await page.setViewportSize({width: 300, height: 600});
  await press(page, 'Show');
  await page.getByTestId('late').waitFor();
  const hits = await page.evaluate(() => ['ltr', 'rtl', 'late'].map(id => {
    const shelf = document.querySelector(`[data-testid=${id}]`), {left, width} = shelf.getBoundingClientRect();
    const {top} = shelf.firstElementChild.getBoundingClientRect();
    const end = (shelf.scrollWidth - shelf.clientWidth) * (id === 'rtl' ? -1 : 1);
    let missed = 0, outside = 0;
    for (const at of [0, end]) {
      shelf.scrollLeft = at;
      for (let x = 1; x < width; x += 3) {
        const on = y => document.elementFromPoint(left + x, top + y)?.closest('[data-testid]') === shelf;
        missed += [1, 60, 118].filter(y => !on(y)).length;
        outside += [-4, 124].filter(on).length;
      }
    }
    return {id, height: shelf.offsetHeight, missed, outside};
  }));
  expect(hits).toEqual(['ltr', 'rtl', 'late'].map(id => ({id, height: 136, missed: 0, outside: 0})));
});
