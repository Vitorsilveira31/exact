import {afterAll, beforeAll, expect, setDefaultTimeout, test} from 'bun:test';
import {mkdtempSync, rmSync, writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {resolve} from 'node:path';
import {suiteBrowser} from '../../tools/browser/launch.mjs';
import {fixtureDeadlineMs, webPublisher} from './support/browser.mjs';

setDefaultTimeout(fixtureDeadlineMs);
const root = resolve(import.meta.dir, '../..');
const deck = `keyframes pulse:
  from scale=1
  to scale=1.1
keyframes leave:
  from opacity=1
  to opacity=0
keyframes enter:
  from opacity=0
  to opacity=1
component App:
  state log = ""
  state count = 0
  state graded = false
  state ticks = 0
  state wide = false
  state size = 300
  state spun = false
  state shown = true
  state cards = ["a"]
  state rows = ["x", "y"]
  action advance(what: string):
    log = \`\${log}\${what} \`
  action next:
    focus("next")
  action grade:
    let round = count + 1
    count = round
    graded = true
    motion("card", then=advance(\`graded\${round}\`))
  action focusNext:
    graded = true
    motion("card", then=next)
  action still:
    graded = true
    motion(transition="none")
    motion("card", then=advance("still"))
  action undo:
    graded = false
  action spin:
    spun = !spun
  action tick:
    ticks = ticks + 1
  action widen:
    wide = !wide
    motion("panel", then=advance("widened"))
  action turn:
    wide = !wide
  action widenAndFocus:
    wide = true
    focus("field")
    motion("panel", then=advance("focused"))
  action narrow:
    size = 200
  action drop:
    shown = false
    motion("leaving", then=advance("left"))
  action restore:
    shown = true
  action enter:
    cards = ["b"]
    motion("fresh", then=advance("entered"))
  action clear:
    cards = []
  action remove(name: string):
    rows = rows.filter(row => row != name)
  action nobody:
    motion("nobody", then=advance("nobody"))
  view:
    column width=600:
      button "Grade" testId="grade" press=grade
      button "Focus" testId="focus" press=focusNext
      button "Still" testId="still" press=still
      button "Undo" testId="undo" press=undo
      button "Spin" testId="spin" press=spin
      button "Tick" testId="tick" press=tick
      button "Widen" testId="widen" press=widen
      button "Turn" testId="turn" press=turn
      button "Widen and focus" testId="widen-and-focus" press=widenAndFocus
      input id="field" aria-label="Field" value="" focus=narrow
      button "Drop" testId="drop" press=drop
      button "Restore" testId="restore" press=restore
      button "Enter" testId="enter" press=enter
      button "Clear" testId="clear" press=clear
      button "Nobody" testId="nobody" press=nobody
      button "Next" id="next" testId="next"
      text log testId="log"
      text \`\${ticks}\`
      box id="card" width=40 height=40 background-color="#334455" opacity=(graded ? 0.5 : 1) translate=(graded ? "90px 0px" : "0px 0px") rotate=(spun ? "90deg" : "0deg") transition="opacity 200ms linear, translate -exact-spring(200, 20, 1), rotate 900ms linear" animation=(graded ? "pulse 1s linear infinite" : "none")
      box id="panel" width=(wide ? size : 100) height=20 background-color="#cc0000" -exact-layout-transition="400ms linear"
      if shown:
        box id="leaving" width=40 height=20 background-color="#00aa00" -exact-exit-animation="leave 300ms linear"
      for card in cards key=card:
        box id=(card == "a" ? "old" : "fresh") width=40 height=20 background-color="#0000aa" animation="enter 300ms linear"
      for name in rows key=name:
        Row(name=name, remove=remove, report=advance)
component Row(name: string, remove: action(string), report: action(string)):
  state ended = 0
  action after(what: string):
    ended = ended + 1
    report(what)
  action go:
    remove(name)
    motion("row", then=after(name))
  view:
    row:
      box id="row" width=40 height=20 background-color="#aa00aa" -exact-exit-animation="leave 300ms linear"
      button "Remove" testId=\`remove-\${name}\` press=go
`;
// Both pages of a split show a card, and the list's moves for longer.
const split = `routes nav:
  home "/" render=build:
    about "/about" render=build
  notfound render=build
component App:
  state log = ""
  state graded = false
  action advance:
    log = "opened"
  action open:
    graded = true
    nav = push(nav, "/about")
    motion("card", then=advance)
  view:
    main navigationKey=\`\${top(nav).id}\`:
      text log testId="log"
      for visit in stack(nav) key=visit.id:
        if visit.name == "home":
          column navigationKey=\`\${visit.id}\` navigationSplit=280:
            box id="card" width=40 height=40 opacity=(graded ? 0.5 : 1) transition="opacity 300ms linear"
            button "Open" testId="open" press=open
        if visit.name == "about":
          column navigationKey=\`\${visit.id}\`:
            box id="card" width=40 height=40
`;

const dir = mkdtempSync(resolve(tmpdir(), 'exact-motion-end-'));
let servers = {};
beforeAll(() => {
  writeFileSync(resolve(dir, 'app.json'), '{"app":{"id":"dev.exact.test.motion-end","name":"MotionEnd"},"host":{"web":{}}}');
  for (const [name, source] of Object.entries({deck, split})) {
    writeFileSync(resolve(dir, 'app.contract'), source);
    const built = Bun.spawnSync([webPublisher(process.env.EXACT_BIN), '--static-web', 'build', dir, '--out', resolve(dir, name)], {cwd: root});
    expect(built.exitCode, built.stdout.toString() + built.stderr.toString()).toBe(0);
  }
  servers = Object.fromEntries(['deck', 'split'].map(name => [name, Bun.serve({hostname: '127.0.0.1', port: 0, async fetch(request) {
    const {pathname} = new URL(request.url);
    const file = Bun.file(resolve(dir, name + (pathname === '/' ? '/index.html' : pathname)));
    return await file.exists() ? new Response(file) : new Response(null, {status: 404});
  }})]));
}, 60000);
afterAll(() => {
  for (const server of Object.values(servers)) server.stop(true);
  rmSync(dir, {recursive: true, force: true});
});

async function open(engine, options, app = 'deck') {
  const page = await (await suiteBrowser(engine)).newPage(options);
  page.on('pageerror', error => { throw error; });
  await page.goto(servers[app].url.href);
  await page.evaluate(() => {
    const kind = a => a.transitionProperty ?? a.animationName ?? (a.id || 'exit');
    // The finite motions on the page, each held until the test ends it.
    window.held = () => document.getAnimations()
      .filter(a => a.effect.getComputedTiming().endTime < Infinity && a.playState !== 'finished')
      .map(a => (a.pause(), {name: kind(a), motion: a}));
    window.settled = () => new Promise(done => requestAnimationFrame(() => requestAnimationFrame(done)));
  });
  await end(page);
  return page;
}
// Presses the buttons in one task, and holds what then moves.
const press = (page, ...ids) => page.evaluate(async ids => {
  for (const id of ids) document.querySelector(`[data-testid="${id}"]`).click();
  await Promise.resolve();
  return [...new Set(window.held().map(({name}) => name))].sort();
}, ids);
// Ends the named motions, or all of them, and lets the page answer.
const end = (page, ...names) => page.evaluate(async names => {
  for (const {name, motion} of window.held()) if (!names.length || names.includes(name)) motion.finish();
  await window.settled();
}, names);
const log = async page => {
  await page.evaluate(() => window.settled());
  return (await page.getByTestId('log').textContent()).trim();
};

for (const engine of (process.env.EXACT_MOTION_END_ENGINES ?? 'chromium,firefox').split(',')) {
  test(`${engine}: the last motion of an update runs its action once`, async () => {
    const page = await open(engine);
    for (const [round, order] of [['opacity', 'translate'], ['translate', 'opacity']].entries()) {
      const before = await log(page);
      expect(await press(page, 'grade')).toEqual(['opacity', 'translate']);
      await end(page, order[0]);
      // Another update leaves the card alone.
      await press(page, 'tick');
      expect(await log(page)).toBe(before);
      await end(page, order[1]);
      expect(await log(page)).toBe(`${before} graded${round + 1}`.trim());
      await press(page, 'undo');
      await end(page);
    }
    expect(await log(page)).toBe('graded1 graded2');
    // A turn that already runs, and the pulse without an end, are no part of the update.
    await press(page, 'spin');
    expect(await press(page, 'grade')).toEqual(['opacity', 'rotate', 'translate']);
    await end(page, 'opacity', 'translate');
    expect(await log(page)).toBe('graded1 graded2 graded3');
    await press(page, 'undo');
    await end(page);
    await press(page, 'focus');
    expect(await page.evaluate(() => document.activeElement.dataset.testid)).not.toBe('next');
    await end(page);
    expect(await page.evaluate(() => document.activeElement.dataset.testid)).toBe('next');
    await page.close();
  });

  test(`${engine}: a motion that another update turns around never runs its action`, async () => {
    const page = await open(engine);
    await press(page, 'grade');
    await end(page, 'opacity');
    await press(page, 'undo');
    await end(page);
    expect(await log(page)).toBe('');
    // The old transition reaches its end in the frame after the update that reversed it.
    await press(page, 'grade');
    await page.evaluate(async () => {
      const old = window.held();
      document.querySelector('[data-testid="undo"]').click();
      await Promise.resolve();
      for (const {motion} of old) motion.finish();
      await window.settled();
    });
    expect(await log(page)).toBe('');
    await end(page);
    await press(page, 'grade');
    await end(page);
    expect(await log(page)).toBe('graded3');
    await page.close();
  });

  test(`${engine}: an update takes over a motion that began in the same task`, async () => {
    const page = await open(engine);
    // The second press starts from the place where the first left the box.
    for (const [ids, after] of [
      [['widen', 'widen', 'widen'], 'widened'],
      [['grade', 'undo'], 'widened'],
      [['widen', 'turn'], 'widened'],
    ]) {
      await press(page, ...ids);
      await end(page);
      expect(await log(page), ids.join()).toBe(after);
    }
    await press(page, 'turn');
    await end(page);
    // The field moves the box as it takes the focus, before the action has named its motion.
    expect(await press(page, 'widen-and-focus')).toEqual(['exact-move']);
    await end(page);
    expect(await page.locator('#panel').evaluate(panel => panel.offsetWidth)).toBe(200);
    expect(await log(page)).toBe('widened');
    await page.close();
  });

  test(`${engine}: an update that opens a page waits for the element there`, async () => {
    const page = await open(engine, {}, 'split');
    expect(await press(page, 'open')).toEqual(['opacity']);
    expect(await log(page)).toBe('opened');
    await page.close();
  });

  test(`${engine}: an update without a motion runs its action after the turn`, async () => {
    const page = await open(engine);
    expect(await press(page, 'still')).toEqual([]);
    expect(await log(page)).toBe('still');
    // The card already has this pose.
    await press(page, 'grade');
    await press(page, 'nobody');
    expect(await log(page)).toBe('still graded1 nobody');
    await page.close();
    const calm = await open(engine, {reducedMotion: 'reduce'});
    for (const id of ['widen', 'drop']) expect(await press(calm, id)).toEqual([]);
    expect(await log(calm)).toBe('widened left');
    // A CSS transition keeps its time.
    expect(await press(calm, 'grade')).toEqual(['opacity', 'translate']);
    expect(await log(calm)).toBe('widened left');
    await end(calm);
    expect(await log(calm)).toBe('widened left graded1');
    await calm.close();
  });

  test(`${engine}: a layout change, an exit and an entrance are motions of the element`, async () => {
    const page = await open(engine);
    expect(await press(page, 'widen')).toEqual(['exact-move']);
    // The patch of another update takes the plate of the box away, and its motion goes on.
    await press(page, 'tick');
    expect(await log(page)).toBe('');
    await end(page);
    expect(await log(page)).toBe('widened');
    await press(page, 'widen');
    await press(page, 'turn');
    await end(page);
    expect(await log(page)).toBe('widened');
    // After the window has changed size, the next update puts the box at its place.
    await press(page, 'widen');
    await page.setViewportSize({width: 700, height: 700});
    await press(page, 'tick');
    expect(await log(page)).toBe('widened widened');

    expect(await press(page, 'drop')).toEqual(['exit']);
    expect(await log(page)).toBe('widened widened');
    await end(page);
    expect(await log(page)).toBe('widened widened left');
    await press(page, 'restore');
    await press(page, 'drop');
    await press(page, 'restore');
    await end(page);
    expect(await log(page)).toBe('widened widened left');

    // A row runs its action after its own update has removed it.
    expect(await press(page, 'remove-x')).toEqual(['exit']);
    expect(await log(page)).toBe('widened widened left');
    await end(page);
    expect(await log(page)).toBe('widened widened left x');

    const entrance = (await press(page, 'enter'))[0];
    expect(entrance).toMatch(/enter/);
    await press(page, 'clear');
    expect(await log(page)).toBe('widened widened left x');
    await press(page, 'enter');
    await end(page);
    expect(await log(page)).toBe('widened widened left x entered');
    await page.close();
  });
}
