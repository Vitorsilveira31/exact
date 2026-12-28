import {afterAll, beforeAll, describe, expect, test} from 'bun:test';
import {mkdirSync, mkdtempSync, rmSync, writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join, resolve} from 'node:path';
import {suiteBrowser} from '../../tools/browser/launch.mjs';
import {webPublisher} from './support/browser.mjs';

const root = resolve(import.meta.dir, '../..');

const site = ({sources, data, home}) => `type Post = { id: number, title: string }
${sources}routes nav:
  home "/" render=build
  about "/about" render=build
component App:
${data}  view:
    main:
      if top(nav).name == "home":
        column:
          h1 "Home"
          link "About" href="/about"
${home}
      else:
        column:
          h1 "About"
          link "Home" href="/"
`;
const posts = `source posts() -> Post[]:
  origin serving
  url "/api/posts"
`;
const latest = '  resource latest = posts() as shape Post[] else empty()\n';
const rows = `          text (pending(latest) ? "Loading" : "Ready") testId="status"
          for post in latest key=post.id:
            text post.title testId="post"`;

// Each app shows its data on the first of two pages.
const apps = {
  read: site({sources: posts, data: latest, home: rows}),
  send: site({
    sources: `${posts}source add(title: string) -> number:
  method "POST"
  origin serving
  url "/api/posts"
  body "json"
`,
    data: `${latest}  mutation added as shape number refreshes latest
  action press:
    send added = add("Third")
`,
    home: `${rows}\n          button "Add" press=press`,
  }),
  again: site({
    sources: posts,
    data: `${latest}  state presses = 0
  action again:
    presses = presses + 1
    refresh latest
`,
    home: `${rows}\n          button "Again" press=again`,
  }),
  choose: site({
    sources: posts.replace('posts()', 'posts(about: string)').replace('/api/posts', '/api/posts?about={about}'),
    data: `  state topic = "all"
${latest.replace('posts()', 'posts(topic)')}  action choose:
    topic = topic == "web" ? "all" : "web"
`,
    home: `${rows}\n          button "Topic" press=choose`,
  }),
  list: site({sources: posts, data: latest, home: `          text (pending(latest) ? "Loading" : "Ready") testId="status"
          list virtualized=true height=300 estimated-item-height=40 aria-label="Posts":
            for post in latest key=post.id:
              text post.title height=40 testId="post"`}),
  stream: site({
    sources: `source changes() -> Post:
  origin serving
  url "/api/changes"
`,
    data: `  state titles: string[] = []
  resource change = changes() as shape Post else empty()
  action record:
    titles = titles.concat([change.title])
`,
    home: `          text (titles.length == 0 ? "Loading" : "Ready") testId="status"
          for title in titles key=title:
            text title testId="post"`,
  }),
};
const streams = {event_streams: {change: {on_event: 'record', idle_ms: 60000}}};

/** The published files at `out`, and an API whose reads wait until `answer` is called. */
function serve(out) {
  const titles = ['First', 'Second'], reads = [];
  const held = Promise.withResolvers();
  const list = () => titles.map((title, id) => ({id, title}));
  const server = Bun.serve({hostname: '127.0.0.1', port: 0, async fetch(request) {
    const {pathname, searchParams} = new URL(request.url);
    if (request.method === 'POST') {
      titles.push((await request.json()).title);
      return Response.json(titles.length);
    }
    if (pathname.startsWith('/api/')) {
      reads.push(pathname);
      await held.promise;
      return pathname === '/api/posts' ? Response.json(searchParams.get('about') === 'web' ? list().slice(1) : list())
        : new Response(list().map(post => `data: ${JSON.stringify(post)}\n\n`).join(''), {
          headers: {'content-type': 'text/event-stream'}});
    }
    const file = Bun.file(join(out, pathname, /\.\w+$/.test(pathname) ? '' : 'index.html'));
    return await file.exists() ? new Response(file) : new Response(null, {status: 404});
  }});
  return {server, reads, titles, answer: held.resolve};
}

describe('a site of built pages reads live data on the page that shows it', () => {
  let dir;
  const built = {};
  function build(name, source, config) {
    const app = join(dir, name), out = join(app, 'site');
    mkdirSync(app);
    writeFileSync(join(app, 'app.json'), JSON.stringify({name: 'Site', app: {id: 'dev.exact.site', name: 'Site'}, ...config}));
    writeFileSync(join(app, 'app.contract'), source);
    const {stdout, stderr} = Bun.spawnSync([webPublisher(process.env.EXACT_WEB_PUBLISHER), '--static-web', 'build', app,
      '--out', out, '--json'], {cwd: root});
    expect(JSON.parse(stdout.toString()).verdict, stdout.toString() + stderr.toString()).toBe('pass');
    return out;
  }
  beforeAll(() => {
    dir = mkdtempSync(join(tmpdir(), 'exact-page-data-'));
    for (const [name, source] of Object.entries(apps)) built[name] = build(name, source, name === 'stream' ? streams : {});
  }, 120000);
  afterAll(() => { if (dir) rmSync(dir, {recursive: true, force: true}); });

  for (const engine of ['chromium', 'firefox']) test(engine, async () => {
    const browser = await suiteBrowser(engine);
    try {
      for (const name of Object.keys(apps)) {
        const {server, reads, titles: posted, answer} = serve(built[name]);
        const page = await browser.newPage(), errors = [], documents = [];
        page.setDefaultTimeout(5000);
        page.on('pageerror', error => errors.push(error.message));
        page.on('request', request => { if (request.isNavigationRequest()) documents.push(new URL(request.url()).pathname); });
        const shown = titles => page.waitForFunction(titles =>
          [...document.querySelectorAll('[data-testid=post]')].map(node => node.textContent).join() === titles, titles.join());
        const status = () => page.getByTestId('status').textContent();
        try {
          await page.goto(new URL('/about', server.url).href);
          await page.getByRole('link', {name: 'Home'}).click();
          await page.getByRole('heading', {name: 'Home'}).waitFor();
          expect(await status(), name).toBe('Loading');
          answer();
          const titles = ['First', 'Second'];
          await shown(titles);
          expect(await status(), name).toBe('Ready');
          expect(reads.length, name).toBe(1);
          if (name === 'send') {
            await page.getByRole('button', {name: 'Add'}).click();
            titles.push('Third');
            await shown(titles);
          }
          if (name === 'again') {
            posted.push('Third');
            await page.getByRole('button', {name: 'Again'}).click();
            titles.push('Third');
            await shown(titles);
          }
          if (name === 'choose') {
            await page.getByRole('button', {name: 'Topic'}).click();
            await shown(['Second']);
            await page.getByRole('button', {name: 'Topic'}).click();
            await shown(titles);
            expect(reads.length, name).toBe(3);
          }
          const before = reads.length;
          await page.getByRole('link', {name: 'About'}).click();
          await page.getByRole('heading', {name: 'About'}).waitFor();
          expect(reads.length, name).toBe(before);
          expect(documents, name).toEqual(['/about', '/', '/about']);
          await page.goBack();
          await page.getByRole('heading', {name: 'Home'}).waitFor();
          await shown(titles);
          expect(errors, name).toEqual([]);
        } finally {
          await page.close();
          server.stop(true);
        }
      }
    } finally { await browser.close(); }
  }, 60000);
});
