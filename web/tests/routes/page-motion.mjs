import { expect, test } from 'bun:test';
import { readFileSync } from 'node:fs';
import { join } from 'node:path';
import { decodePng } from '../../../tools/browser/png.mjs';

const source = `routes nav:
  home "/":
    fade "/fade"
    cut "/cut"
    enter "/enter"
    leave "/leave"
    plain "/plain"

keyframes appear:
  from opacity=0
keyframes sink:
  to translate="0px 100%"

style Fades:
  ::view-transition-new:
    animation="appear 400ms linear both"
  ::view-transition-old:
    animation="sink 200ms linear both"
style Cuts:
  ::view-transition-new:
    animation="none"
  ::view-transition-old:
    animation="none"
style Enters:
  ::view-transition-new:
    animation="appear 400ms linear both"
style Leaves:
  ::view-transition-old:
    animation="sink 200ms linear both"

component App:
  action show(url: string):
    nav = push(nav, url)
  action close:
    nav = back(nav)
  view:
    main navigationKey=top(nav).id.toString() width="100%" height="100%":
      for entry in stack(nav) key=entry.id:
        if entry.name == "home":
          column navigationKey=entry.id.toString() position="absolute" inset=0 background-color="#0000ff":
            for name in ["fade", "cut", "enter", "leave", "plain"] key=name:
              button name press=show(\`/\${name}\`)
        else:
          column class=(entry.name == "fade" ? Fades : entry.name == "cut" ? Cuts : entry.name == "enter" ? Enters : entry.name == "leave" ? Leaves : none) navigationKey=entry.id.toString() position="absolute" inset=0 background-color="#ff0000":
            button "Return" press=close
`;
const home = [0,0,1], page = [1,0,0], both = [.5,0,.5];
const manifest = web_routes => ({
  'app.json': JSON.stringify({app:{id:'dev.exact.pages',name:'Pages'},web_routes}),
});

export function pageMotion(build, visit) {
  function output(name, text, routes) {
    const {result,out} = build('motion-'+name, text, false, manifest(routes));
    expect(result.exitCode, result.stdout.toString()).toBe(0);
    const html = readFileSync(join(out,'index.html'),'utf8');
    const script = html.match(/src="\/(assets\/session\.[^"]+)"/)?.[1];
    return {out,html,code:script ? readFileSync(join(out,script),'utf8') : ''};
  }

  // Each change stops halfway. The colours, to the nearest half, are those of a pixel in the upper
  // and the lower half, below the buttons.
  async function halves(out, html, check) {
    await visit(html, async (tab,url) => {
      await tab.setViewportSize({width:200,height:400});
      await tab.emulateMedia({reducedMotion:'no-preference'});
      await tab.goto(url.href);
      await tab.evaluate(() => {
        window.trips = [];
        const start = document.startViewTransition.bind(document);
        document.startViewTransition = update => {
          const trip = start(update);
          trips.push(trip);
          trip.moves = trip.ready.then(() => {
            for (const a of document.getAnimations()) {
              a.pause();
              a.currentTime = a.effect.getTiming().duration / 2;
            }
            return true;
          }, () => false);
          return trip;
        };
      });
      await check(tab, async move => {
        const count = await tab.evaluate(() => trips.length);
        await move();
        await tab.waitForFunction(count => trips.length > count, count);
        const moves = await tab.evaluate(() => trips.at(-1).moves);
        const {data} = decodePng(await tab.screenshot({clip:{x:190,y:0,width:1,height:400}}));
        const at = y => [...data.slice(y*4,y*4+3)].map(c => Math.round(c/127.5)/2);
        await tab.evaluate(async () => {
          for (const a of document.getAnimations()) a.finish();
          await trips.at(-1).finished;
        });
        return [moves,at(180),at(300)];
      });
    }, path => path.startsWith('/assets/session.') ? new Response(Bun.file(join(out,path))) : undefined);
  }

  for (const transition of [undefined,'slide','fade']) test(`route blocks play on the page that moves (transition=${transition})`, async () => {
    const {out,html} = output('plays-'+transition, source, {client_shell:true,transition});
    await halves(out, html, async (tab,half) => {
      const open = name => () => tab.getByRole('button',{name}).click();
      const close = () => tab.getByRole('button',{name:'Return'}).click();
      expect(await half(open('fade'))).toEqual([true,both,both]);
      expect(await half(close)).toEqual([true,home,page]);
      expect(await half(() => tab.goForward())).toEqual([true,both,both]);
      expect(await half(() => tab.goBack())).toEqual([true,home,page]);
      expect(await half(open('cut'))).toEqual([false,page,page]);
      expect(await half(close)).toEqual([false,home,home]);
      // A block for one direction leaves the other at once.
      expect(await half(open('enter'))).toEqual([true,both,both]);
      expect(await half(close)).toEqual([false,home,home]);
      expect(await half(open('leave'))).toEqual([false,page,page]);
      expect(await half(close)).toEqual([true,home,page]);
      // A route without blocks moves only as `web_routes.transition` says.
      expect((await half(open('plain')))[0]).toBe(!!transition);
      expect((await half(close))[0]).toBe(!!transition);
      await tab.emulateMedia({reducedMotion:'reduce'});
      const count = await tab.evaluate(() => trips.length);
      await open('fade')();
      await tab.getByRole('button',{name:'Return'}).waitFor();
      expect(await tab.evaluate(() => trips.length)).toBe(count);
    });
  });

  const presented = kind => source.replace(' position="absolute" inset=0 background-color="#ff0000"',
    ` navigationPresentation=(entry.name == "fade" ? "${kind}" : "")$&`);
  test('route blocks play on a fullscreen page', async () => {
    const {out,html} = output('fullscreen', presented('fullscreen'), {client_shell:true});
    await halves(out, html, async (tab,half) => {
      for (const leave of [
        () => tab.getByRole('button',{name:'Return'}).click(),
        () => tab.keyboard.press('Escape'),
        () => tab.goBack(),
      ]) {
        expect(await half(() => tab.getByRole('button',{name:'fade'}).click())).toEqual([true,both,both]);
        await tab.getByRole('dialog').waitFor();
        expect(await half(leave)).toEqual([true,home,page]);
      }
    });
  });

  test('route blocks change pages at once in an app that cannot move them', () => {
    for (const [name,text,routes] of [['documents',source,{}],['sheet',presented('modal'),{client_shell:true}]]) {
      const {code,html} = output(name, text, routes);
      expect(code+html).not.toContain('startViewTransition');
    }
  });

  test('route blocks add nothing to an app without them', () => {
    const plain = source.replace(/class=\(.*?none\) /, '');
    for (const transition of [undefined,'slide']) {
      const {html,code} = output('plain-'+transition, plain, {client_shell:true,transition});
      expect(html+code).not.toMatch(/exact-(enter|leave|page)|view-transition-new\/|pagePlays/);
      expect(code.includes('startViewTransition')).toBe(!!transition);
    }
  });
}
