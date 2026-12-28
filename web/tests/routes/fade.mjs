import { expect, test } from 'bun:test';
import { readFileSync } from 'node:fs';
import { join } from 'node:path';
import { decodePng } from '../../../tools/browser/png.mjs';

const source = `routes nav:
  tab home "/":
    detail "/detail/:id" ?q: string = ""
    card "/card" modal
  tab find "/find"

component App:
  state count = 0
  action show(url: string):
    nav = push(nav, url)
  action swap(url: string):
    nav = replace(nav, url)
  action close:
    nav = back(nav)
  action pick(name: string):
    nav = select(nav, name)
  action both(url: string):
    count = count + 1
    nav = push(nav, url)
  view:
    main navigationKey=top(nav).id.toString() width="100%" height="100%":
      for tab in nav.tabs key=tab.name:
        column role="tabpanel" id=\`panel-\${tab.name}\` inert=(tab.name != nav.tab) position="absolute" inset=0:
          for entry in tab.stack key=entry.id:
            column navigationKey=entry.id.toString() position="absolute" inset=0 background-color=(entry.name == "home" ? "#0000ff" : entry.name == "detail" && entry.params.id == "2" ? "#00ff00" : "#ff0000"):
              h1 entry.name
              if entry.name == "home":
                button "Push" press=show("/detail/1")
                button "Count" press=both("/detail/1")
                button "Card" press=show("/card")
                link "Link" href="/detail/1"
                link "Tally" href="/detail/1" press=both("/detail/1")
              else:
                button "Replace" press=swap("/detail/2")
                button "Filter" press=swap("/detail/2?q=a")
                button "Return" press=close
                input aria-label="Name"
      row role="tablist" position="absolute" left=0 bottom=0:
        for tab in nav.tabs key=tab.name:
          button role="tab" aria-selected=(tab.name == nav.tab) aria-controls=\`panel-\${tab.name}\` press=pick(tab.name):
            text (tab.name == "home" ? "Home" : "Find")
`;
const blue = [0,0,255], red = [255,0,0], green = [0,255,0];
const settings = web_routes => ({
  'app.json': JSON.stringify({app:{id:'dev.exact.pages',name:'Pages'},web_routes}),
});
const fade = {client_shell:true,transition:'fade'};

export function routeFades(build, visit) {
  function publish(name, text) {
    const {result,out} = build('fade-'+name, text, false, settings(fade));
    expect(result.exitCode, result.stdout.toString()).toBe(0);
    return out;
  }

  // Each change stops halfway. `half` returns the colour of a pixel without content, or null when
  // the page changed at once.
  async function open(out, check) {
    await visit(readFileSync(join(out,'index.html'),'utf8'), async (page,url) => {
      await page.setViewportSize({width:400,height:400});
      await page.emulateMedia({reducedMotion:'no-preference'});
      await page.addInitScript(() => {
        window.trips = [];
        const start = document.startViewTransition;
        document.startViewTransition = function(update) {
          const trip = start.call(document, () => {
            trip.leftAt = scrollY;
            return update();
          });
          trips.push(trip);
          trip.halfway = trip.ready.then(() => {
            const moves = document.getAnimations();
            for (const a of moves) {
              a.pause();
              a.currentTime = a.effect.getTiming().duration / 2;
            }
            return moves.map(a => a.effect.getTiming().duration);
          }, () => null);
          return trip;
        };
      });
      await page.goto(url.href);
      await page.getByRole('button',{name:'Push'}).waitFor();
      async function half(move, arrived) {
        const count = await page.evaluate(() => trips.length);
        await move();
        // A press that waits for a view captures again once the view is there.
        await arrived?.waitFor();
        await page.waitForFunction(count => trips.length > count, count);
        const moves = await page.evaluate(() => trips.at(-1).halfway);
        if (!moves) return null;
        expect(moves).toEqual([200]);
        const {data} = decodePng(await page.screenshot({clip:{x:page.viewportSize().width-1,y:399,width:1,height:1}}));
        return [...data.slice(0,3)];
      }
      const finish = () => page.evaluate(async () => {
        for (const a of document.getAnimations()) a.finish();
        await trips.at(-1).finished;
        // A name that stayed would leave the next page out of its picture.
        if (document.documentElement.style.viewTransitionName) throw Error('The root keeps its name');
      });
      await check(page, half, finish);
    }, path => /^.(assets|regions).*/.test(path) ? new Response(Bun.file(join(out,path)),
      {headers:{'content-type':path.endsWith('.js') ? 'text/javascript' : 'application/octet-stream'}}) : undefined);
  }
  const button = (page, name) => () => page.locator('button:not([inert] *)',{hasText:name}).click();
  // `ease` is at 80% after half the time.
  function mixed(pixel, from, to) {
    expect(pixel).not.toBeNull();
    pixel.forEach((c, i) => expect(Math.abs(c - from[i]*.2 - to[i]*.8), `${pixel}`).toBeLessThan(8));
  }

  test('route fade shows both pages on every visit', async () => {
    await open(publish('visits', source), async (page, half, finish) => {
      const go = name => button(page, name);
      for (const [move, from, to] of [
        [go('Push'), blue, red],
        [go('Replace'), red, green],
        [go('Filter')],
        [go('Return'), green, blue],
        [() => page.goForward(), blue, green],
        [() => page.goBack(), green, blue],
        [go('Find'), blue, red],
        [go('Home'), red, blue],
        [go('Count'), blue, red],
        [() => page.goBack(), red, blue],
        [() => page.getByRole('link',{name:'Link'}).click(), blue, red],
        [go('Return'), red, blue],
        [() => page.getByRole('link',{name:'Tally'}).click(), blue, red],
        [go('Return'), red, blue],
      ]) {
        const pixel = await half(move);
        // A new query keeps the page.
        if (from) mixed(pixel, from, to);
        else expect(pixel).toBeNull();
        await finish();
      }
      // The page stays and nothing fades.
      expect(await half(go('Home'))).toBeNull();
      const card = await half(go('Card'));
      expect(card).not.toBeNull();
      await finish();
      expect(await page.getByRole('dialog').count()).toBe(1);
      expect(await half(() => page.keyboard.press('Escape'))).not.toBeNull();
      await finish();
      expect(await page.getByRole('dialog').count()).toBe(0);

      const count = await page.evaluate(() => trips.length);
      await page.emulateMedia({reducedMotion:'reduce'});
      await go('Push')();
      await page.waitForURL('**/detail/1');
      await page.goBack();
      expect(await page.evaluate(() => trips.length)).toBe(count);
    });
  });

  test('a click during a route fade reaches the new page and ends the fade', async () => {
    await open(publish('click', source), async (page, half) => {
      await half(button(page, 'Push'));
      await page.getByRole('textbox',{name:'Name'}).click();
      expect(await page.evaluate(() => [document.activeElement.getAttribute('aria-label'), !!document.activeViewTransition]))
        .toEqual(['Name', false]);
      await page.keyboard.type('Ada');
      expect(await page.getByRole('textbox',{name:'Name'}).inputValue()).toBe('Ada');
      await half(button(page, 'Return'));
      // The press opens the page while the page below still fades in.
      await half(button(page, 'Push'));
      expect(new URL(page.url()).pathname).toBe('/detail/1');
    });
  });

  test('route fade leaves an action with other effects in its press', async () => {
    const text = source.replace('component App:\n', `source post() -> number[2]:
  url "https://bounds.example/save"
  method "POST"

component App:
  mutation saved as shape number[2]
`).replace('  action swap(', `  action command(url: string):
    nav = push(nav, url)
    focus("name")
  action request(url: string):
    nav = push(nav, url)
    send saved = post()
$&`).replace('                button "Count"', `                button "Command" press=command("/detail/1")
                button "Request" press=request("/detail/1")
                Move(visit=show("/detail/1"))
                Move(visit=close)
$&`).replace('input aria-label="Name"', 'input id="name" aria-label="Name"') + `
component Move(visit: action()):
  view:
    button "Prop" press=visit
`;
    await open(publish('effects', text), async page => {
      const press = (name, typed = true) => page.evaluate(([name, typed]) => {
        const supports = CSS.supports, count = trips.length;
        if (!typed) CSS.supports = () => false;
        [...document.querySelectorAll('button:not([inert] *)')].find(b => b.textContent === name).click();
        CSS.supports = supports;
        return [location.pathname, trips.length - count];
      }, [name, typed]);
      for (const name of ['Command', 'Request', 'Prop']) {
        expect(await press(name), name).toEqual(['/detail/1', 0]);
        await page.goBack();
        await page.waitForFunction(() => document.querySelector('h1:not([inert] *)').textContent === 'home');
      }
      expect(await press('Push', false)).toEqual(['/detail/1', 0]);
    });
  });

  test('route fade keeps a link that something else follows before the capture', async () => {
    await open(publish('link', source), async page => {
      const paths = await page.evaluate(async () => {
        const link = document.querySelector('a'), shown = () => document.querySelector('h1:not([inert] *)').textContent;
        link.click();
        const early = shown();
        [...document.querySelectorAll('button:not([inert] *)')].find(b => b.textContent === 'Find').click();
        const states = [early, navigation.entries().map(e => new URL(e.url).pathname)];
        await trips.at(-1).updateCallbackDone.catch(() => {});
        return [...states, location.pathname];
      });
      expect(paths).toEqual(['home', ['/','/detail/1'], '/find']);
      await page.goBack();
      await page.waitForURL('**/detail/1');
      await page.goBack();
      await page.waitForFunction(() => location.pathname === '/' && document.querySelector('h1:not([inert] *)').textContent === 'home');
    });
  });

  test('route fade returns to the scroll and focus of a page before it shows', async () => {
    const text = source.replace('              if entry.name == "home":\n', `$&                scroll height=100 overflow="auto" testId="scroll":
                  text "Tall" height=1200 min-height=1200
`);
    await open(publish('scroll', text), async (page, half, finish) => {
      for (const back of [button(page, 'Return'), () => page.goBack()]) {
        await page.getByTestId('scroll').evaluate(node => { node.scrollTop = 333; });
        await half(button(page, 'Push'));
        await finish();
        await page.evaluate(() => {
          const start = document.startViewTransition;
          document.startViewTransition = function(update) {
            document.startViewTransition = start;
            const trip = start.call(document, update);
            trip.updateCallbackDone.then(() => {
              window.shown = [document.querySelector('[data-testid=scroll]').scrollTop, document.activeElement.textContent];
            });
            return trip;
          };
        });
        await half(back);
        expect(await page.evaluate(() => shown)).toEqual([333, 'Push']);
        await finish();
      }
    });
  });

  // The page that leaves is too short for the offset of the page below.
  test('route fade returns to the scroll of the window', async () => {
    const text = `routes nav:
  home "/":
    detail "/detail"
    long "/long"

component App:
  action show(url: string):
    nav = push(nav, url)
  action close:
    nav = back(nav)
  view:
    main navigationKey=top(nav).id.toString():
      if top(nav).name == "home":
        text "Tall" height=3000 min-height=3000
        button "Push" press=show("/detail")
        link "Part" href="/long#part"
      elif top(nav).name == "long":
        text "Tall" height=2000 min-height=2000
        h2 "Here" id="part"
        text "Tall" height=2000 min-height=2000
      else:
        button "Return" press=close
`;
    await open(publish('window', text), async (page, half, finish) => {
      for (const back of [button(page, 'Return'), () => page.goBack()]) {
        await page.evaluate(() => scrollTo(0, 333));
        await half(() => page.evaluate(() => document.querySelector('button').click()));
        await finish();
        expect(await page.evaluate(() => scrollY)).toBe(0);
        await half(back);
        expect(await page.evaluate(() => scrollY)).toBe(333);
        await finish();
      }
      await half(() => page.evaluate(() => document.querySelector('a').click()));
      expect(await page.evaluate(() => Math.round(document.querySelector('#part').getBoundingClientRect().top))).toBe(0);
      await finish();
      // The browser moves the page that leaves to the offset of the one below. Its picture stays.
      await page.evaluate(() => scrollTo(0, 700));
      await half(() => page.goBack());
      expect(await page.evaluate(() => [trips.at(-1).leftAt, scrollY])).toEqual([700, 333]);
    });
  });

  test('route fade shows both pages beside the list of a split', async () => {
    const text = `routes nav:
  home "/":
    detail "/detail"

component App:
  action show(url: string):
    nav = push(nav, url)
  action close:
    nav = back(nav)
  view:
    main navigationKey=top(nav).id.toString() width="100%" height="100%" background-color="#0000ff":
      for entry in stack(nav) key=entry.id:
        if entry.name == "home":
          column navigationSplit=280 navigationKey=entry.id.toString() position="absolute" inset=0:
            button "Push" press=show("/detail")
        else:
          column navigationKey=entry.id.toString() position="absolute" inset=0 background-color="#ff0000":
            button "Return" press=close
`;
    await open(publish('panes', text), async (page, half, finish) => {
      await page.setViewportSize({width:1000,height:400});
      mixed(await half(button(page, 'Push')), blue, red);
      await finish();
      mixed(await half(button(page, 'Return')), red, blue);
    });
  });

  // The first visit to a view that the page has still to load.
  for (const guard of [false,true]) test(`route fade waits for the view of a split page (guard=${guard})`, async () => {
    const names = ['home', ...Array.from({length: 11}, (_, i) => 'page'+i)];
    const text = `routes nav:
  home "/" render=client
${names.slice(1).map(name => `  ${name} "/${name}" render=client\n${guard ? '    when open == "yes" else redirect home\n' : ''}`).join('')}component App:
  state open = "yes"
  state count = 0
  action show(url: string):
    nav = push(nav, url)
  action both(url: string):
    count = count + 1
    nav = push(nav, url)
  action close:
    nav = back(nav)
  view:
    main navigationKey=top(nav).id.toString() navigate=show width="100%" height="100%" background-color=(top(nav).name == "home" ? "#0000ff" : "#ff0000"):
      button "Push" press=show("/page3")
      button "Return" press=close
      link "Link" href="/page4"
      link "Tally" href="/page5" press=both("/page5")
${names.map(name => `      if top(nav).name == "${name}":
        h1 "${name}"
${Array.from({length: 24}, (_, row) => `        text "Screen ${name} row ${row}"`).join('\n')}
`).join('')}`;
    const {result,out} = build('fade-split-'+guard, text, false, settings(fade));
    expect(result.exitCode, result.stdout.toString()).toBe(0);
    expect(JSON.parse(result.stdout.toString()).result.route_loading.separate).toContain('page3');
    await open(out, async (page, half, finish) => {
      const link = name => () => page.getByRole('link',{name}).click();
      for (const [name, move] of [['page3', button(page, 'Push')], ['page4', link('Link')], ['page5', link('Tally')]]) {
        mixed(await half(move, page.getByRole('heading',{name})), blue, red);
        await finish();
        mixed(await half(() => page.goBack()), red, blue);
        await finish();
      }
    });
  });

  test('route fade needs one whole page for every route', () => {
    for (const [name, routes, flags, told] of [
      ['documents', {transition:'fade'}, [], 'client_shell'],
      ['fragment', fade, ['--fragment','pane'], 'web_routes.transition'],
      ['embed', fade, ['--embed'], 'web_routes.transition'],
      ['word', {client_shell:true,transition:'zoom'}, [], 'fade'],
      ['word-slide', {client_shell:true,transition:'zoom'}, [], 'slide'],
    ]) {
      const {result} = build('fade-'+name, source, false, settings(routes), flags);
      expect(result.exitCode).toBe(1);
      expect(result.stdout.toString()).toContain(told);
    }
  });
}
