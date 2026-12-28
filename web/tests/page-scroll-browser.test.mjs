import {expect, test} from 'bun:test';
import {join} from 'node:path';
import {press, publishedPages, text} from './support/published-pages.mjs';

const {newPage, publish, published} = publishedPages();
const frames = page => page.evaluate(() => new Promise(done =>
  requestAnimationFrame(() => requestAnimationFrame(() => setTimeout(done)))));

// The rows that the page shows, the ones it holds, and what the window shows by its own numbers.
const reading = page => page.evaluate(() => {
  const root = document.querySelector('#host')?.shadowRoot ?? document;
  const list = [...root.querySelectorAll('[data-testid=rows]')].find(node => !node.closest('[inert]'));
  const rows = [...list.querySelectorAll('[data-testid=row]')].map(node => [Number(node.textContent), node.getBoundingClientRect()]);
  const shown = rows.filter(([, box]) => box.bottom > 1 && box.top < innerHeight - 1).map(([i]) => i);
  const top = list.getBoundingClientRect().top, end = Math.min(4000, Math.ceil((innerHeight - 1 - top) / 50));
  const first = Math.max(0, Math.floor((1 - top) / 50));
  return {shown, mounted: rows.length, awaited: Array.from({length: end - first}, (_, i) => first + i)};
});
const agrees = async page => {
  await frames(page);
  await frames(page);
  const {shown, mounted, awaited} = await reading(page);
  expect(shown).toEqual(awaited);
  expect(shown.length).toBeGreaterThan(0);
  expect(mounted).toBeLessThan(80);
};
const rows = (pad, height = 'estimated-item-height=30') => `list virtualized=true display="block" max-height="none" ${height} testId="rows":
  for i in range(4000) key=i:
    text \`\${i}\` height=50 testId="row"`.replaceAll('\n', '\n' + pad);

published('a list in the page keeps only the rows near the window', 'page-list', `routes nav:
  home "/" render=build
  other "/other" render=build
  notfound render=build
component App:
  state count = 0
  action follow(url: string):
    nav = go(nav, url)
  action add:
    count = count + 1
  view:
    column height="100%" navigationKey=\`\${top(nav).id}\` navigate=follow:
      for e in stack(nav) key=e.id:
        if e.name == "home":
          column navigationKey=\`\${e.id}\` position="absolute" inset=0:
            header height=40:
              link "Other" href="/other"
            scroll document flex=1 min-height=0:
              ${rows('              ')}
        if e.name == "other":
          column navigationKey=\`\${e.id}\` position="absolute" inset=0:
            scroll document flex=1 min-height=0:
              button "Add" press=add
              text \`\${count}\` testId="count"
              text "Tall" height=3000 min-height=3000
`, '/', async page => {
  await agrees(page);
  for (const y of [700, 60000, 199000, 1e9, 100000]) {
    await page.evaluate(y => scrollTo(0, y), y);
    await agrees(page);
  }
  const {shown: [row]} = await reading(page);
  await page.getByRole('link', {name: 'Other'}).click();
  await page.getByRole('button', {name: 'Add'}).waitFor();
  await frames(page);
  // The list behind is not the page now, so it neither follows the window nor moves it.
  const behind = () => page.evaluate(() => [...document.querySelectorAll('[inert] [data-testid=row]')].map(node => node.textContent));
  const held = await behind();
  for (const y of [900, 1800]) {
    await page.evaluate(y => scrollTo(0, y), y);
    await page.getByRole('button', {name: 'Add'}).evaluate(node => node.click());
    await frames(page);
    expect(await page.evaluate(() => scrollY)).toBe(y);
  }
  expect(await behind()).toEqual(held);
  await page.goBack();
  await page.waitForFunction(() => scrollY > 90000);
  await agrees(page);
  expect((await reading(page)).shown[0]).toBe(row);
});

for (const [what, name, display] of [
  ['a block box', 'page-block', '"block"'],
  ['a box whose display changes', 'page-display', '(n % 2 == 0 ? "block" : "flex")'],
]) published(`a short page in ${what} fills the window`, name, `component App:
  state n = 0
  action next:
    n = n + 1
  view:
    column height="100%" display=${display}:
      header height=40:
        button "Next" press=next
      scroll document flex=1 min-height=0 testId="page":
        text "Short"
`, '/', async page => {
  const ends = () => page.getByTestId('page').evaluate(node =>
    [node.getBoundingClientRect().bottom - innerHeight, document.documentElement.scrollHeight - innerHeight]);
  for (const height of [700, 900, 500]) {
    await page.setViewportSize({width: 600, height});
    await press(page, 'Next');
    await frames(page);
    expect(await ends()).toEqual([0, 0]);
  }
});

test('an embedded page scrolls the window from the place where the app is mounted', async () => {
  const {site} = publish('page-embed', `routes nav:
  home "/"
  other "/other"
  start "/start"
  list "/list"
component App:
  state place = 300
  state heard = ""
  state read = ""
  action hear(x: number, y: number, e: ScrollEvent):
    heard = \`\${y}\`
  action further:
    place = 700
  action last:
    place = 1000000
  action by:
    scrollBy(0, 100)
  action measure:
    read = (match scrollMetrics("page") { case some(m) => \`\${m.scrollTop} \${m.scrollTop + m.clientHeight == m.scrollHeight}\`, case none => "none" })
  action compare:
    read = (match scrollMetrics("rows") { case some(m) => \`\${m.scrollTop} \${m.scrollTop + m.clientHeight == m.scrollHeight}\`, case none => "none" })
  view:
    column height="100%":
      header height=120:
        button "Compare" press=compare
        button "Further" press=further
        button "Last" press=last
        button "By" press=by
        button "Measure" press=measure
        text \`\${heard} \${read}\` testId="said" height=20
      if top(nav).name == "home":
        scroll document id="page" scrollTop=place flex=1 min-height=0 scroll=hear:
          ${rows('          ', '')}
      if top(nav).name == "other":
        scroll document flex=1 min-height=0 testId="other":
          text "Other"
      if top(nav).name == "start":
        scroll document scrollTop=0 flex=1 min-height=0 testId="start":
          text "Start"
      if top(nav).name == "list":
        scroll document flex=1 min-height=0 testId="list":
          list id="rows" virtualized=true display="block" max-height="none" estimated-item-height=50:
            for i in range(400) key=i:
              text \`Row \${i}\` height=50
`, '--embed', '--history', 'document');
  const server = Bun.serve({hostname: '127.0.0.1', port: 0, fetch: request =>
    new URL(request.url).pathname === '/index.js' ? new Response(Bun.file(join(site, 'index.js')))
      : new Response('<!doctype html><body style="margin:0"><h1 style="margin:0;height:500px">Around</h1><div id="host"></div><footer style="height:200px">After</footer>',
        {headers: {'content-type': 'text/html'}})});
  try {
    for (const shadow of [true, false]) {
      const page = await newPage();
      await page.goto(server.url.href);
      await page.evaluate(async shadow => {
        const {mount} = await import('/index.js');
        window.view = mount(document.getElementById('host'), {shadow});
      }, shadow);
      const at = y => page.waitForFunction(y => Math.abs(scrollY - y) < 1, y, {timeout: 5000});
      const said = async words => {
        await frames(page);
        await frames(page);
        expect(await text(page, 'said')).toMatch(words);
      };
      await at(800);
      await agrees(page);
      await press(page, 'Further');
      await at(1200);
      await agrees(page);
      await press(page, 'By');
      await at(1300);
      await said(/^800 $/);
      await press(page, 'Measure');
      await said(/^800 800 false$/);
      expect(await page.locator('header').evaluate(node => node.getBoundingClientRect().top)).toBe(0);
      await page.evaluate(() => scrollTo(0, 1e9));
      await agrees(page);
      await press(page, 'Measure');
      expect(await text(page, 'said')).toMatch(/^(\d+) \1 true$/);
      // An offset past the end stops there, although the page around the app goes on.
      await press(page, 'Last');
      await frames(page);
      expect(await page.locator('#host').evaluate(node => Math.round(node.getBoundingClientRect().bottom - innerHeight))).toBe(0);
      // Above the app the page is at its start.
      await page.evaluate(() => scrollTo(0, 0));
      await said(/^0 /);
      // Another page starts with the app's top in view and leaves the heading where it is, also when
      // it says that it starts at 0.
      for (const name of ['start', 'other']) {
        await page.evaluate(name => { scrollTo(0, 200); view.navigate('/' + name); }, name);
        await page.getByTestId(name).waitFor();
        await frames(page);
        expect(await page.evaluate(() => scrollY)).toBe(200);
      }
      expect(await page.getByTestId('other').evaluate(node => node.offsetHeight + 120 - innerHeight)).toBe(0);
      await page.goBack();
      await page.evaluate(() => { scrollTo(0, 9000); view.navigate('/other'); });
      await at(500);
      // A list that follows the window has the page's offsets.
      await page.evaluate(() => view.navigate('/list'));
      await page.getByTestId('list').waitFor();
      // The route places the window in the next frame.
      await frames(page);
      await page.evaluate(() => scrollTo(0, 1500));
      await frames(page);
      await press(page, 'Compare');
      expect(await text(page, 'said')).toMatch(/1000 false$/);
      await page.evaluate(() => scrollTo(0, 1e9));
      await frames(page);
      await press(page, 'Compare');
      expect(await text(page, 'said')).toMatch(/ true$/);
      await page.close();
    }
  } finally {
    server.stop(true);
  }
}, 60000);

const said = page => page.getByTestId('said').textContent();
// Scrolls the window and waits for the frame after the one in which the scroll ends.
const settle = (page, y) => page.evaluate(y => new Promise(done => {
  addEventListener('scrollend', () => requestAnimationFrame(() => requestAnimationFrame(done)), {once: true});
  scrollTo(0, y);
}), y);

published('a list that grows with the page reports the window', 'page-list-scroll', `component App:
  state log = ""
  action hear(x: number, y: number):
    log = \`\${log} \${y}\`
  action rest:
    log = \`\${log} \${match scrollMetrics("rows") { case some(m) => "rests at " + m.scrollTop.toString(), case none => "none" }}\`
  view:
    column:
      text log testId="said" position="fixed" top=0
      list id="rows" virtualized=true display="block" max-height="none" estimated-item-height=50 scroll=hear scrollend=rest:
        for i in range(400) key=i:
          text \`\${i}\` height=50
`, '/', async page => {
  await settle(page, 40);
  expect(await said(page)).toBe(' 40 rests at 40');
  await settle(page, 1500);
  await frames(page);
  expect(await said(page)).toBe(' 40 rests at 40 1500 rests at 1500');
});

published('a page that an overlay covers reports what an action can read', 'page-inert', `component App:
  state covered = false
  state log = ""
  action read(what: string):
    log = \`\${log} \${what} \${match scrollMetrics("page") { case some(m) => m.scrollTop.toString(), case none => "none" }}\`
  action hear(x: number, y: number):
    read(\`hears \${y} reads\`)
  action rest:
    read("rests")
  action cover:
    covered = !covered
  action by:
    scrollBy("page", 0, 100)
  view:
    column height="100%":
      view position="fixed" top=0 z-index=2:
        button "Cover" press=cover
        button "By" press=by
        text log testId="said"
      column height="100%" inert=covered:
        scroll document id="page" flex=1 min-height=0 scroll=hear scrollend=rest:
          text "Tall" height=3000 min-height=3000
`, '/', async page => {
  await press(page, 'Cover');
  await settle(page, 100);
  expect(await said(page)).toBe(' hears 100 reads 100 rests 100');
  // A command still cannot move it.
  await press(page, 'By');
  await frames(page);
  expect(await page.evaluate(() => scrollY)).toBe(100);
  await press(page, 'Cover');
  await press(page, 'By');
  await page.waitForFunction(() => scrollY === 200);
});

published('a move that a scroll handler makes ends too', 'page-moves', `component App:
  state log = ""
  action hear(x: number, y: number):
    log = \`\${log} \${y}\`
    if y == 100:
      scrollBy(0, 200)
  action rest:
    log = \`\${log} rests\`
  view:
    column height="100%":
      scroll document flex=1 min-height=0 scroll=hear scrollend=rest:
        text log testId="said" position="fixed" top=0
        text "Tall" height=3000 min-height=3000
`, '/', async page => {
  await settle(page, 100);
  await page.waitForFunction(() => scrollY === 300);
  await frames(page);
  await frames(page);
  expect(await said(page)).toBe(' 100 rests 300 rests');
  await frames(page);
  expect(await said(page)).toBe(' 100 rests 300 rests');
});

published('a resize keeps the last scroll of the page it removes', 'page-resize', `type Window = { width: number }
component App:
  resource viewport = exactViewport() as shape Window
  state log = ""
  action hear(x: number, y: number):
    log = \`\${log} \${y}\`
  action rest:
    log = \`\${log} rests\`
  view:
    column height="100%":
      text log testId="said" position="fixed" top=0
      if viewport.width >= 640:
        scroll document flex=1 min-height=0 testId="page" scroll=hear scrollend=rest:
          text "Tall" height=3000 min-height=3000
`, '/', async page => {
  await page.setViewportSize({width: 800, height: 600});
  await page.getByTestId('page').waitFor();
  await frames(page);
  await page.evaluate(() => addEventListener('resize', () => scrollTo(0, 75), {once: true}));
  await page.setViewportSize({width: 480, height: 600});
  await page.getByTestId('page').waitFor({state: 'detached'});
  expect(await said(page)).toBe(' 75 rests');
});

// One component draws both lists, so the page has one node for them.
const feeds = (view, rows) => `routes nav:
  home "/" render=build
  other "/other" render=build
  notfound render=build
component App:
  state n = 0
  action more:
    n = n + 1
  action follow(url: string):
    nav = go(nav, url)
  view:
    column navigationKey=\`\${top(nav).id}\` navigate=follow:
      if top(nav).name == "home":
        column:
          link "Other" href="/other"
          button "More" press=more
          Feed(id="a", n=n)
${view}
      if top(nav).name == "other":
        text "Second" testId="second"
component Feed(id: string, n: number):
  view:
    list testId=id height=120:
      for i in range(${rows}) key=i:
        text \`\${n} \${i}\` height=30
`;
// A press that the session does not take for a gesture on a box.
const click = (page, role, name) => page.getByRole(role, {name, exact: true}).evaluate(node => node.click());
const scrollTo = (page, id, y) => page.getByTestId(id).evaluate((node, y) => { node.scrollTop = y; }, y);
const place = (page, id) => page.getByTestId(id).evaluate(node => node.scrollTop);
const leave = async page => {
  await frames(page);
  await click(page, 'link', 'Other');
  await page.getByTestId('second').waitFor();
};
const back = async page => {
  await page.goBack();
  await page.getByTestId('a').waitFor();
  await frames(page);
};

published('a wheel on one list of a component leaves the other to its restore', 'shared-restore',
  feeds('          Feed(id="b", n=n)', '3 + n * 60'), '/', async page => {
    await click(page, 'button', 'More');
    await scrollTo(page, 'a', 600);
    await scrollTo(page, 'b', 900);
    await leave(page);
    await page.reload();
    await page.getByTestId('second').waitFor();
    await back(page);
    // The lists are too short for their places until the rows come.
    await page.getByTestId('a').evaluate(node =>
      node.dispatchEvent(new WheelEvent('wheel', {bubbles: true, composed: true, deltaY: 30})));
    await click(page, 'button', 'More');
    await page.waitForFunction(() => document.querySelector('[data-testid=b]').scrollTop === 900);
    expect(await place(page, 'a')).toBe(0);
  });

published('the list of a closed dialog that is gone holds up no other list', 'shared-dialog',
  feeds(`          if n > 0:
            dialog id="d" aria-label="D":
              Feed(id="b", n=n)`, '60'), '/', async page => {
    await click(page, 'button', 'More');
    await scrollTo(page, 'a', 600);
    await leave(page);
    await page.reload();
    await page.getByTestId('second').waitFor();
    await back(page);
    expect(await place(page, 'a')).toBe(600);
    await scrollTo(page, 'a', 330);
    await leave(page);
    await back(page);
    expect(await place(page, 'a')).toBe(330);
  });

published('a wheel on one copy of the children of a component leaves the other to its restore', 'shared-children',
  feeds(`          Twice():
            Feed(id="b", n=n)
          Twice():
            text "plain"`, '3 + n * 60').replace('Feed(id="a", n=n)', 'text "Lists" testId="a"') + `component Twice:
  slot
  view:
    column:
      for i in range(2) key=i:
        children
`, '/', async page => {
    const lists = page.getByTestId('b');
    await click(page, 'button', 'More');
    await lists.evaluateAll(nodes => nodes.forEach((node, i) => { node.scrollTop = 600 + 300 * i; }));
    await leave(page);
    await page.reload();
    await page.getByTestId('second').waitFor();
    await back(page);
    await lists.first().evaluate(node =>
      node.dispatchEvent(new WheelEvent('wheel', {bubbles: true, composed: true, deltaY: 30})));
    await click(page, 'button', 'More');
    await page.waitForFunction(() => document.querySelectorAll('[data-testid=b]')[1].scrollTop === 900);
    expect(await lists.first().evaluate(node => node.scrollTop)).toBe(0);
  });
