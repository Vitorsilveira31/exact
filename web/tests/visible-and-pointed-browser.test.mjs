import {expect, test} from 'bun:test';
import {readdirSync} from 'node:fs';
import {join} from 'node:path';
import {press, publishedPages, text} from './support/published-pages.mjs';

const {newPage, publish, published} = publishedPages();
const frames = page => page.evaluate(() => new Promise(done =>
  requestAnimationFrame(() => requestAnimationFrame(() => setTimeout(done)))));
const shows = (page, id, value) => page.waitForFunction(([id, value]) =>
  document.querySelector(`[data-testid="${id}"]`)?.textContent === value, [id, value]);

published('an action names the elements under a point', 'point-reads', `component App:
  state one = ""
  state all = ""
  state draft = ""
  action look(x: number, y: number):
    one = (match elementFromPoint(x, y) { case some(id) => id, case none => "none" })
    all = elementsFromPoint(x, y).join(" ")
  action probe(e: PointerEvent):
    look(e.clientX, e.clientY)
  action nowhere:
    look(0 / 0, 5)
  action ask:
    showModal("ask")
  action corner:
    look(390, 300)
  view:
    column:
      column id="page" width=400 height=600 pointerdown=probe:
        row id="card" height=40:
          text "Inside" testId="inside" width=100
          text "Own" id="own" testId="own" width=100
        row height=40:
          text "Loose" testId="loose"
        scroll id="box" height=60 testId="box":
          for name in ["a", "b", "c"] key=name:
            row id=\`row-\${name}\` height=40:
              text name testId=\`cell-\${name}\`
        column:
          for name in ["d", "e"] key=name:
            row id="same" height=20:
              text name testId=\`cell-\${name}\`
        input id="style" testId="field" aria-label="Field" value=draft input=keep submit=nowhere height=30
        view position="relative" height=40 id="stack":
          text "Under" id="under" testId="under" position="absolute" top=0 left=0 width=100 height=40
          view position="absolute" top=0 left=0 width=50 height=40
          view id="glass" pointer-events="none" position="absolute" top=0 left=0 width=100 height=40
        row id="far" height=20 position="relative":
          text "Out" testId="out" position="absolute" top=100 left=0 width=60 height=20
        button "Nowhere" press=nowhere
        button "Ask" press=ask
        dialog id="ask" aria-label="Ask" width=100 height=100:
          button "Corner" press=corner
      text one testId="one"
      text all testId="all"
  action keep(value: string):
    draft = value
`, '/',
  async page => {
    const at = async (id, x = 5, y = 5) => {
      const box = await page.getByTestId(id).boundingBox();
      await page.mouse.move(box.x + x, box.y + y);
      await page.mouse.down();
      await page.mouse.up();
      return [await text(page, 'one'), await text(page, 'all')];
    };
    expect(await at('inside')).toEqual(['card', 'card page']);
    expect(await at('own')).toEqual(['own', 'own card page']);
    expect(await at('loose')).toEqual(['page', 'page']);
    expect(await at('cell-a')).toEqual(['row-a', 'row-a box page']);
    await page.getByTestId('box').evaluate(node => { node.scrollTop = 40; });
    expect(await at('box')).toEqual(['row-b', 'row-b box page']);
    // The last row is outside the box, whose clip leaves the next element at that point.
    expect(await at('box', 5, 65)).toEqual(['same', 'same page']);
    expect(await at('field')).toEqual(['style', 'style page']);
    expect(await at('under', 70)).toEqual(['under', 'under stack page']);
    expect(await at('under', 20)).toEqual(['stack', 'under stack page']);
    expect(await at('out')).toEqual(['far', 'far page']);
    await press(page, 'Nowhere');
    expect([await text(page, 'one'), await text(page, 'all')]).toEqual(['none', '']);
    await press(page, 'Ask');
    await press(page, 'Corner');
    expect([await text(page, 'one'), await text(page, 'all')], 'the backdrop belongs to its dialog').toEqual(['ask', 'ask']);
  });

published('any element reports when it comes into view and leaves it', 'visible-reads', `component App:
  state log = ""
  state cards = ["one", "two", "three"]
  state low = ""
  state near = ""
  state ratio = 0
  action seen(name: string, e: IntersectionObserverEntry):
    log = \`\${log}\${name}\${e.isIntersecting ? "+" : "-"} \`
    if name == "one":
      ratio = e.intersectionRatio
  action lower(e: IntersectionObserverEntry):
    low = \`\${low}\${e.isIntersecting ? "+" : "-"}\`
  action nearer(e: IntersectionObserverEntry):
    near = \`\${near}\${e.isIntersecting ? "+" : "-"}\`
  action clear:
    log = ""
  action drop:
    cards = ["two", "three"]
  action add:
    cards = ["two", "three", "four"]
  view:
    column:
      button "Clear" press=clear
      button "Drop" press=drop
      button "Add" press=add
      text log testId="log" height=20
      text low testId="low" height=20
      text near testId="near" height=20
      text \`\${ratio}\` testId="ratio" height=20
      scroll id="slides" testId="slides" width=200 height=50 overflow-x="scroll" overflow-y="hidden":
        row gap=20:
          for name in cards key=name:
            text name width=200 height=30 flex-shrink=0 intersect=seen(name)
      view height=2000
      text "Low" height=20 intersect=lower
      text "Near" height=20 intersect=nearer intersect-margin="0px 0px 4000px 0px"
`, '/',
  async page => {
    await shows(page, 'log', 'one+ two- three- ');
    await shows(page, 'low', '-');
    await shows(page, 'near', '+');
    await shows(page, 'ratio', '1');
    const slide = left => page.getByTestId('slides').evaluate((node, left) => { node.scrollLeft = left; }, left);
    await press(page, 'Clear');
    await slide(330);
    await shows(page, 'log', 'one- two+ three+ ');
    await press(page, 'Clear');
    await slide(0);
    await shows(page, 'log', 'one+ two- three- ');
    await page.evaluate(() => scrollTo(0, 9999));
    await shows(page, 'low', '-+');
    await page.evaluate(() => scrollTo(0, 0));
    await shows(page, 'low', '-+-');
    await press(page, 'Clear');
    await press(page, 'Drop');
    await frames(page);
    expect(await text(page, 'log'), 'the removed element in view reports nothing').toBe('two+ ');
    await press(page, 'Add');
    await shows(page, 'log', 'two+ four- ');
  });

// Counts the elements that the page's own observers watch, and the reports they deliver.
const watch = page => page.addInitScript(() => {
  const Native = IntersectionObserver, watched = new Map();
  window.reports = 0;
  window.watched = () => [...watched.values()].reduce((sum, nodes) => sum + nodes.size, 0);
  window.IntersectionObserver = class extends Native {
    constructor(run, options) {
      super((...args) => { window.reports++; run(...args); }, options);
      watched.set(this, new Set());
    }
    observe(node) { super.observe(node); watched.get(this).add(node); }
    unobserve(node) { super.unobserve(node); watched.get(this).delete(node); }
    disconnect() { super.disconnect(); watched.get(this).clear(); }
  };
});

published('a removed element is no longer observed', 'visible-removed', `component App:
  state log = ""
  state shown = true
  action seen(e: IntersectionObserverEntry):
    log = \`\${log}\${e.isIntersecting ? "+" : "-"}\`
  action toggle:
    shown = !shown
  view:
    column:
      button "Toggle" press=toggle
      text log testId="log" height=20
      if shown:
        column:
          text "One" height=20 intersect=seen
`, '/',
  async page => {
    await watch(page);
    await page.reload();
    await shows(page, 'log', '+');
    expect(await page.evaluate(() => watched())).toBe(1);
    await press(page, 'Toggle');
    await frames(page);
    expect(await page.evaluate(() => [watched(), reports])).toEqual([0, 1]);
    expect(await text(page, 'log')).toBe('+');
    await press(page, 'Toggle');
    await shows(page, 'log', '++');
    expect(await page.evaluate(() => watched())).toBe(1);
  });

published('an element is observed beside a resource', 'visible-resource', `type Note = {
  text: string,
}
source note() -> Note:
  url "https://notes.example/note"
component App:
  resource n = note() as shape Note
  state seen = "wait"
  state shown = true
  action see(e: IntersectionObserverEntry):
    seen = e.isIntersecting ? "yes" : "no"
    shown = !e.isIntersecting
  view:
    column:
      text (current(n) ? n.text : "none") testId="note"
      text seen testId="seen"
      if shown:
        text "Mark" height=20 intersect=see
`, '/',
  async page => {
    await watch(page);
    await page.route('https://notes.example/note', route => route.fulfill({
      json: {text: 'Received'}, headers: {'access-control-allow-origin': '*'}}));
    await page.reload();
    await shows(page, 'note', 'Received');
    await shows(page, 'seen', 'yes');
    await frames(page);
    expect(await text(page, 'seen')).toBe('yes');
    expect(await page.evaluate(() => watched())).toBe(0);
  });

published('a margin finds the slide in the middle of a carousel', 'visible-slide', `component App:
  state slide = 9
  action middle(i: number, e: IntersectionObserverEntry):
    if e.isIntersecting:
      slide = i
  view:
    column:
      text \`\${slide}\` testId="slide"
      scroll testId="slides" width=200 height=50 overflow-x="scroll" overflow-y="hidden":
        row:
          for i in range(4) key=i:
            text \`Slide \${i}\` width=200 height=30 flex-shrink=0 intersect=middle(i) intersect-margin="0px -50%"
`, '/',
  async page => {
    await shows(page, 'slide', '0');
    for (const i of [1, 2, 3, 2, 0]) {
      await page.getByTestId('slides').evaluate((node, left) => { node.scrollLeft = left; }, i * 200);
      await shows(page, 'slide', `${i}`);
    }
  });

published('elements in one scroller share an observer', 'visible-shared', `component App:
  state count = 0
  action seen(e: IntersectionObserverEntry):
    count = count + 1
  view:
    column:
      text \`\${count}\` testId="count"
      scroll height=100:
        for i in range(30) key=i:
          text \`Row \${i}\` height=20 intersect=seen
      for i in range(10) key=i:
        text \`Plain \${i}\` height=20 intersect=seen
`, null,
  async (page, mode, html) => {
    await page.addInitScript(() => {
      window.made = 0;
      const Native = IntersectionObserver;
      window.IntersectionObserver = class extends Native {
        constructor(...args) { super(...args); window.made++; }
      };
    });
    const server = Bun.serve({hostname: '127.0.0.1', port: 0,
      fetch: () => new Response(html, {headers: {'content-type': 'text/html'}})});
    try {
      await page.goto(server.url.href);
      await shows(page, 'count', '40');
      expect(await page.evaluate(() => window.made)).toBe(2);
    } finally {
      server.stop(true);
    }
  });

// Publishes `source` as an embed and runs `check` on a page with an empty host, for each root.
async function embedded(name, source, check) {
  const {site} = publish(name, source, '--embed');
  const module = readdirSync(site).find(name => name.endsWith('.js'));
  const server = Bun.serve({hostname: '127.0.0.1', port: 0, fetch(request) {
    const {pathname} = new URL(request.url);
    return pathname === '/' ? new Response('<!doctype html><body style="margin:0"><div id="host"></div>',
      {headers: {'content-type': 'text/html'}}) : new Response(Bun.file(join(site, pathname)));
  }});
  try {
    for (const shadow of [true, false]) {
      const page = await newPage();
      await watch(page);
      await page.goto(server.url.href);
      await page.evaluate(async ([module, shadow]) => {
        const {mount} = await import(`/${module}`);
        window.start = options => mount(document.getElementById('host'), {shadow, ...options});
      }, [module, shadow]);
      await check(page);
      await page.close();
    }
  } finally {
    server.stop(true);
  }
}

test('an embedded app reads its own elements by their authored ids', () => embedded('point-embed', `component App:
  state read = ""
  action probe:
    let one = (match elementFromPoint(20, 60) { case some(id) => id, case none => "none" })
    let all = elementsFromPoint(20, 60).join(" ")
    let box = frame("card")
    read = \`\${one}|\${all}|\${box.height}\`
  view:
    column id="page" width=300:
      button "Probe" press=probe height=30
      row id="card" height=100:
        text "Inside" height=100
      text read testId="read"
`, async page => {
  await page.evaluate(() => { start(); });
  await press(page, 'Probe');
  expect(await text(page, 'read')).toBe('card|card page|100');
}), 60000);

test('an embedded app ends its observers when it is destroyed', () => embedded('visible-embed', `component App:
  state count = 0
  action seen(e: IntersectionObserverEntry):
    count = count + 1
  view:
    column:
      text \`\${count}\` testId="count"
      text "One" height=20 intersect=seen
`, async page => {
  await page.evaluate(() => { window.view = start(); });
  await page.getByTestId('count').getByText('1').waitFor();
  expect(await page.evaluate(() => watched())).toBe(1);
  // Read in the same turn: a later report also ends an observer.
  expect(await page.evaluate(() => { view.destroy(); return watched(); })).toBe(0);
  // An app can end before its elements have their first report.
  await page.evaluate(() => start().destroy());
  await frames(page);
  expect(await page.evaluate(() => watched())).toBe(0);
}), 60000);

test('an embedded app stops following media and preferences when it is destroyed', () => embedded('preferences-embed', `type Window = {prefersContrast: string}
component App:
  resource window = exactViewport() as shape Window
  state count = 0
  action seen:
    count = count + 1
  view:
    column:
      text window.prefersContrast testId="window"
      text \`\${count}\` testId="count"
      box width=200 height=40 gesture="swipe(both, knee=64)" swiperight=seen swipeleft=seen:
        text "Card"
      video src="/clip.mp4" width=100 height=60 paused=false muted=true playbackVisibilityThreshold=0.5
`, async page => {
  await page.route('**/clip.mp4', route => route.abort());
  await page.evaluate(() => {
    window.copy = 0;
    window.asked = [];
    window.heard = [];
    const {addEventListener: add, removeEventListener: remove} = MediaQueryList.prototype, own = new Map();
    MediaQueryList.prototype.addEventListener = function(type, run, options) {
      const name = `${copy} ${this.media}`, tell = event => { heard.push(name); run.call(this, event); };
      asked.push(name);
      own.set(run, tell);
      add.call(this, type, tell, options);
    };
    MediaQueryList.prototype.removeEventListener = function(type, run, options) {
      remove.call(this, type, own.get(run) ?? run, options);
    };
  });
  const change = async (reducedMotion, contrast) => {
    await page.evaluate(() => { heard.length = 0; });
    await page.emulateMedia({reducedMotion, contrast});
    await frames(page);
    await frames(page);
    return page.evaluate(() => heard);
  };
  await change('no-preference', 'no-preference');
  // The app ends by its own call, or with the signal that its host gave, which leaves its elements in place.
  for (const [copy, end] of [[1, () => view.destroy()], [2, () => stop.abort()], [3, () => view.destroy()]]) {
    await page.evaluate(() => {
      window.copy++;
      window.stop = new AbortController();
      window.view = start({signal: stop.signal});
    });
    const followed = ['prefers-reduced-motion', 'prefers-contrast'];
    await page.waitForFunction(([copy, followed]) => watched() > 0 &&
      followed.every(query => asked.some(name => name.startsWith(`${copy} (${query}`))), [copy, followed], {timeout: 5000});
    const heard = await change('reduce', 'more');
    for (const query of followed) expect(heard.some(name => name.includes(query)), query).toBe(true);
    expect(heard.filter(name => !name.startsWith(`${copy} `))).toEqual([]);
    await page.getByTestId('window').last().getByText('more').waitFor({timeout: 5000});
    expect(await page.evaluate(`(${end})(), watched()`)).toBe(0);
    expect(await change('no-preference', 'no-preference')).toEqual([]);
  }
  // A signal that ended before the app began leaves the host as it is.
  const started = await page.evaluate(() => {
    const host = document.getElementById('host'), count = () => (host.shadowRoot ?? host).childElementCount;
    const [queries, elements] = [asked.length, count()], dead = start({signal: AbortSignal.abort()});
    return [dead.url, asked.length - queries, count() - elements];
  });
  expect(started).toEqual(['/', 0, 0]);
}), 60000);

published('a condition turns a pan off and leaves its children alone', 'pan-switch', `component App:
  state drawing = false
  state moved = 0
  state grades = 0
  state cancels = 0
  state page = 0
  state taps = 0
  state ended = ""
  action slide(dx: number, dy: number):
    ended = "sliding"
  action stop(vx: number, vy: number):
    ended = \`released \${vx}\`
  action move(dx: number, dy: number):
    let next = moved + dx
    moved = next
    if next >= 200:
      drawing = true
  action grade(vx: number, vy: number):
    grades = grades + 1
  action cancel:
    cancels = cancels + 1
  action turn(dx: number, dy: number):
    page = page + dx
  action mode:
    drawing = !drawing
    moved = 0
  action tap:
    taps = taps + 1
  view:
    column:
      column width=400 pan=turn:
        Card(drawing=drawing, tap=tap, move=move, grade=grade, cancel=cancel)
      text \`\${moved}|\${grades}|\${cancels}|\${page}|\${taps}\` testId="receipt"
      button "Mode" press=mode
      column testId="plain" height=40 pan=(drawing ? none : slide) panrelease=stop:
        text ended testId="ended"
component Card:
  props:
    drawing: bool
    tap: action
    move: action(dx: number, dy: number)
    grade: action(vx: number, vy: number)
    cancel: action
  view:
    column testId="card" height=200 pan=(drawing ? none : move) panrelease=grade pancancel=cancel:
      input testId="note" aria-label="Note" height=30
      button "Tap" press=tap height=100 width=380
`, '/',
  async page => {
    const receipt = value => shows(page, 'receipt', value);
    const mode = () => page.getByRole('button', {name:'Mode', exact:true}).press('Enter');
    const card = page.getByTestId('card');
    const {x, y} = await card.boundingBox();
    const down = async () => {
      await page.mouse.move(x + 20, y + 60);
      await page.mouse.down();
    };
    const to = dx => page.mouse.move(x + 20 + dx, y + 60);
    await page.getByTestId('note').fill('kept');
    await card.evaluate(node => { window.card = node; });

    // The change ends the drag at once. Its later moves and its lift report nothing.
    await down();
    await to(40);
    await receipt('40|0|0|0|0');
    await mode();
    await receipt('0|0|1|0|0');
    expect(await card.evaluate(node => node.hasPointerCapture(1))).toBe(false);
    // Lifted below the card, the drag has no click that the card could take for its own.
    await page.mouse.move(x + 20, y + 260);
    await page.mouse.up();
    // While the card is off, a press reaches the button and a drag belongs to the pan around it.
    await press(page, 'Tap');
    await receipt('0|0|1|0|1');
    await down();
    await to(30);
    // A pan that comes back on waits for the next contact.
    await mode();
    await to(50);
    await page.mouse.up();
    await receipt('0|0|1|50|1');

    // A contact that has not moved far enough to begin ends silently, and stays the button's.
    await down();
    await to(2);
    await mode();
    await to(60);
    await page.mouse.up();
    await mode();
    await receipt('0|0|1|50|2');

    // The action that a move runs can turn its own pan off.
    await down();
    await to(100);
    await to(210);
    await receipt('210|0|2|50|2');
    await page.mouse.up();
    await mode();
    // So can the movement of the lift itself, which then releases nothing.
    await down();
    await to(100);
    const devtools = await page.context().newCDPSession(page);
    await devtools.send('Input.dispatchMouseEvent',
      {type:'mouseReleased', x: x + 230, y: y + 60, button:'left', clickCount:1});
    await receipt('210|0|3|50|2');
    await page.mouse.up();
    await mode();

    // A drag with the pan on still ends in one release.
    await down();
    await to(40);
    await page.mouse.up();
    await receipt('40|1|3|50|2');
    expect(await page.getByTestId('note').inputValue()).toBe('kept');
    expect(await card.evaluate(node => node === window.card)).toBe(true);

    // Without `pancancel`, turning the pan off releases it with no velocity.
    const plain = await page.getByTestId('plain').boundingBox();
    await page.mouse.move(plain.x + 20, plain.y + 20);
    await page.mouse.down();
    await page.mouse.move(plain.x + 90, plain.y + 20);
    await shows(page, 'ended', 'sliding');
    await mode();
    await shows(page, 'ended', 'released 0');
    await page.mouse.up();
  });

published('a pan starts only near the side it names', 'pan-start', `component App:
  state drawer = 0
  state released = 0
  state sheet = 0
  state page = 0
  state open = false
  action pull(dx: number, dy: number):
    drawer = drawer + dx
  action settle(vx: number, vy: number):
    released = released + 1
  action lift(dx: number, dy: number):
    sheet = sheet + dy
  action turn(dx: number, dy: number):
    page = page + dx
  action flip:
    open = !open
  view:
    column width=300 pan=turn:
      column testId="ltr" height=100 touch-action="pan-y" pan=pull panrelease=settle -exact-pan-start=(open ? "auto" : "inline-start 20px"):
        text "Drawer"
      column testId="rtl" direction="rtl" height=100 pan=pull panrelease=settle -exact-pan-start="inline-start 20px":
        text "Drawer"
      column testId="sheet" height=100 pan=lift -exact-pan-start="bottom 30px":
        text "Sheet"
      column testId="hung" position="relative" margin-left=60.4 height=60 pan=pull panrelease=settle -exact-pan-start="left 20px":
        view testId="beside" position="absolute" top=0 left=-40 width=30 height=30
        view testId="below" position="absolute" top=70 left=0 width=30 height=30
      text \`\${drawer}|\${released}|\${sheet}|\${page}\` testId="receipt" margin-top=60
      button "Flip" press=flip
`, '/',
  async page => {
    const drag = async (id, x, y, dx, dy) => {
      const box = await page.getByTestId(id).boundingBox();
      box.x = Math.round(box.x);
      await page.mouse.move(box.x + x, box.y + y);
      await page.mouse.down();
      await page.mouse.move(box.x + x + dx / 2, box.y + y + dy / 2);
      await page.mouse.move(box.x + x + dx, box.y + y + dy);
      await page.mouse.up();
      return text(page, 'receipt');
    };
    // The pan continues after the pointer leaves the band. A contact outside it is the parent's.
    expect(await drag('ltr', 6, 50, 84, 0)).toBe('84|1|0|0');
    expect(await drag('ltr', 16, 50, 84, 0)).toBe('168|2|0|0');
    expect(await drag('ltr', 24, 50, 84, 0)).toBe('168|2|0|84');
    expect(await drag('ltr', 201, 50, 84, 0)).toBe('168|2|0|168');
    expect(await drag('ltr', 6, 50, 2, 0)).toBe('168|2|0|168');
    expect(await drag('rtl', 294, 50, -84, 0)).toBe('84|3|0|168');
    expect(await drag('rtl', 6, 50, 84, 0)).toBe('84|3|0|252');
    expect(await drag('sheet', 150, 80, 0, -40)).toBe('84|3|-40|252');
    expect(await drag('sheet', 150, 60, 10, -40)).toBe('84|3|-40|262');
    // A state that opens the drawer lets it close from any point.
    await press(page, 'Flip');
    expect(await drag('ltr', 201, 50, -84, 0)).toBe('0|4|-40|262');
    await press(page, 'Flip');
    expect(await drag('ltr', 201, 50, -84, 0)).toBe('0|4|-40|178');
    // A child outside the box is outside the band, and the first pixel of a box between two pixels is inside.
    expect(await drag('beside', 10, 10, 10, 0)).toBe('0|4|-40|188');
    expect(await drag('below', 10, 10, -10, 0)).toBe('0|4|-40|178');
    expect(await drag('hung', 0, 50, 84, 0)).toBe('84|5|-40|178');
    expect(await drag('hung', 10, 50, -84, 0)).toBe('0|6|-40|178');
    const ltr = await page.getByTestId('ltr').boundingBox();
    const y = ltr.y + 50;
    const touch = await page.context().newCDPSession(page);
    const send = (type, ...touchPoints) => touch.send('Input.dispatchTouchEvent', {type, touchPoints});
    for (const start of [ltr.x + 6, ltr.x + 201]) {
      await send('touchStart', {x: start, y});
      await send('touchMove', {x: start + 40, y});
      await send('touchMove', {x: start + 84, y});
      await send('touchEnd');
    }
    await shows(page, 'receipt', '84|7|-40|262');
  });
