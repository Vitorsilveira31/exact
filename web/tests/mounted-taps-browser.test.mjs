import {expect, test} from 'bun:test';
import {copyFileSync, existsSync, mkdtempSync, readFileSync, rmSync, writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {resolve} from 'node:path';
import {suiteBrowser} from '../../tools/browser/launch.mjs';
import {scriptIn, webPublisher} from './support/browser.mjs';

const root = resolve(import.meta.dir, '../..');

async function checkPhotoPaging(page, counter) {
  const photo = page.getByTestId('photo');
  const y = Math.round((await photo.boundingBox()).y) + 50;
  const cdp = await page.context().newCDPSession(page);
  const touch = (type, ...xs) => cdp.send('Input.dispatchTouchEvent', {
    type, touchPoints: xs.map((x, id) => ({id, x, y})),
  });
  const movePhoto = async pinch => {
    await touch('touchStart', 210);
    await touch('touchMove', 190);
    await touch('touchMove', 145);
    if (pinch) {
      await touch('touchStart', 145, 205);
      await touch('touchMove', 145, 265);
      await page.waitForFunction(el => el.getBoundingClientRect().width === 560,
        await photo.elementHandle(), {timeout:5000});
      await touch('touchMove', 145, 205);
    }
    await touch('touchEnd');
    await photo.evaluate(el => Promise.all(el.getAnimations().map(a => a.finished)));
    expect(await photo.evaluate(el => getComputedStyle(el).touchAction)).toBe('none');
  };
  // Each drag travels 45 px after recognition. Only the pinch changes the resting offset.
  await movePhoto(false);
  await counter(0, 'drag -20');
  await movePhoto(true);
  await counter(0, 'pinch -20');
  await movePhoto(false);
  await counter(0, 'drag 35');
}

test('mounted gestures preserve photo paging and child clicks through keyed and conditional updates', async () => {
  const app = mkdtempSync(resolve(tmpdir(), 'exact-taps-'));
  let browser, server, site;
  try {
    copyFileSync(resolve(root, 'apps/hello/app.json'), resolve(app,'app.json'));
    copyFileSync(resolve(import.meta.dir, 'fixtures/mounted-taps.contract'), resolve(app,'app.contract'));
    const env = process.env;
    const build = (out, dev, environment) => Bun.spawnSync([webPublisher(process.env.EXACT_BIN), '--static-web',
      'build', app, '--out', out, ...(dev ? ['--dev'] : []), '--json'], {cwd:root,env:environment});
    const missing = build(resolve(app,'missing'), false, {...env, EXACT_WEB_MOTION_WASM:resolve(app,'absent.wasm')});
    expect(missing.exitCode).not.toBe(0);
    expect(missing.stdout.toString()).toContain('EXACT_WEB_MOTION_WASM');
    expect(existsSync(resolve(app,'missing/index.html'))).toBe(false);
    const unrelated = resolve(app, 'unrelated.wasm');
    writeFileSync(unrelated, Uint8Array.of(0,97,115,109,1,0,0,0));
    const invalid = build(resolve(app,'invalid'), false, {...env, EXACT_WEB_MOTION_WASM:unrelated});
    expect(invalid.exitCode).not.toBe(0);
    expect(invalid.stdout.toString()).toContain('motion runtime export');
    server = Bun.serve({hostname:'127.0.0.1',port:0,fetch(request) {
      const path = new URL(request.url).pathname;
      return new Response(Bun.file(resolve(site,path === '/' ? 'index.html' : path === '/settings/editor' ? 'settings/editor/index.html' : path.slice(1))));
    }});
    browser = await suiteBrowser();
    for (const dev of [false,true]) {
      site = resolve(app, dev ? 'development' : 'release');
      const result = build(site, dev, env);
      expect(result.exitCode, result.stdout.toString()).toBe(0);
      expect(WebAssembly.validate(readFileSync(scriptIn(site,'motion.*.wasm')))).toBe(true);
      const page = await browser.newPage({hasTouch:true}), errors=[];
      page.on('pageerror', e => errors.push(e.message));
      try {
        await page.goto(new URL(dev ? 'settings/editor' : '/',server.url).href);
        const ready = id => page.waitForFunction(id => !!document.querySelector('[data-testid="'+id+'"]')?.$gestureDetach, id, {timeout:5000});
        const taps = (id,n,swap) => page.getByTestId(id).evaluate(async (el,{n,swap}) => {
          for (let i=0;i<n;i++) {
            if (i && swap) {
              swap.click();
              await Promise.resolve();
            }
            for (const type of ['pointerdown','pointerup']) {
              el.dispatchEvent(new PointerEvent(type,{pointerId:1,pointerType:'touch',clientX:10,clientY:10,bubbles:true}));
            }
          }
          if (swap) return el === document.querySelector('[data-testid=a], [data-testid=b]');
        },{n,swap});
        const counter = async (n,name) => {
          expect(await page.getByTestId('count').textContent()).toBe(String(n));
          expect(await page.getByTestId('last').textContent()).toBe(name);
        };
        await ready('photo');
        await checkPhotoPaging(page, counter);
        await ready('always');
        await page.getByTestId('always').evaluate(el => {
          el.parentElement.style.scale = '1.5';
          el.style.translate = '40px 10px';
          el.style.scale = '2';
          const rect = el.getBoundingClientRect();
          for (const x of [72,73,74,75]) {
            const type = x%2 ? 'pointerup' : 'pointerdown';
            el.firstElementChild.dispatchEvent(new PointerEvent(type, {
              pointerId:1, clientX:rect.left+x, clientY:rect.top+45, bubbles:true,
            }));
          }
          el.parentElement.style.scale = '';
        });
        await counter(1,'always 25,15');
        await page.getByRole('button',{name:'Toggle'}).click(); await ready('later');
        await taps('later',1);
        await page.getByRole('button',{name:'Toggle'}).click();
        await page.getByRole('button',{name:'Toggle'}).click(); await ready('later');
        await taps('later',1); await counter(1,'always 25,15');
        await taps('later',1); await counter(2,'later');
        // Keep the swap within the double-tap interval even on a busy test host.
        const swap = await page.getByRole('button',{name:'Swap'}).elementHandle();
        expect(await taps('b',2,swap)).toBe(true);
        await counter(3,'b');
        await taps('b',1);
        await page.getByRole('button',{name:'Replace'}).click(); await ready('c');
        await taps('c',1); await counter(3,'b');
        await taps('c',1); await counter(4,'c');

        await ready('swipe');
        const button = page.getByRole('button', {name:'Increment'});
        await button.click();
        await counter(5,'click');
        await button.press('Enter');
        await counter(6,'click');
        const drag = async (first, end) => {
          await button.hover({position:{x:40,y:30}});
          const {x,y} = await button.boundingBox();
          await page.mouse.down();
          await page.mouse.move(x+first,y+30);
          await page.mouse.move(x+end,y+30);
          await page.mouse.up();
        };
        await drag(41,42);
        await counter(7,'click');
        await drag(52,150);
        await counter(8,'swipe');
        // The first move can already be outside the container.
        await drag(400,510);
        await counter(9,'swipe');
        // A quarter of the layout width is 90 px, then 150.
        await drag(52,135);
        const resize = css => page.getByTestId('swipe').evaluate((el, css) => {
          el.style.width = css;
          el.parentElement.style.scale = css ? '.9' : '';
        }, css);
        await resize('600px');
        await drag(52,150);
        await resize('');
        await counter(9,'swipe');
        const motion = scriptIn(site,'exact-motion.*.mjs').slice(site.length);
        const results = await page.evaluate(async motion => {
          const box = id => document.querySelector('[data-testid="'+id+'"]');
          function twice(el, collapse = false) {
            const r = el.getBoundingClientRect();
            for (let i=0;i<4;i++) {
              if (i===3 && collapse) el.style.scale = '0';
              el.dispatchEvent(new PointerEvent(i%2 ? 'pointerup' : 'pointerdown', {
                pointerId:1, bubbles:true, clientX:r.left+r.width/4, clientY:r.top+r.height/4,
              }));
            }
            return box('last').textContent;
          }
          const el = box('always');
          const labels = ['x 60deg','y 60deg','.25turn'].map(rotate => {
            el.style.cssText = 'width:100px;height:40px;rotate:'+rotate;
            return twice(el).split(' ')[1]?.split(',').map(n => Math.round(n*1000)/1000);
          });
          labels.push(twice(box('c'), true));

          // An ancestor without an action still participates in recognition.
          const {engine, mountMotion} = await import(motion);
          const parent = document.createElement('div'), child = document.createElement('div');
          document.body.append(parent);
          parent.append(child);
          child.style.cssText = 'width:200.5px;height:80.5px';
          const views = new Map([[1,child],[2,parent]]);
          const ids = new Map([[child,1],[parent,2]]);
          const m = await engine({views,viewId:n => ids.get(n)});
          const commits = [];
          child.dataset.exactTap = '';
          child.$dblclick = (x,y) => labels.push([x,y]);
          m.gestureProgram.registerDsl(2,'tap(taps=2)');
          const detach = m.gesture(child,'tap(taps=2)',{onCommit:e => commits.push(e.node)});
          twice(child);
          detach();
          parent.remove();

          const root = document.createElement('div');
          root.append(parent);
          child.dataset.exactGesture = 'tap(taps=2)';
          const mounted = await mountMotion(root);
          const installed = !!child.$gestureDetach;
          let scanned = 0;
          parent.querySelectorAll = query => {
            const found = Element.prototype.querySelectorAll.call(parent, query);
            scanned += found.length;
            return found;
          };
          delete child.dataset.exactGesture;
          parent.remove();
          await Promise.resolve();
          const retired = !child.$gestureDetach;
          mounted.close();
          return {labels,commits:commits.sort(),installed,retired,scanned};
        }, motion);
        expect(results).toEqual({
          labels:[[25,10],[25,10],[25,30],'c',[50.125,20.125]], commits:[1,2],
          installed:true, retired:true, scanned:0,
        });
        await page.evaluate(() => dispatchEvent(new PageTransitionEvent('pagehide')));
        await taps('always',2); await counter(13,'c');
        expect(errors).toEqual([]);
      } finally { await page.close(); }
    }
  } finally { await browser?.close(); server?.stop(true);rmSync(app,{recursive:true,force:true}); }
}, 60000);

test('preview publication checks origin and sandbox before emitting a page', () => {
  const app = mkdtempSync(resolve(tmpdir(), 'exact-preview-policy-'));
  try {
    const cli = webPublisher(process.env.EXACT_BIN);
    const origin = 'https://preview.example';
    const other = 'https://other.example';
    const list = {origins:[other, origin]};
    const manifest = {app:{id:'dev.exact.previews', name:'Editor'}};
    const cases = [
      ['src=url sandbox=""', undefined, 'Set web_previews.origin'],
      ['src="https://preview.example/"', undefined, 'literal sandbox'],
      ['src="https://preview.example/" sandbox="allow-top-navigation"', undefined, 'sandbox tokens'],
      ['src=url sandbox="allow-scripts" message=ready', {origin}, 'readiness messages need'],
      ['src=url sandbox="" navigate=went', {origin}, 'Remove `navigate=`'],
      ['src="https://other.example/" sandbox=""', {origin}, 'origin declared'],
      ['src=url sandbox=""', {origin:origin + '/path'}, 'canonical HTTPS'],
      ['src=url sandbox=""', {origin, ...list}, 'manifest'],
      ['src=url sandbox=""', {}, 'manifest'],
      ['src=url sandbox=""', {origins:[]}, 'manifest'],
      ['src=url sandbox=""', {origins:[origin, other + '/path']}, 'canonical HTTPS'],
      ['src=url sandbox=""', {origins:[origin, 'http://other.example']}, 'canonical HTTPS'],
      ['src=url sandbox=""', {origins:[origin, 'https://*.example']}, 'canonical HTTPS'],
      ['src=url sandbox=""', {origins:[origin, 8]}, 'manifest'],
      ['src="https://unlisted.example/" sandbox=""', list, 'origin declared'],
      ['src="https://preview.example/" sandbox=""', list, null, origin],
      ['src="https://other.example/" sandbox=""', list, null, other],
      ['src=url sandbox=""', {origin}, null, origin],
      ['src="http://preview.example/" sandbox=""', undefined, 'absolute HTTPS'],
      ['src="message.html" sandbox=""', undefined, 'absolute HTTPS'],
      ['src="data:text/html,hi" sandbox="" frame-sizing="content-height"', undefined, null, 'data:'],
      ['src=url sandbox=""', {origin:'data:'}, null, 'data:'],
      ['src="data:text/html,hi" sandbox="allow-scripts"', undefined, 'runs no scripts'],
      ['src=url sandbox="allow-scripts"', {origin:'data:'}, 'runs no scripts'],
      ['src="data:text/plain,hi" sandbox=""', undefined, 'data:text/html source'],
      ['src="data:text/html;base64,%" sandbox=""', undefined, 'data:text/html source'],
      ['src="data:text/html,hi" sandbox=""', {origin}, null, 'data:'],
      ['src="https://preview.example/" sandbox="" frame-sizing="fit"', undefined, 'frame-sizing'],
      ['src="https://preview.example/" sandbox="" frame-sizing=url', undefined, 'frame-sizing'],
      ['"Message" frame-sizing="auto"', undefined, 'iframe', null, 'text'],
      ['src="https://preview.example/" sandbox="" frame-sizing="content-height"', list, null, origin],
      ['src=url sandbox="" frame-sizing="auto"', {origin}, null, origin],
      ['src="https://preview.example/" sandbox="allow-scripts" title="Proof"', undefined, null],
    ];
    for (const [index, [attrs, policy, refusal, expectedOrigin, tag = 'iframe']] of cases.entries()) {
      const site = resolve(app, 'out-' + index);
      writeFileSync(resolve(app, 'app.json'), JSON.stringify({...manifest,
        ...(policy && {web_previews:policy})}));
      writeFileSync(resolve(app, 'app.contract'), `component App:
  state url = "https://preview.example/"
  state value = ""
  action ready(payload: string):
    value = payload
  action went(e: FrameNavigation):
    value = e.destination
  view:
    ${tag} ${attrs}
`);
      const result = Bun.spawnSync([cli,'--static-web','build',app,'--out',site,'--json'], {cwd:root});
      const record = JSON.parse(result.stdout.toString());
      if (refusal) {
        expect(result.exitCode).not.toBe(0);
        if (refusal === 'manifest') {
          expect(record.findings[0].id).toStartWith('manifest-');
        } else {
          expect(record.findings[0].message).toContain(refusal);
        }
        if (/runs no scripts|text\/html source/.test(refusal)) expect(record.findings[0].range.line).toBe(9);
        if (refusal === 'canonical HTTPS') expect(record.findings[0].range.file).toBe('app.json');
        expect(existsSync(resolve(site,'index.html'))).toBe(false);
      } else {
        expect(result.exitCode, JSON.stringify(record.findings)).toBe(0);
        const html = readFileSync(resolve(site,'index.html'), 'utf8');
        expect(html).toContain('frame-src ' + (expectedOrigin ?? origin) + '"');
        const bound = attrs.startsWith('src=url ');
        expect(html).toContain(bound ? '<exact-preview' : '<iframe');
        if (attrs.includes('frame-sizing="content-height"')) {
          expect(html).toContain('frame-sizing:content-height');
          expect(html).not.toContain('<script');
        } else {
          expect(html).not.toContain('frame-sizing');
          if (bound) expect(readFileSync(scriptIn(site,'exact-preview.*.mjs'), 'utf8')).not.toContain('.part.add(');
        }
        if (attrs.includes('Proof')) {
          expect(html).toContain('title="Proof"');
          expect(html).toContain('sandbox="allow-scripts"');
        }
        expect(!!scriptIn(site,'exact-preview.*.mjs')).toBe(bound);
      }
    }
  } finally {
    rmSync(app, {recursive:true, force:true});
  }
});

test('a preview keeps its messages until the page has attached their action', async () => {
  const app = mkdtempSync(resolve(tmpdir(), 'exact-preview-early-'));
  const site = resolve(app, 'out');
  const messages = {
    ready: ['ready'],
    order: ['one', 'two'],
    count: Array.from({length:40}, (_, i) => `${i}`),
    size: ['a', 'b', 'c'].map(name => name.repeat(30000)),
    long: ['x'.repeat(65537)],
    before: Array(40).fill('old'),
    after: ['new'],
    gone: ['old'],
    // This document sends one message and moves the frame to `after`.
    hop: ['old'],
  };
  let editor, preview, release, released, held, script;
  try {
    editor = Bun.serve({hostname:'127.0.0.1', port:0, async fetch(request) {
      const path = new URL(request.url).pathname.slice(1);
      if (path.startsWith('regions/')) { held++; await released; }
      if (path.startsWith('exact-preview.') && script) return new Response(Bun.file(script));
      return new Response(Bun.file(resolve(site, path === 'page/one' ? 'page/one/index.html' : path)));
    }});
    preview = Bun.serve({hostname:'127.0.0.1', port:0, fetch(request) {
      const name = new URL(request.url).pathname.slice(1);
      return new Response(`<!doctype html><script>
        addEventListener('message', ({data, ports:[port]}) => {
          if (data !== 'exact-preview-connect') return;
          for (const text of ${JSON.stringify(messages[name])}) port.postMessage(text);
          ${name === 'hop' ? "location.href = '/after';" : ''}
        });
      </script>`, {headers:{'content-type':'text/html'}});
    }});
    const {origin} = preview.url;
    writeFileSync(resolve(app,'app.json'), JSON.stringify({name:'Editor', app:{id:'dev.exact.early',name:'Editor'}, web_previews:{origin}}));
    const frames = ['ready', 'order', 'count', 'size', 'long', 'before', 'gone', 'hop'];
    const each = part => frames.map(part).join('');
    // State of the root component lets the documents share the page's script in a module.
    writeFileSync(resolve(app,'app.contract'), `routes nav:
  home "/" render=build
  page "/page/:slug" render=build pages=["one", "two"]
  notfound render=build

component App:
  state url = "${origin}/before"
  state shown = true
${each(name => `  state ${name} = ""
  action ${name}Loaded:
    ${name} = ${name} + "load "
  action ${name}Hear(value: string):
    ${name} = ${name} + value + " "
`)}  action next:
    url = "${origin}/after"
    shown = false
  view:
    column:
      button "Next" press=next
      if top(nav).name == "page":
${each(name => `        if ${name === 'gone' ? 'shown' : 'true'}:
          iframe src=${name === 'before' ? 'url' : `"${origin}/${name}"`} sandbox="allow-scripts allow-same-origin" title="${name}" load=${name}Loaded message=${name}Hear
        text ${name} testId="${name}"
`)}`);
    const cli = webPublisher(process.env.EXACT_BIN);
    const development = resolve(app, 'development');
    await Promise.all([[site], [development, '--dev']].map(async ([out, ...flags]) => {
      const build = Bun.spawn([cli,'--static-web','build',app,'--out',out,'--json',...flags], {cwd:root});
      const said = await new Response(build.stdout).text();
      expect(await build.exited, said).toBe(0);
    }));
    // A development page has its script inline, so only its preview script can report here.
    const reporting = scriptIn(development, 'exact-preview.*.mjs');
    for (const engine of ['chromium', 'firefox', 'webkit']) {
      const browser = await suiteBrowser(engine);
      try {
        for (script of [undefined, reporting]) {
          const page = await browser.newPage();
          const dropped = [];
          page.on('console', message => dropped.push(...message.text().match(/(?<=dropped the oldest )\d+/) ?? []));
          // The page's module waits until the preview script has received every early message.
          released = new Promise(resolve => { release = resolve; });
          held = 0;
          await page.addInitScript(() => {
            window.received = 0;
            const Channel = MessageChannel;
            window.MessageChannel = function() {
              const channel = new Channel();
              channel.port1.addEventListener('message', () => window.received++);
              return channel;
            };
          });
          await page.goto(editor.url.href + 'page/one', {waitUntil:'commit'});
          const early = Object.entries(messages).reduce((sum, [, sent]) => sum + sent.length, 0);
          await page.waitForFunction(early => window.received === early, early, {timeout:10000});
          expect(held, engine).toBeGreaterThan(0);
          // The boot holds this press. Its action replaces one source and removes a frame before their messages arrive.
          await page.getByRole('button', {name:'Next'}).click();
          release();
          const heard = name => page.getByTestId(name).textContent();
          await page.waitForFunction(() => document.querySelector('[data-testid=before]').textContent.includes('new'), null, {timeout:10000});
          expect(await heard('ready'), engine).toBe('load ready ');
          expect(await heard('order'), engine).toBe('load one two ');
          expect(await heard('count'), engine).toBe(`load ${messages.count.slice(8).join(' ')} `);
          expect(await heard('size'), engine).toBe(`load ${messages.size.slice(1).join(' ')} `);
          expect(await heard('long'), engine).toBe('load ');
          expect(await heard('gone'), engine).toBe('load ');
          expect(await heard('hop'), engine).toBe('load load new ');
          expect(await heard('before'), engine).toBe('load load new ');
          // The frame of `before` lost its messages with its source, so it reports nothing.
          expect(dropped.sort(), engine).toEqual(script ? ['1', '1', '8'] : []);
          await page.close();
        }
      } finally { release?.(); await browser.close(); }
    }
  } finally {
    preview?.stop(true);
    editor?.stop(true);
    rmSync(app, {recursive:true, force:true});
  }
}, 60000);

test('sandboxed previews size and deliver readiness only from the current document', async () => {
  const app = mkdtempSync(resolve(tmpdir(), 'exact-previews-'));
  let site = resolve(app, 'out');
  let browser, editor, preview, secondPreview, unlisted;
  try {
    editor = Bun.serve({hostname:'127.0.0.1', port:0, fetch(request) {
      const path = new URL(request.url).pathname;
      return new Response(Bun.file(resolve(site, path === '/' ? 'index.html' : path.slice(1))));
    }});
    const servePreview = () => Bun.serve({hostname:'127.0.0.1', port:0, fetch(request) {
      const path = new URL(request.url).pathname;
      if (['/initial', '/selected', '/message', '/bare'].includes(path)) {
        const parent = path === '/selected' ? 'https://other.example' : editor.url.origin;
        const permission = path === '/bare' ? '' : `content="allow-origins=${parent}"`;
        return new Response(`<!doctype html><meta name="responsive-embedded-sizing" ${permission}>
          <body style="height:480px;margin:0"><script>document.body.style.height="900px"</script>`,
          {headers:{'content-type':'text/html'}});
      }
      return new Response(`<!doctype html><script>
        addEventListener('message', e => {
          if (e.origin !== ${JSON.stringify(editor.url.origin)} || e.source !== parent ||
              e.data !== 'exact-preview-connect' || !e.ports[0]) return;
          const port = e.ports[0];
          port.postMessage(${JSON.stringify(path)});
          addEventListener('pagehide', () => port.postMessage('retired'));
        });
      </script>`, {headers:{'content-type':'text/html'}});
    }});
    preview = servePreview();
    secondPreview = servePreview();
    unlisted = servePreview();
    const origin = preview.url.origin;
    const secondOrigin = secondPreview.url.origin;
    const manifest = {name:'Editor', app:{id:'dev.exact.previews',name:'Editor'}, web_previews:{origins:[origin,secondOrigin]}};
    writeFileSync(resolve(app,'app.json'), JSON.stringify(manifest));
    writeFileSync(resolve(app,'app.contract'), `component App:
  state url = "${origin}/one"
  state secondUrl = "${secondOrigin}/two"
  state first = ""
  state second = "waiting"
  state loads = 0
  action loaded:
    loads = loads + 1
  action one(value: string):
    first = first + "[" + value + "]"
  action two(value: string):
    second = value
  action next:
    url = "${secondOrigin}/next"
  action leave:
    url = "${unlisted.url.origin}/wrong"
  view:
    column:
      iframe src=url sandbox="allow-scripts allow-same-origin allow-forms" title="First" width=320 height=200 load=loaded message=one
      iframe src=secondUrl sandbox="allow-scripts allow-same-origin" title="Second" width=160 height=100 message=two
      text first testId="first"
      text second testId="second"
      text loads testId="loads"
      button "Next" press=next
      button "Leave" press=leave
`);
    const cli = webPublisher(process.env.EXACT_BIN);
    const publish = () => {
      const result = Bun.spawnSync([cli,'--static-web','build',app,'--out',site,'--json'], {cwd:root});
      expect(result.exitCode, result.stdout.toString()).toBe(0);
    };
    publish();
    browser = await suiteBrowser();
    const page = await browser.newPage();
    try {
      await page.goto(editor.url.href);
      const origins = [origin, secondOrigin].sort().join(' ');
      expect(await page.locator('meta[http-equiv="Content-Security-Policy"]').getAttribute('content')).toBe('frame-src ' + origins);
      expect(await page.locator('script[data-preview-origins]').getAttribute('data-preview-origins')).toBe(origins);
      const state = (id, text) => page.waitForFunction(([id,text]) => document.querySelector('[data-testid="'+id+'"]')?.textContent === text, [id,text], {timeout:5000});
      await Promise.all([state('first','[/one]'),state('second','/two')]);
      const frames = page.locator('iframe');
      expect(await frames.count()).toBe(2);
      expect(await frames.evaluateAll(frames => frames.map(f => [f.clientWidth, f.clientHeight]))).toEqual([[320,200],[160,100]]);
      expect(await frames.first().getAttribute('title')).toBe('First');
      expect(await frames.first().getAttribute('sandbox')).toBe('allow-scripts allow-same-origin allow-forms');
      expect(await page.getByTestId('loads').textContent()).toBe('1');
      await page.getByRole('button',{name:'Next'}).click();
      await state('first','[/one][/next]');
      expect(await page.getByTestId('loads').textContent()).toBe('2');
      expect(await page.getByTestId('second').textContent()).toBe('/two');
      await page.getByRole('button',{name:'Leave'}).click();
      await page.locator('exact-preview').first().locator('iframe').waitFor({state:'detached'});
      expect(await page.getByTestId('first').textContent()).toBe('[/one][/next]');
      expect(await page.getByTestId('second').textContent()).toBe('/two');

      await page.goto('about:blank');
      site = resolve(app, 'scalar');
      writeFileSync(resolve(app,'app.contract'), `type Viewport = { pointer: string }
component App:
  resource vp = exactViewport() as shape Viewport
  state url = "${origin}/initial"
  action next:
    url = "${secondOrigin}/selected"
  view:
    column:
      button "Switch project" press=next
      iframe src=url sandbox="" frame-sizing="content-height" max-height=240
      iframe src=url sandbox="" frame-sizing="content-height" display=(url == "${origin}/initial" ? "block" : "none") max-height=190
      column height=200:
        iframe src=url sandbox="" frame-sizing="content-height" height="40%"
        iframe src=url sandbox="" frame-sizing="content-height" display="flex" max-height="40%"
      iframe src="${origin}/message" sandbox="" frame-sizing="content-height"
      iframe src="${origin}/message" sandbox="" frame-sizing="content-height" max-height=210
      iframe src="${origin}/message" sandbox="" frame-sizing="auto"
      iframe src="${origin}/bare" sandbox="" frame-sizing="content-height"
      iframe src="${origin}/selected" sandbox="" frame-sizing="content-height"
      box display="block":
        iframe src=url sandbox="" frame-sizing="content-height" display="unset" width=140 max-height=105
        iframe src=url sandbox="" frame-sizing="content-height" display=(url == "${origin}/initial" ? "unset" : "none") width=140 max-height=105
      column height=200:
        iframe src=url sandbox="" frame-sizing="content-height" display=(vp.pointer == "coarse" ? "block" : "none") max-height="40%"
`);
      publish();
      await page.setViewportSize({width:640, height:2100});
      const at = url => frame => frame.parentFrame() === page.mainFrame() && frame.url() === url;
      await Promise.all([
        page.waitForEvent('framenavigated', at(origin + '/initial')),
        page.goto(editor.url.href),
      ]);
      const heights = expected => page.waitForFunction(expected => {
        const frames = document.querySelectorAll('iframe,exact-preview');
        return frames.length === expected.length && expected.every((height, i) => {
          const host = frames[i];
          const frame = host.shadowRoot?.querySelector('iframe') ?? host;
          return frame.clientHeight === height && host.clientHeight === height &&
            frame.getAttribute('sandbox') === '';
        });
      }, expected, {timeout:5000});
      await heights([240, 190, 80, 80, 480, 210, 150, 150, 150, 105, 105, 0]);
      const cdp = await page.context().newCDPSession(page);
      await cdp.send('Emulation.setTouchEmulationEnabled', {enabled:true});
      await page.waitForFunction(() => matchMedia('(pointer: coarse)').matches);
      expect(await page.locator('exact-preview').evaluateAll(frames => {
        const [first, second, touch] = frames.slice(-3);
        return [first.offsetTop === second.offsetTop, touch.clientHeight,
          touch.shadowRoot.querySelector('iframe').clientHeight];
      })).toEqual([true, 80, 80]);
      await cdp.send('Emulation.setTouchEmulationEnabled', {enabled:false});
      await Promise.all([
        page.waitForEvent('framenavigated', at(secondOrigin + '/selected')),
        page.getByRole('button',{name:'Switch project'}).click(),
      ]);
      await heights([150, 0, 80, 80, 480, 210, 150, 150, 150, 105, 0, 0]);

      site = resolve(app, 'reader');
      writeFileSync(resolve(app,'app.contract'), `routes nav:
  home "/" render=client
  mail "/mail" render=client
component App:
  state url = "${origin}/message"
  action visit(path: string):
    nav = push(nav, path)
  view:
    main navigationKey=top(nav).id.toString() navigate=visit:
      button "Read" press=visit("/mail")
      if top(nav).name == "mail":
        iframe src="${origin}/message" sandbox="" frame-sizing="content-height"
        iframe src=url sandbox="" frame-sizing="content-height" display="block" max-height=235
`);
      publish();
      await page.goto(editor.url.href);
      expect(await page.locator('iframe').count()).toBe(0);
      await page.getByRole('button',{name:'Read'}).click();
      await heights([480, 235]);
    } finally { await page.close(); }
  } finally {
    await browser?.close();
    unlisted?.stop(true);
    secondPreview?.stop(true);
    preview?.stop(true);
    editor?.stop(true);
    rmSync(app, {recursive:true, force:true});
  }
}, 60000);

test('a local document shows whole, takes its height and stays in the frames that declare it', async () => {
  const app = mkdtempSync(resolve(tmpdir(), 'exact-local-frame-'));
  const page = extra => `<!doctype html><style>body{margin:0}</style><div style='height:480px;color:#333'>50% é${extra}</div>`;
  // The same document as text, with escapes and in base64.
  const written = page('<script>document.body.textContent=1</script>');
  const text = 'data:text/html,' + written;
  const encoded = Buffer.from('<p>ok!</p>').toString('base64');
  const sources = [
    [text, '50% é'],
    ['data:text/html;charset=utf-8,' + encodeURIComponent(written), '50% é'],
    ['data:text/html;base64,' + Buffer.from(written).toString('base64'), '50% é'],
    ['data:text/html,<!-- note --> ' + written, '50% é'],
    ['data:text/html,<p>No doctype</p>', 'No doctype'],
    ['data:text/html,<pre>a\\tb\\nc%0Dd</pre>', 'a\tb\nc\nd'],
    ['data:text/html,%EF%BB%BF<head><style>p{margin:0}</style></head><p>Start</p>', 'Start'],
    ['data:text/html;base64,' + encoded.slice(0, 4) + ' \\n' + encoded.slice(4), 'ok!'],
    ['data:text/html;base64,' + encoded.replace(/=+$/, ''), 'ok!'],
  ];
  let browser, preview, reader, site;
  const publish = (name, body, policy) => {
    site = resolve(app, name);
    writeFileSync(resolve(app,'app.json'), JSON.stringify({name:'Reader', app:{id:'dev.exact.reader',name:'Reader'},
      ...(policy && {web_previews:policy})}));
    writeFileSync(resolve(app,'app.contract'), body);
    const result = Bun.spawnSync([webPublisher(process.env.EXACT_BIN),'--static-web','build',app,'--out',site,'--json'], {cwd:root});
    expect(result.exitCode, result.stdout.toString()).toBe(0);
  };
  try {
    reader = Bun.serve({hostname:'127.0.0.1', port:0, fetch(request) {
      const path = new URL(request.url).pathname;
      return new Response(Bun.file(resolve(site, path === '/' ? 'index.html' : path.slice(1))));
    }});
    const allowed = `<meta name="responsive-embedded-sizing" content="allow-origins=${reader.url.origin}">`;
    preview = Bun.serve({hostname:'127.0.0.1', port:0, fetch: () =>
      new Response(page('').replace('<style>', allowed + '<style>'), {headers:{'content-type':'text/html;charset=utf-8'}})});
    const hosted = preview.url.href, origin = preview.url.origin;
    publish('sizes', `component App:
  state message = "data:text/html,first"
${sources.map(([source], i) => `  state s${i} = "${source}"`).join('\n')}
  state leading = " data:text/html;charset=utf-8,${written}"
  state split = "data:text/html;char\\tset=utf-8,${written}"
  action next:
    message = s0
  view:
    column:
      button "Next" press=next
      iframe src="${text}" sandbox="" width=200 height=90
      iframe src="${hosted}" sandbox="" width=200 height=90
      iframe src="${text}" sandbox="" width=200 frame-sizing="content-height"
      iframe src="${hosted}" sandbox="" width=200 frame-sizing="content-height"
      iframe src=message sandbox="" width=200 frame-sizing="content-height" max-height=240
${sources.map(([source], i) => `      iframe src="${source}" sandbox="" width=200 height=20
      iframe src=s${i} sandbox="" width=200 height=20`).join('\n')}
      iframe src=leading sandbox=""
      iframe src=split sandbox=""
`, {origins:['data:', origin]});
    for (const engine of ['chromium', 'firefox', 'webkit']) {
      browser = await suiteBrowser(engine);
      // Chromium measures a frame once it is on screen.
      const tab = await browser.newPage({viewport:{width:640, height:2100}});
      await tab.goto(reader.url.href);
      const heights = expected => tab.waitForFunction(expected => {
        const all = [...document.querySelectorAll('iframe,exact-preview')];
        return expected.every((height, i) => (all[i].shadowRoot?.querySelector('iframe') ?? all[i]).clientHeight === height);
      }, expected, {timeout:5000});
      const [changed] = await Promise.all([
        tab.waitForEvent('framenavigated', frame => frame.url().startsWith('data:')),
        tab.getByRole('button', {name:'Next'}).click(),
      ]);
      await changed.waitForLoadState('domcontentloaded');
      const fits = engine === 'chromium' || await tab.evaluate(() => CSS.supports('frame-sizing', 'content-height'));
      await heights(fits ? [90, 90, 480, 480, 240] : [90, 90, 150, 150, 150]);
      const pairs = await tab.evaluate(() => [...document.querySelectorAll('iframe,exact-preview')].slice(5)
        .map(host => (host.shadowRoot?.querySelector('iframe') ?? host).src));
      sources.forEach((_, i) => expect(pairs[2 * i + 1], engine).toBe(pairs[2 * i]));
      expect(pairs.slice(-2), engine).toEqual([undefined, undefined]);
      const shown = await Promise.all(tab.frames().filter(frame => frame.url().startsWith('data:'))
        .map(frame => frame.evaluate(() => [document.compatMode, document.body.innerText, !!document.body.querySelector('style')])));
      const expected = ['50% é', '50% é', '50% é', ...sources.flatMap(([, body]) => [body, body])];
      expect(shown.sort(), engine).toEqual(expected.sort().map(body => ['CSS1Compat', body, false]));
      await browser.close();
    }

    browser = await suiteBrowser();
    // A document in the page's own text opens no other frame to local documents.
    for (const [name, literal] of [['hosted', ''], ['mixed', 'sandbox=""'], ['managed', 'sandbox="" load=loaded']]) {
      publish(name, `component App:
  state url = "${hosted}"
  state count = 0
  action loaded:
    count = count + 1
  action next:
    url = "${text}"
  view:
    column:
      button "Next" press=next
      iframe src=url sandbox="" title="Bound"
      text count testId="loads"
${literal && `      iframe src="${text}" ${literal} title="Local"\n`}`, {origin});
      if (!literal) {
        const script = readFileSync(scriptIn(site,'exact-preview.*.mjs'), 'utf8');
        expect(script).not.toContain('responsive-embedded-sizing');
      }
      const tab = await browser.newPage();
      await tab.goto(reader.url.href);
      const csp = await tab.locator('meta[http-equiv="Content-Security-Policy"]').getAttribute('content');
      expect(csp).toBe('frame-src ' + (literal ? 'data: ' : '') + origin);
      if (name === 'managed') await tab.getByTestId('loads').filter({hasText:'1'}).waitFor({timeout:5000});
      const bound = tab.locator('iframe[title="Bound"]');
      await bound.waitFor({state:'attached'});
      await tab.getByRole('button', {name:'Next'}).click();
      await bound.waitFor({state:'detached', timeout:5000});
      await tab.close();
    }
  } finally {
    await browser?.close();
    preview?.stop(true);
    reader?.stop(true);
    rmSync(app, {recursive:true, force:true});
  }
}, 60000);

async function withPhoto(source, check, engine) {
  const app = mkdtempSync(resolve(tmpdir(), 'exact-photo-'));
  const out = resolve(app, 'out');
  let browser;
  try {
    copyFileSync(resolve(root,'apps/hello/app.json'),resolve(app,'app.json'));
    writeFileSync(resolve(app,'app.contract'), source);
    const build = Bun.spawnSync([webPublisher(process.env.EXACT_BIN),'--static-web','build',app,'--out',out,'--json'], {cwd:root});
    expect(build.exitCode, build.stdout.toString()).toBe(0);
    browser = await suiteBrowser(engine, engine === 'firefox' && process.env.FIREFOX_BIN ? {executablePath:process.env.FIREFOX_BIN} : {});
    const page = await browser.newPage({hasTouch:true});
    await page.route('http://localhost/**', route => {
      const path = new URL(route.request().url()).pathname;
      return route.fulfill({path:resolve(out,path === '/' ? 'index.html' : path.slice(1))});
    });
    await page.goto('http://localhost/');
    const photo = page.locator('[data-exact-gesture]').first();
    await page.waitForFunction(el => !!el.$gestureDetach, await photo.elementHandle(), {timeout:5000});
    await check(page, photo);
  } finally {
    await browser?.close();
    rmSync(app,{recursive:true,force:true});
  }
}

for (const position of [true, false]) {
  test('a standalone dblclick ' + (position ? 'reports the lift' : 'runs without arguments'), async () => {
    await withPhoto(`component App:
  state label = "waiting"
  action zoom${position ? '(e: TapEvent)' : ''}:
    label = ${position ? 'e.offsetX.toString() + "," + e.offsetY.toString()' : '"done"'}
  view:
    column width="100%" height="100%" justify-content="center" align-items="center":
      column width="100%" height="100%" border="6px solid red" gesture="tap(taps=2)" dblclick=zoom testId="photo":
        text label
`, async (page, photo) => {
      expect(await photo.evaluate(el => el.hasAttribute('data-exact-tap'))).toBe(position);
      const {x,y} = await photo.boundingBox();
      await page.touchscreen.tap(x+100,y+75);
      expect(await photo.textContent()).toBe('waiting');
      await page.touchscreen.tap(x+100,y+75);
      expect(await photo.textContent()).toBe(position ? '94,69' : 'done');
    });
  }, 60000);
}

test('a standalone dblclick zooms around the tapped point', async () => {
  await withPhoto(`component App:
  state x = 0
  state y = 0
  state scale = 1
  action zoom(e: TapEvent):
    x = (200 - e.offsetX) * 1.6
    y = (100 - e.offsetY) * 1.6
    scale = 2.6
  view:
    column width=400 height=200 gesture="tap(taps=2)" dblclick=zoom scale=scale translate=\`\${x}px \${y}px\`:
      text "Photo"
`, async (page, photo) => {
    const {x,y} = await photo.boundingBox();
    await page.touchscreen.tap(x+100,y+75);
    await page.touchscreen.tap(x+100,y+75);
    const box = await photo.boundingBox();
    expect([box.width,box.height]).toEqual([1040,520]);
    expect([box.x+260,box.y+195]).toEqual([x+100,y+75]);
  });
}, 60000);

test('framed photos pass the lift to bare and curried actions', async () => {
  const source = readFileSync(resolve(root,'contract/tests/fixtures/tap-positions.contract'),'utf8');
  await withPhoto(source, async page => {
    const photos = page.locator('[data-exact-tap]');
    expect(await photos.count()).toBe(2);
    for (const [i, expected] of ['100','107'].entries()) {
      const {x,y} = await photos.nth(i).boundingBox();
      await page.touchscreen.tap(x+100,y+40);
      await page.touchscreen.tap(x+100,y+40);
      expect(await page.getByTestId('result').textContent()).toBe(expected);
    }
  });
}, 60000);

test('the motion guide zooms at the panned centre and keeps the scale on the next drag', async () => {
  const guide = readFileSync(resolve(root,'docs/site/pages/motion.md'),'utf8');
  const [source] = guide.match(/component Photo:\n[^]*?(?=\n```)/);
  await withPhoto(source.replace('component Photo:', 'component App:')+'\n', async (page, photo) => {
    const drag = async () => {
      await page.mouse.move(70,76);
      await page.mouse.down();
      await page.mouse.move(86,76);
      await page.mouse.move(106,76);
      await page.mouse.up();
      await photo.evaluate(el => Promise.all(el.getAnimations().map(a => a.finished)));
      const {x,width} = await photo.boundingBox();
      return [x+width/2,width];
    };
    expect(await drag()).toEqual([136,200]);
    await page.touchscreen.tap(136,76);
    await page.touchscreen.tap(136,76);
    const {x,width} = await photo.boundingBox();
    expect([[x+width/2,width],await drag()]).toEqual([[136,520],[156,520]]);
  });
}, 60000);

test('the viewer in the motion guide pages with one pan and closes with the other', async () => {
  const guide = readFileSync(resolve(root,'docs/site/pages/motion.md'),'utf8');
  const [source] = guide.match(/component Viewer:\n[^]*?(?=\n```)/);
  await withPhoto(source.replace('component Viewer:', 'component App:')+'\n', async (page, photo) => {
    const {x, y} = await photo.boundingBox();
    const cdp = await page.context().newCDPSession(page);
    const drag = async path => {
      const touch = (type, ...at) => cdp.send('Input.dispatchTouchEvent', {
        type, touchPoints: at.map(([dx, dy]) => ({x: x + 60 + dx, y: y + 40 + dy})),
      });
      await touch('touchStart', [0, 0]);
      for (const at of path) await touch('touchMove', at);
      await touch('touchEnd');
    };
    // Both paths start down and end at the same point. The first direction to win decides.
    const end = [[40, 120], [40, 190]];
    await drag([[0, 10], [-44, 10], ...end]);
    await page.getByText('Photo 4').waitFor({timeout: 5000});
    await photo.evaluate(el => Promise.all(el.getAnimations().map(a => a.finished)));
    // 12 px across come before 30 px down, so this one pages too.
    await drag([[0, 10], [13, 20], [-60, 120], [-60, 245]]);
    await page.getByText('Photo 5').waitFor({timeout: 5000});
    await photo.evaluate(el => Promise.all(el.getAnimations().map(a => a.finished)));
    await drag([[0, 10], [0, 44], ...end]);
    await page.getByText('Closed').waitFor({timeout: 5000});
  });
}, 60000);

const hold = ' gesture="long-press(duration=0.2)" longpress=hold';
for (const [name, outer, inner] of [['a button with', hold, ''], ['a button around', '', hold]]) {
  test(name + ' a long press takes no press from a hold', async () => {
    await withPhoto(`component App:
  state presses = 0
  state holds = 0
  action press:
    presses = presses + 1
  action hold:
    holds = holds + 1
  view:
    button press=press${outer} padding=0 width=300 height=120:
      box width=300 height=60${inner}:
        text \`\${presses} presses, \${holds} holds\`
`, async page => {
      const button = page.getByRole('button');
      const {x, y} = await button.boundingBox();
      // The second hold ends in the button beside the box that was held.
      for (const [end, expected] of [[30, '0 presses, 1 holds'], [90, '0 presses, 2 holds']]) {
        await page.mouse.move(x + 20, y + 30);
        await page.mouse.down();
        await page.getByText(expected).waitFor({timeout: 5000});
        await page.mouse.move(x + 20, y + end);
        await page.mouse.up();
        expect(await button.textContent()).toBe(expected);
      }
      // A press from the keyboard passes and leaves the mouse's click taken.
      await page.mouse.move(x + 20, y + 30);
      await page.mouse.down();
      await page.getByText('0 presses, 3 holds').waitFor({timeout: 5000});
      await button.focus();
      await page.keyboard.press('Enter');
      expect(await button.textContent()).toBe('1 presses, 3 holds');
      await page.mouse.up();
      expect(await button.textContent()).toBe('1 presses, 3 holds');
      await page.mouse.click(x + 20, y + 30);
      expect(await button.textContent()).toBe('2 presses, 3 holds');
    });
  }, 60000);
}

test('a sheet takes each finger drag after its release writes the style again', async () => {
  await withPhoto(`component App:
  state sheet = 0
  state drags = 0
  action settle(target: number, velocity: number):
    sheet = target
    drags = drags + 1
  view:
    column width=300 height=60 gesture="detents(translate, 0, 120)" detentrelease=settle translate=\`0px \${sheet}px\`:
      text \`\${sheet} after \${drags}\` testId="count"
`, async (page, sheet) => {
    const cdp = await page.context().newCDPSession(page);
    for (const expected of ['120 after 1', '0 after 2']) {
      const {x, y} = await sheet.boundingBox(), way = expected.startsWith('0') ? -1 : 1;
      const touch = (type, ...at) => cdp.send('Input.dispatchTouchEvent', {
        type, touchPoints: at.map(at => ({x: x + 150, y: y + 30 + way * at})),
      });
      await touch('touchStart', 0);
      for (const at of [20, 60, 110]) await touch('touchMove', at);
      await touch('touchEnd');
      await page.getByText(expected).waitFor({timeout: 5000});
      await sheet.evaluate(el => Promise.all(el.getAnimations().map(a => a.finished)));
    }
  });
}, 60000);

for (const engine of ['chromium', 'firefox']) test(engine + ' returns a released pan to the place in its style', async () => {
  await withPhoto(`component App:
  state place = 160
  state size = 56
  state count = 0
  action move(to: number):
    place = to
  state kept = 160
  action other:
    count = count + 1
  action drop(vx: number, vy: number, e: PanEvent):
    kept = kept + e.dx
  view:
    column:
      box width=\`\${size}px\` height=56 touch-action="pan-y pinch-zoom" gesture="pan(x)" translate=\`\${place}px 0px\`
      box width=56 height=56 gesture="pan(x)" translate=\`\${kept}px 0px\` panrelease=drop testId="kept"
      button "Near" press=move(40)
      button "Held" press=move(90)
      button "Far" press=move(160)
      button "Other" press=other
      text \`\${count} others\`
`, async (page, box) => {
    const left = () => box.evaluate(el => el.getBoundingClientRect().x);
    // The mouse holds the box, so a script presses the buttons.
    const press = name => page.getByRole('button', {name}).evaluate(el => el.click());
    const drag = async (from, edit, to, springs = 1) => {
      await page.mouse.move(from + 20, 20);
      await page.mouse.down();
      // The pan counts from the first move.
      await page.mouse.move(from + 40, 20);
      await page.mouse.move(from + 90, 20);
      expect(await left()).toBe(from + 50);
      if (edit) await press(edit);
      expect(await left()).toBe(from + 50);
      await page.mouse.up();
      if (springs) expect(await box.evaluate(el => el.getAnimations().length)).toBe(1);
      else expect(await left()).toBe(to);
      await box.evaluate(el => Promise.all(el.getAnimations().map(a => a.finished)));
      expect(await left()).toBe(to);
      await press('Other');
      expect(await left()).toBe(to);
    };
    expect(await left()).toBe(160);
    await drag(160, null, 160);
    await press('Near');
    await drag(40, null, 40);
    await drag(40, 'Far', 160);
    await drag(160, 'Near', 40);
    // The page writes the style that the box already has under the mouse.
    await drag(40, 'Held', 90, 0);
    await page.emulateMedia({reducedMotion: 'reduce'});
    await drag(90, null, 90, 0);
    await page.emulateMedia({reducedMotion: 'no-preference'});
    expect(await page.getByText('6 others').count()).toBe(1);
    // The release action writes the place where the mouse lets go.
    const kept = page.getByTestId('kept');
    await page.mouse.move(180, 76);
    await page.mouse.down();
    await page.mouse.move(200, 76);
    await page.mouse.move(250, 76);
    await page.mouse.up();
    expect(await kept.evaluate(el => [el.getBoundingClientRect().x, el.getAnimations().length])).toEqual([210, 0]);
  }, engine);
}, 60000);

test('a page update leaves the height that a finger holds', async () => {
  // The second finger ends the pan alone. The style has the touch-action that the gestures need.
  await withPhoto(`component App:
  state wide = 200
  action widen:
    wide = wide + 10
  view:
    column:
      box width=\`\${wide}px\` height=100 touch-action="none" gesture="pan(x); height-drag(min=0, max=400, detents=60 400); pinch(min-delta=0); simultaneous(0,1); simultaneous(1,2); exclusive(2,0)"
      button "Wider" press=widen
`, async (page, box) => {
    const cdp = await page.context().newCDPSession(page);
    const touch = (type, ...at) => cdp.send('Input.dispatchTouchEvent', {
      type, touchPoints: at.map(([x, y], id) => ({id, x, y})),
    });
    const place = () => box.evaluate(el => [el.offsetWidth, el.offsetHeight, el.getBoundingClientRect().x]);
    const widen = () => page.getByRole('button', {name: 'Wider'}).evaluate(el => el.click());
    await touch('touchStart', [80, 30]);
    for (const at of [[90, 40], [100, 60]]) await touch('touchMove', at);
    expect(await place()).toEqual([200, 80, 10]);
    await widen();
    expect(await place()).toEqual([210, 80, 10]);
    await touch('touchStart', [100, 60], [150, 60]);
    for (const width of [220, 230]) {
      await widen();
      expect(await place()).toEqual([width, 80, 0]);
    }
    await touch('touchEnd');
  });
}, 60000);

const pan = ' gesture="pan" panrelease=pan', tap = ' gesture="tap(taps=2)" dblclick=tap';
for (const [name, outer, inner] of [
  ['a button with a gesture of its own', pan, ''],
  // The gesture inside hears of the button's drag first.
  ['a button with a gesture of its own and one inside it', pan, tap],
  ['a button around a gesture', '', pan],
]) test(name + ' takes no press from a drag', async () => {
  await withPhoto(`component App:
  state presses = 0
  state drags = 0
  action press:
    presses = presses + 1
  action pan(vx: number, vy: number):
    drags = drags + 1
${inner === tap ? '  action tap:\n    presses = presses + 10\n' : ''}  view:
    button press=press${outer} padding=0 width=300 height=60:
      box width=300 height=60${inner}:
        text \`\${presses} presses, \${drags} drags\`
`, async page => {
    const button = page.getByRole('button');
    const {x, y} = await button.boundingBox();
    // An unsteady press moves less than 10 px. It is a drag for the gesture and a press as well.
    for (const [distance, expected] of [[80, '0 presses, 1 drags'], [8, '1 presses, 2 drags']]) {
      await page.mouse.move(x + 20, y + 30);
      await page.mouse.down();
      await page.mouse.move(x + 20 + distance, y + 30, {steps: 4});
      await page.mouse.up();
      expect(await button.textContent()).toBe(expected);
      await button.evaluate(el => Promise.all(el.getAnimations({subtree:true}).map(a => a.finished)));
    }
    await button.focus();
    await page.keyboard.press('Enter');
    expect(await button.textContent()).toBe('2 presses, 2 drags');
  });
}, 60000);

test('hover gives the box of an inline element in the line under the pointer', async () => {
  await withPhoto(`component App:
  state over = ""
  action hear(inside: bool, e: HoverEvent):
    over = \`\${inside} \${e.x} \${e.y} \${e.width} \${e.height} \${e.pointerType}\`
  action tapped:
    over = "tapped"
  view:
    column width=190 gesture="tap(taps=2)" dblclick=tapped:
      text:
        text "Run "
        text "a command that goes on in a second line" border="2px solid #0000ff" hover=hear testId="run"
      text over testId="over"
`, async page => {
    const lines = await page.getByTestId('run').evaluate(el =>
      [...el.getClientRects()].map(q => [q.x, q.y, q.width, q.height]));
    expect(lines.length).toBeGreaterThan(1);
    const over = page.getByTestId('over');
    for (const [x, y, width, height] of [lines[0], lines.at(-1)]) {
      await page.mouse.move(x + width / 2, y + height / 2);
      await over.getByText(`true ${x} ${y} ${width} ${height} mouse`).waitFor({timeout: 5000});
      await page.mouse.move(350, 500);
      await over.getByText('false 0 0 0 0 mouse').waitFor({timeout: 5000});
    }
  });
}, 60000);

for (const [name, outer, clauses] of [
  ['around a button', true, 'swipe(both, knee=64, cancel-press=knee)'],
  ['on a button', false, 'tap(taps=2); swipe(both, cancel-press=knee, knee=25%)'],
]) {
  test('a swipe ' + name + ' with cancel-press=knee takes the press at its knee', async () => {
    const swipe = ` gesture="${clauses}"` + ' swipeleft=grade("Again") swiperight=grade("Good")';
    await withPhoto(`component App:
  state log = "-"
  action show:
    log = log + " Answer"
  action grade(value: string):
    log = log + " " + value
  view:
    column padding-left=100:
      box width=300 height=120${outer ? swipe : ''}:
        button "Show answer" press=show width=300 height=120${outer ? '' : swipe}
      text log testId="log"
`, async (page, card) => {
      const {x, y} = await card.boundingBox();
      const cdp = await page.context().newCDPSession(page);
      const lift = (x, y) => cdp.send('Input.dispatchMouseEvent', {type: 'mouseReleased', x, y, button: 'left', clickCount: 1});
      let log = '-';
      // The drag counts from its first move past 4 px, which is 5 px on either side.
      for (const [way, added, up] of [
        [[], ' Answer'],
        [[5, 45], ' Answer'],
        // The release itself can be the first sample past the knee, or short of it.
        [[5, 45], ' Good', 95],
        [[-5, -45], ' Again', -95],
        [[5, 95], '', 25],
        [[5, 95, 25], ''],
        [[-5, -95, -5], ''],
        [[5, 95], ' Good'],
        [[-5, -95], ' Again'],
        [[], ' Answer'],
      ]) {
        await page.mouse.move(x + 150, y + 60);
        await page.mouse.down();
        for (const at of way) await page.mouse.move(x + 150 + at, y + 60);
        await lift(x + 150 + (up ?? way.at(-1) ?? 0), y + 60);
        log += added;
        expect(await page.getByTestId('log').textContent(), way.join()).toBe(log);
        await card.evaluate(el => Promise.all(el.getAnimations().map(a => a.finished)));
      }
    });
  }, 60000);
}

test('a page changes the cues of a swipe that is held', async () => {
  await withPhoto(`component App:
  state cues = false
  state log = "-"
  action toggle:
    cues = !cues
  action grade(value: string):
    log = log + " " + value
  view:
    column padding-left=100:
      box width=300 height=120 testId="card" gesture=(cues ? "swipe(both, knee=64, haptic=both)" : "swipe(both, knee=64, haptic=none)") swipeleft=grade("Again") swiperight=grade("Good"):
        text "Card"
      button "Cues" press=toggle
      text log testId="log"
`, async page => {
    await page.evaluate(() => {
      window.cues = [];
      Object.defineProperty(navigator, 'vibrate', {value: pattern => { window.cues.push(pattern); return true; }});
    });
    const card = page.getByTestId('card');
    const {x, y} = await card.boundingBox();
    const to = at => page.mouse.move(x + 150 + at, y + 60);
    const toggle = async () => { await page.getByRole('button').focus(); await page.keyboard.press('Enter'); };
    const cues = () => page.evaluate(() => window.cues.splice(0));
    const settled = () => card.evaluate(el => Promise.all(el.getAnimations().map(a => a.finished)));
    await to(0);
    await page.mouse.down();
    await to(5);
    await to(95);
    expect(await cues()).toEqual([]);
    const held = await card.evaluate(el => el.style.translate);
    await toggle();
    expect(await cues()).toEqual([]);
    expect(await card.evaluate(el => el.style.translate)).toBe(held);
    await to(35);
    expect(await cues()).toEqual([12]);
    await page.mouse.up();
    expect(await page.getByTestId('log').textContent()).toBe('-');
    await settled();
    await to(0);
    await page.mouse.down();
    await to(-5);
    await to(-95);
    await to(-35);
    expect(await cues()).toEqual([12, 12]);
    await toggle();
    await to(-95);
    expect(await cues()).toEqual([]);
    await page.mouse.up();
    expect(await page.getByTestId('log').textContent()).toBe('- Again');
  });
}, 60000);

test('a change of cues keeps the place that the same update writes', async () => {
  await withPhoto(`component App:
  state cues = false
  action toggle:
    cues = !cues
  view:
    column padding-left=100:
      box width=300 height=120 testId="card" translate=(cues ? "40px 0px" : "0px 0px") gesture=(cues ? "swipe(both, knee=64, haptic=both)" : "swipe(both, knee=64, haptic=none)"):
        text "Card"
      button "Cues" press=toggle
`, async page => {
    const card = page.getByTestId('card');
    await page.getByRole('button').click();
    const {x, y} = await card.boundingBox();
    expect(x).toBe(140);
    await page.mouse.move(x + 150, y + 60);
    await page.mouse.down();
    await page.mouse.move(x + 155, y + 60);
    await page.mouse.move(x + 175, y + 60);
    expect((await card.boundingBox()).x).toBe(160);
    await page.mouse.up();
  });
}, 60000);
