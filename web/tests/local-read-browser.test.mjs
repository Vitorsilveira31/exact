import {expect, test} from 'bun:test';
import {cpSync, mkdirSync, mkdtempSync, rmSync, writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {dirname, join} from 'node:path';
import {suiteBrowser} from '../../tools/browser/launch.mjs';
import {staticPublication} from '../serve/static-publication.mjs';
import {webPublisher} from './support/browser.mjs';

const fixture = join(import.meta.dir, 'fixtures/local-read');

for (const dev of [false, true]) test('a routed local read keeps its guard and latest answer, dev=' + dev, async () => {
  const root = mkdtempSync(join(tmpdir(), 'exact-local-read-'));
  const out = join(root, 'site');
  let browser, server;
  try {
    const built = Bun.spawnSync([webPublisher(process.env.EXACT_WEB_PUBLISHER), '--static-web', 'build',
      fixture, ...dev ? ['--dev'] : [], '--out', out, '--json']);
    expect(built.exitCode, built.stdout.toString().slice(0, 1300)).toBe(0);
    writeFileSync(out + '.json', built.stdout);
    const serve = staticPublication(out);
    server = Bun.serve({hostname: '127.0.0.1', port: 0, fetch: async request => {
      const {pathname} = new URL(request.url);
      const {found} = await serve(pathname);
      const type = /\.m?js$/.test(pathname) ? 'text/javascript' : 'text/html; charset=utf-8';
      return new Response(found.body, {headers: {'Content-Type': type}});
    }});
    browser = await suiteBrowser();
    const page = await browser.newPage(), errors = [];
    page.setDefaultTimeout(5000);
    page.on('pageerror', error => errors.push(error.message));
    const shows = (id, text) => page.getByTestId(id).and(page.getByText(text, {exact: true})).waitFor();
    const asks = names => page.waitForFunction(
      names => JSON.stringify(window.replies?.map(([name]) => name)) === names, JSON.stringify(names));
    const answer = (index, value) => page.evaluate(async ([index, value]) => {
      window.replies[index][1](value);
      await new Promise(done => requestAnimationFrame(() => requestAnimationFrame(done)));
    }, [index, value]);

    await page.goto(new URL('/cards', server.url).href);
    await asks(['signedIn', 'red']);
    await shows('screen', 'Waiting');
    await answer(0, true);
    await shows('screen', 'Cards');

    await page.getByText('Blue', {exact: true}).click();
    await page.getByText('Green', {exact: true}).click();
    await asks(['signedIn', 'red', 'blue', 'green']);
    await answer(3, 'green card');
    await shows('page', 'green card');
    await answer(2, 'blue card');
    await answer(1, 'red card');
    await shows('page', 'green card');

    await page.getByText('Refresh', {exact: true}).click();
    await asks(['signedIn', 'red', 'blue', 'green', 'green']);
    await answer(4, 'new green card');
    await shows('page', 'new green card');
    await shows('screen', 'Cards');
    expect(errors).toEqual([]);
  } finally {
    await browser?.close();
    server?.stop(true);
    rmSync(root, {recursive: true, force: true});
  }
}, 30000);

// The worker answers with the text of the file beside it.
const viewer = {
  'app.json': '{"app":{"id":"test.viewer","name":"Viewer"},"packages":["local/viewer"]}',
  'app.contract': `use viewer-view from "local/viewer"
component App:
  view:
    viewer-view height=60
`,
  'modules/viewer/module.contract': 'module:\n  view viewer-view:\n    prop label: string = ""\n',
  'modules/viewer/web/index.mjs': `import { moduleURL } from "exact:modules";
export const roster = {"viewer-view": {view: class {
  constructor({element}) {
    const button = element.appendChild(document.createElement("button"));
    button.textContent = "Load";
    button.onclick = () => {
      const worker = new Worker(moduleURL("worker.mjs"), {type: "module"});
      worker.onmessage = ({data}) => { button.textContent = data; worker.terminate(); };
      worker.onerror = () => { button.textContent = "failed"; };
    };
  }
}}};
`,
  'modules/web/worker.mjs': `const reply = await fetch(new URL("./model.bin", import.meta.url));
postMessage(reply.ok ? await reply.text() : "missing");
`,
  'modules/web/model.bin': 'first model',
};

function viewerApp(root) {
  const app = join(root, 'app');
  for (const [name, text] of Object.entries(viewer)) {
    mkdirSync(dirname(join(app, name)), {recursive: true});
    writeFileSync(join(app, name), text);
  }
  return app;
}

async function loads(page, text) {
  await page.getByRole('button', {name: 'Load'}).click();
  await page.getByRole('button', {name: text, exact: true}).waitFor();
}

for (const dev of [false, true]) test('a local view starts a worker of modules/web under a base path and from an older deployment, dev=' + dev, async () => {
  const root = mkdtempSync(join(tmpdir(), 'exact-module-url-'));
  const app = viewerApp(root), site = join(root, 'site');
  let browser, server;
  try {
    // A deployment adds its files to those of the one before.
    const deploy = name => {
      const out = join(root, name);
      const built = Bun.spawnSync([webPublisher(process.env.EXACT_WEB_PUBLISHER), '--static-web', 'build', app,
        ...dev ? ['--dev'] : [], '--out', out, '--json']);
      expect(built.exitCode, built.stdout.toString().slice(0, 1300)).toBe(0);
      cpSync(out, site, {recursive: true});
    };
    deploy('first');
    server = Bun.serve({hostname: '127.0.0.1', port: 0, fetch: async ({url}) => {
      const path = new URL(url).pathname;
      const file = Bun.file(join(site, path.replace(/^\/docs\/viewer\//, '') || 'index.html'));
      return path.startsWith('/docs/viewer/') && await file.exists() ? new Response(file) : new Response(null, {status: 404});
    }});
    browser = await suiteBrowser();
    const url = new URL('/docs/viewer/', server.url).href;
    const [older, newer] = [await browser.newPage(), await browser.newPage()];
    for (const page of [older, newer]) page.setDefaultTimeout(10000);
    await older.goto(url);
    await older.getByRole('button', {name: 'Load'}).waitFor();

    writeFileSync(join(app, 'modules/web/model.bin'), 'second model');
    deploy('second');
    await newer.goto(url);
    await loads(newer, 'second model');
    await loads(older, 'first model');
  } finally {
    await browser?.close();
    server?.stop(true);
    rmSync(root, {recursive: true, force: true});
  }
}, 60000);

const pages = Array.from({length: 8}, (_, index) => `page${index}`);
const routedViewer = `use viewer-view from "local/viewer"
routes nav:
  home "/" Home
${pages.map((page, index) => `  ${page} "/${page}" Page${index}`).join('\n')}
  notfound Missing
component App:
  view:
    main navigationKey=\`\${top(nav).id}\`:
      outlet
component Home:
  state count = 0
  action add:
    count = count + 1
  view:
    column:
      button \`Pressed \${count}\` press=add
      viewer-view height=60
${pages.map((page, index) => `component Page${index}:\n  view:\n    text "${page}"`).join('\n')}
component Missing:
  view:
    text "Missing"
`;

for (const [kind, manifest, contract] of [
  ['regions', {}, routedViewer],
  ['head_policies', {host: {web: {head: [{meta: {name: 'author', content: 'Viewer'}}], csp: {'img-src': ['https://images.example']}}}},
    viewer['app.contract']],
  ['reader_policies', {web_live_markdown: true}, `use viewer-view from "local/viewer"
component App:
  state note = "*one*"
  action change:
    note = "*two*"
  view:
    column:
      text note markup="markdown"
      button "Change" press=change
      viewer-view height=60
`],
]) test('the recorded policy lets a local view start its worker: ' + kind, async () => {
  const root = mkdtempSync(join(tmpdir(), 'exact-module-policy-'));
  const app = viewerApp(root), out = join(root, 'site');
  let browser, server;
  try {
    writeFileSync(join(app, 'app.json'), JSON.stringify({...JSON.parse(viewer['app.json']), ...manifest}));
    writeFileSync(join(app, 'app.contract'), contract);
    const provider = viewer['modules/viewer/web/index.mjs'];
    writeFileSync(join(app, 'modules/viewer/web/index.mjs'), provider + 'globalThis.moduleURL = moduleURL;\n');
    const build = to => {
      const built = Bun.spawnSync([webPublisher(process.env.EXACT_WEB_PUBLISHER), '--static-web', 'build', app, '--out', to, '--json']);
      expect(built.exitCode, built.stdout.toString().slice(0, 1300)).toBe(0);
      writeFileSync(to + '.json', built.stdout);
      return JSON.parse(built.stdout).result;
    };
    expect(build(out)[kind]).toBeDefined();
    const serve = staticPublication(out);
    server = Bun.serve({hostname: '127.0.0.1', port: 0, fetch: async request => {
      const {pathname} = new URL(request.url), {found} = await serve(pathname);
      if (!found) return new Response(null, {status: 404});
      const headers = {'Content-Type': /\.m?js$/.test(pathname) ? 'text/javascript' : 'text/html; charset=utf-8'};
      if (found.policy) headers['Content-Security-Policy'] = found.policy;
      return new Response(found.body, {headers});
    }});
    browser = await suiteBrowser();
    const page = await browser.newPage();
    page.setDefaultTimeout(10000);
    const response = await page.goto(server.url.href);
    await loads(page, 'first model');
    expect(response.headers()['content-security-policy']).toContain("; worker-src 'self';");

    const results = await page.evaluate(names => names.map(name => {
      try { return globalThis.moduleURL(name); } catch (error) { return error.message; }
    }), ['data/50%.bin', '../../index.html', '..\\index.html', '/index.html', 'https://other.example/worker.mjs']);
    expect(results.shift()).toMatch(/\/exact-app-modules\/[0-9a-f]{12}\/data\/50%25\.bin$/);
    for (const refusal of results) expect(refusal).toContain('is outside modules/web');

    // Without the import, the policy keeps workers out.
    writeFileSync(join(app, 'modules/viewer/web/index.mjs'), 'export const roster = {"viewer-view": {view: class {}}};\n');
    build(out + '-plain');
    const {found} = await staticPublication(out + '-plain')('/');
    expect(found.policy).toContain("; worker-src 'none';");
  } finally {
    await browser?.close();
    server?.stop(true);
    rmSync(root, {recursive: true, force: true});
  }
}, 60000);
