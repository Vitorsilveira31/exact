import {expect, test} from 'bun:test';
import {cpSync, mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {dirname, join} from 'node:path';
import {suiteBrowser} from '../../tools/browser/launch.mjs';
import {staticPublication} from '../serve/static-publication.mjs';
import {webPublisher} from './support/browser.mjs';

const fixture = join(import.meta.dir, 'fixtures/local-read');

function serveSite(out) {
  const serve = staticPublication(out);
  return Bun.serve({hostname: '127.0.0.1', port: 0, fetch: async request => {
    const {pathname} = new URL(request.url);
    const {found} = await serve(pathname);
    const type = /\.m?js$/.test(pathname) ? 'text/javascript' : 'text/html; charset=utf-8';
    return new Response(found.body, {headers: {'Content-Type': type}});
  }});
}

for (const dev of [false, true]) test('a routed local read keeps its guard and latest answer, dev=' + dev, async () => {
  const root = mkdtempSync(join(tmpdir(), 'exact-local-read-'));
  const out = join(root, 'site');
  let browser, server;
  try {
    const built = Bun.spawnSync([webPublisher(process.env.EXACT_WEB_PUBLISHER), '--static-web', 'build',
      fixture, ...dev ? ['--dev'] : [], '--out', out, '--json']);
    expect(built.exitCode, built.stdout.toString().slice(0, 1300)).toBe(0);
    writeFileSync(out + '.json', built.stdout);
    server = serveSite(out);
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

function writeApp(root, files) {
  const app = join(root, 'app');
  for (const [name, text] of Object.entries(files)) {
    mkdirSync(dirname(join(app, name)), {recursive: true});
    writeFileSync(join(app, name), text);
  }
  return app;
}

async function loads(page, text) {
  await page.getByRole('button', {name: 'Load'}).click();
  await page.getByRole('button', {name: text, exact: true}).waitFor();
}

const selfImports = {
  alone: {
    'modules/viewer/web/index.mjs': `globalThis.starts = (globalThis.starts ?? 0) + 1;
export const word = "ready";
const own = () => import("./index.mjs");
const check = async () => (await own()) === (await own());
`,
  },
  'beside other files': {
    'modules/viewer/web/index.mjs': `import { entry, lazy } from "./other.mjs";
globalThis.starts = (globalThis.starts ?? 0) + 1;
export const word = "ready";
const own = () => import("./index.mjs");
const check = async () => {
  const [self, other, late] = await Promise.all([own(), entry(), lazy()]);
  return self === other && self === await late.entry() && late === await late.own();
};
`,
    'modules/viewer/web/other.mjs': `export const entry = () => import("./index.mjs");
export const lazy = () => import("./late.mjs");
`,
    'modules/viewer/web/late.mjs': `export const entry = () => import("./index.mjs");
export const own = () => import("./late.mjs");
`,
  },
};

for (const [name, files] of Object.entries(selfImports)) for (const dev of [false, true])
test(`a provider imports its own entry, ${name}, dev=${dev}`, async () => {
  const root = mkdtempSync(join(tmpdir(), 'exact-module-self-'));
  const entry = 'modules/viewer/web/index.mjs', out = join(root, 'site');
  const app = writeApp(root, {...viewer, ...files, [entry]: files[entry] + `
export const roster = {"viewer-view": {view: class {
  constructor({element}) {
    const button = element.appendChild(document.createElement("button"));
    button.textContent = "Load";
    button.onclick = async () => {
      const same = await check();
      button.textContent = [(await own()).word, same, globalThis.starts].join(" ");
    };
  }
}}};
`});
  let browser, server;
  try {
    const built = Bun.spawnSync([webPublisher(process.env.EXACT_WEB_PUBLISHER), '--static-web', 'build', app,
      ...dev ? ['--dev'] : [], '--out', out, '--json']);
    expect(built.exitCode, built.stdout.toString().slice(0, 1300)).toBe(0);
    writeFileSync(out + '.json', built.stdout);
    server = serveSite(out);
    browser = await suiteBrowser();
    const page = await browser.newPage();
    page.setDefaultTimeout(10000);
    await page.goto(server.url.href);
    await loads(page, 'ready true 1');
  } finally {
    await browser?.close();
    server?.stop(true);
    rmSync(root, {recursive: true, force: true});
  }
}, 60000);

for (const dev of [false, true]) test('a local view starts a worker of modules/web under a base path and from an older deployment, dev=' + dev, async () => {
  const root = mkdtempSync(join(tmpdir(), 'exact-module-url-'));
  const app = writeApp(root, viewer), site = join(root, 'site');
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

// `caller` and `other` share `common`, so a lazy import needs two files. `format` is CommonJS, and Node's
// rules give the `.mjs` files that import it all of its exports as `default`, but not `typed.ts`.
const caller = {
  ...viewer,
  'modules/viewer/web/index.mjs': `import { count } from "./count.mjs";
import { moduleURL } from "exact:modules";
import { byTypes } from "./typed.ts";
import { byQuoted } from "./quoted.ts";
import { byCommon } from "./package/index.cjs";
const __exactImport = "kept";
export const roster = {"viewer-view": {view: class {
  constructor({element}) {
    const show = (name, load) => {
      const button = element.appendChild(document.createElement("button"));
      button.textContent = name;
      button.onclick = async () => {
        button.textContent = name + ": " + await load().catch(() => "failed");
      };
    };
    show("Call", async () => {
      const [format, {call}] = await Promise.all([import("./format.cjs"), import("./caller.mjs")]);
      return format.upper(call()) + " " + count() + " " + (format.default.upper === format.upper);
    });
    show("Other", async () => (await import("./other.mjs")).other());
    show("Both", async () => (await Promise.all([import("./other.mjs"), import("./caller.mjs")])).length);
    show("Typed", async () => await byTypes() + " " + __exactImport);
    show("Quoted", byQuoted);
    show("Common", byCommon);
    show("Proxy", async () => (await import("./proxy.cjs")).answer);
    show("Again", async () => (await import("./again.mjs")).again());
    show("Address", async () => moduleURL("model.bin").split("/").pop());
  }
}}};
`,
  'modules/viewer/web/count.mjs': 'let n = 0;\nexport const count = () => ++n;\n',
  'modules/viewer/web/common.mjs': 'globalThis.commonRuns = (globalThis.commonRuns ?? 0) + 1;\nexport const common = "joined";\n',
  'modules/viewer/web/caller.mjs': `import { common } from "./common.mjs";
import { count } from "./count.mjs";
export const call = () => common + count();
`,
  'modules/viewer/web/other.mjs': 'import { common } from "./common.mjs";\nexport const other = () => common;\n',
  'modules/viewer/web/typed.ts': 'export const byTypes = async () => (await import("./format.cjs")).default;\n',
  // The bundler writes such a line before the code of each source file.
  'modules/viewer/web/quoted.ts': `const text = \`
// modules/viewer/web/index.mjs
\`;
export const byQuoted = async () => (await import("./format.cjs")).default + text.length;
`,
  'modules/viewer/web/package/package.json': '{"type": "module"}',
  'modules/viewer/web/package/index.cjs': 'exports.byCommon = async () => (await import("../format.cjs")).default;\n',
  'modules/viewer/web/proxy.cjs': 'module.exports = new Proxy({}, {ownKeys: () => ["answer"], get: (_, key) => key === "answer" ? 42 : undefined});\n',
  'modules/viewer/web/again.mjs': 'export const again = async () => Object.keys(await import("./index.mjs")).join();\n',
  'modules/viewer/web/format.cjs': `/*! A license, which the bundler moves to the end. */
exports.__esModule = true;
exports.default = "own default";
exports.upper = text => text.toUpperCase();
`,
};

test('a provider fetches a lazy import at its first use and runs only the published bytes', async () => {
  const root = mkdtempSync(join(tmpdir(), 'exact-lazy-provider-'));
  const app = writeApp(root, caller), out = join(root, 'site');
  let browser, server;
  try {
    const built = Bun.spawnSync([webPublisher(process.env.EXACT_WEB_PUBLISHER), '--static-web', 'build', app, '--out', out, '--json']);
    expect(built.exitCode, built.stdout.toString().slice(0, 1300)).toBe(0);
    const requests = [], altered = new Map();
    server = Bun.serve({hostname: '127.0.0.1', port: 0, fetch: async ({url}) => {
      const path = new URL(url).pathname.replace(/^\/docs\//, '');
      const file = Bun.file(join(out, path || 'index.html'));
      if (path.startsWith('exact-pkg/')) requests.push(path);
      if (altered.has(path)) return altered.get(path)(await file.text());
      return await file.exists() ? new Response(file, {headers: {'Cache-Control': 'no-store'}}) : new Response(null, {status: 404});
    }});
    browser = await suiteBrowser();
    const open = async () => {
      requests.length = 0;
      const page = await browser.newPage();
      page.setDefaultTimeout(10000);
      await page.goto(new URL('/docs/', server.url).href);
      await page.getByRole('button', {name: 'Call'}).waitFor();
      return page;
    };
    const press = async (page, name, answer) => {
      await page.getByRole('button', {name}).click();
      await page.getByRole('button', {name: `${name}: ${answer}`, exact: true}).waitFor();
    };

    let page = await open();
    const opening = [...requests];
    await press(page, 'Address', 'model.bin');
    expect(requests).toEqual(opening);
    await press(page, 'Call', 'JOINED1 2 true');
    const lazy = requests.slice(opening.length);
    expect(lazy).toHaveLength(3);
    await press(page, 'Call', 'JOINED3 4 true');
    await press(page, 'Other', 'joined');
    expect(requests).toHaveLength(opening.length + 4);
    expect(new Set(requests).size).toBe(requests.length);
    expect(await page.evaluate(() => commonRuns)).toBe(1);
    await press(page, 'Typed', 'own default kept');
    await press(page, 'Quoted', 'own default33');
    await press(page, 'Common', 'own default');
    await press(page, 'Proxy', '42');
    await press(page, 'Again', '__exact,roster');
    expect(new Set(requests).size).toBe(requests.length);

    page = await open();
    await press(page, 'Both', '2');
    expect(new Set(requests).size).toBe(requests.length);

    const common = lazy.find(path => readFileSync(join(out, path), 'utf8').includes('commonRuns'));
    altered.set(common, () => new Response(null, {status: 503}));
    page = await open();
    await press(page, 'Call', 'failed');
    altered.clear();
    await press(page, 'Call', 'JOINED1 2 true');

    // A changed file fails the import too, and none of it runs.
    for (const path of [...opening, ...lazy]) {
      altered.set(path, text => new Response('globalThis.replaced = true;\n' + text, {headers: {'Content-Type': 'text/javascript'}}));
      if (opening.includes(path)) {
        page = await browser.newPage();
        page.setDefaultTimeout(10000);
        await page.goto(new URL('/docs/', server.url).href);
        await page.getByRole('button', {name: 'View unavailable. Retry'}).waitFor();
      } else {
        page = await open();
        await press(page, 'Call', 'failed');
      }
      expect(await page.evaluate(() => globalThis.replaced), path).toBeUndefined();
      altered.clear();
    }
  } finally {
    await browser?.close();
    server?.stop(true);
    rmSync(root, {recursive: true, force: true});
  }
}, 60000);

// `elements.mjs` is lazy and shares the error class with the entry. The page reads each of these names.
const named = {
  ...viewer,
  'modules/viewer/web/errors.mjs': `export class CallError extends Error {
  constructor(message) {
    super(message);
    this.name = "CallError";
    this.code = "busy";
  }
}
`,
  'modules/viewer/web/elements.mjs': `import { CallError } from "./errors.mjs";
class LevelMeter extends HTMLElement {
  static observedAttributes = ["level"];
  attributeChangedCallback(attribute, before, level) { this.textContent = attribute + " " + level; }
  read() { throw new CallError("no " + this.localName); }
}
customElements.define("level-meter", LevelMeter);
export const provider = () => import("./index.mjs");
`,
  'modules/viewer/web/index.mjs': `import { CallError } from "./errors.mjs";
class NoteLabel extends HTMLElement {
  connectedCallback() { this.textContent = "note"; }
}
customElements.define("note-label", NoteLabel);
export const publicMember = "kept";
export const roster = {"viewer-view": {view: class {
  constructor({element}) {
    const button = document.createElement("button");
    button.textContent = "Load";
    button.onclick = async () => {
      const { publicMember } = await (await import("./elements.mjs")).provider();
      const meter = document.createElement("level-meter");
      element.append(meter);
      meter.setAttribute("level", "3");
      try { meter.read(); } catch (error) {
        const own = error instanceof CallError;
        button.textContent = [error.name, error.code, error.message, own, publicMember].join(", ");
      }
    };
    element.append(document.createElement("note-label"), button);
  }
}}};
`,
};

for (const [engine, launch] of [
  ['chromium', {}],
  ...process.env.FIREFOX_BIN ? [['firefox', {executablePath: process.env.FIREFOX_BIN}]] : [],
  ...process.platform === 'darwin' ? [['webkit', {}]] : [],
]) test('a minified provider keeps its exports, elements and error names: ' + engine, async () => {
  const root = mkdtempSync(join(tmpdir(), 'exact-minified-provider-'));
  const app = writeApp(root, named), out = join(root, 'site');
  let browser, server;
  try {
    const built = Bun.spawnSync([webPublisher(process.env.EXACT_WEB_PUBLISHER), '--static-web', 'build', app, '--out', out, '--json']);
    expect(built.exitCode, built.stdout.toString().slice(0, 1300)).toBe(0);
    writeFileSync(out + '.json', built.stdout);
    const scripts = [...new Bun.Glob('exact-pkg/local/viewer/**/*.mjs').scanSync(out)];
    expect(scripts.length).toBeGreaterThan(2);
    for (const script of scripts) {
      expect(readFileSync(join(out, script), 'utf8')).not.toMatch(/\bLevelMeter\b|\n  /);
    }
    server = serveSite(out);
    browser = await suiteBrowser(engine, launch);
    const page = await browser.newPage();
    page.setDefaultTimeout(10000);
    await page.goto(server.url.href);
    await page.getByText('note', {exact: true}).waitFor();
    await loads(page, 'CallError, busy, no level-meter, true, kept');
    await page.getByText('level 3', {exact: true}).waitFor();
  } finally {
    await browser?.close();
    server?.stop(true);
    rmSync(root, {recursive: true, force: true});
  }
}, 30000);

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
  const app = writeApp(root, viewer), out = join(root, 'site');
  let browser, server;
  try {
    writeFileSync(join(app, 'app.json'), JSON.stringify({...JSON.parse(viewer['app.json']), ...manifest}));
    writeFileSync(join(app, 'app.contract'), contract);
    const provider = viewer['modules/viewer/web/index.mjs'];
    writeFileSync(join(app, 'modules/viewer/web/index.mjs'), provider + 'globalThis.moduleURL = moduleURL;\n'
      + (kind === 'regions' ? 'globalThis.late = () => import("./late.mjs");\n' : ''));
    writeFileSync(join(app, 'modules/viewer/web/late.mjs'), 'export const answer = "late";\n');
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

    if (kind === 'regions') expect(await page.evaluate(async () => (await late()).answer)).toBe('late');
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

test('the host requires the policy of a client shell whose only script is a file', async () => {
  const app = mkdtempSync(join(tmpdir(), 'exact-shell-policy-')), out = join(app, 'site');
  try {
    writeFileSync(join(app, 'app.json'), JSON.stringify({app: {id: 'dev.exact.shell', name: 'Shell'}, name: 'Shell',
      web_live_markdown: true, web_routes: {client_shell: true}}));
    // The button uses the route, so its press waits for the script and nothing inline records it.
    writeFileSync(join(app, 'app.contract'), `routes nav:
  home "/"

type Reply = { text: string }
source answer() -> Reply:
  url "https://feed.example/answer"

component App:
  state asked = false
  resource reply = answer() when asked as shape Reply else empty()
  action ask:
    asked = true
    nav = select(nav, "home")
  view:
    column:
      button "Ask" press=ask
      text reply.text markup="markdown"
`);
    const built = Bun.spawnSync([webPublisher(process.env.EXACT_WEB_PUBLISHER), '--static-web', 'build', app, '--out', out, '--json']);
    expect(built.exitCode, built.stdout.toString().slice(0, 1300)).toBe(0);
    writeFileSync(out + '.json', built.stdout);
    const record = JSON.parse(built.stdout);
    const policy = record.result.reader_policies['index.html'];
    expect(policy).toStartWith("script-src 'self' 'wasm-unsafe-eval';");
    expect((await staticPublication(out)('/')).found.policy).toBe(policy);
    delete record.result.reader_policies['index.html'];
    writeFileSync(out + '.json', JSON.stringify(record));
    expect(() => staticPublication(out)).toThrow('Missing recorded policy for index.html');
  } finally {
    rmSync(app, {recursive: true, force: true});
  }
}, 30000);

// Each observation waits for the test, so an answer or an error can come after its search is gone.
const search = {
  'app.json': '{"app":{"id":"test.search","name":"Search"},"packages":["local/deck"]}',
  'app.contract': `use DeckPage, observeDeck from "local/deck"
component App:
  state query = ""
  state open = true
  resource page = observeDeck(deck="birds", search=query) when open as shape DeckPage else empty()
  action find(value: string):
    query = value
  action close:
    open = false
  view:
    column:
      text \`\${page.count}: \${page.rows.join(",")}\${failed(page) ? " failed" : ""}\` testId="page"
      button "All" press=find("")
      button "Jays" press=find("jay")
      button "Close" press=close
`,
  'modules/deck/module.contract': `type DeckPage = { rows: string[], count: int }
module:
  stream observeDeck(deck: string, search: string): DeckPage latest-value
`,
  'modules/deck/web/index.mjs': `const observed = window.observed = [];
export function observeDeck({deck, search}, {signal}) {
  const waiting = [], one = {deck, search, stopped: false};
  signal.addEventListener("abort", () => { one.stopped = true; });
  one.answer = (rows, error) => {
    const {resolve, reject} = waiting.shift();
    error ? reject(Error(error)) : resolve({done: false, value: {rows, count: rows.length}});
  };
  observed.push(one);
  return {[Symbol.asyncIterator]() { return this; }, next: () => new Promise((resolve, reject) => waiting.push({resolve, reject}))};
}
`,
};

for (const dev of [false, true]) test('a search that returns to its first text ignores the first observation, dev=' + dev, async () => {
  const root = mkdtempSync(join(tmpdir(), 'exact-local-search-'));
  const out = join(root, 'site');
  let browser, server;
  try {
    const built = Bun.spawnSync([webPublisher(process.env.EXACT_WEB_PUBLISHER), '--static-web', 'build',
      writeApp(root, search), ...dev ? ['--dev'] : [], '--out', out, '--json']);
    expect(built.exitCode, built.stdout.toString().slice(0, 1300)).toBe(0);
    writeFileSync(out + '.json', built.stdout);
    server = serveSite(out);
    browser = await suiteBrowser();
    const page = await browser.newPage(), errors = [];
    page.setDefaultTimeout(5000);
    page.on('pageerror', error => errors.push(error.message));
    const press = name => page.getByRole('button', {name, exact: true}).click();
    const shows = text => page.getByTestId('page').and(page.getByText(text, {exact: true})).waitFor();
    // What each observation was asked, and whether the page still wants it.
    const observes = calls => page.waitForFunction(calls => JSON.stringify(window.observed?.map(
      ({deck, search, stopped}) => [deck, search, stopped])) === calls, JSON.stringify(calls));
    const answer = (index, rows, error) => page.evaluate(async ([index, rows, error]) => {
      window.observed[index].answer(rows, error);
      await new Promise(done => requestAnimationFrame(() => requestAnimationFrame(done)));
    }, [index, rows, error]);

    await page.goto(server.url.href);
    await observes([['birds', '', false]]);
    await press('Jays');
    await observes([['birds', '', true], ['birds', 'jay', false]]);
    await press('All');
    await observes([['birds', '', true], ['birds', 'jay', true], ['birds', '', false]]);
    await answer(0, ['old']);
    await shows('0: ');
    await answer(2, ['robin', 'jay']);
    await shows('2: robin,jay');
    await answer(1, [], 'late');
    await shows('2: robin,jay');
    await answer(2, ['robin', 'jay', 'wren']);
    await shows('3: robin,jay,wren');
    await press('Close');
    await observes([['birds', '', true], ['birds', 'jay', true], ['birds', '', true]]);

    // A hidden page has no frames, and shows the value it got when the person returns.
    const hidden = await browser.newPage();
    hidden.setDefaultTimeout(5000);
    await hidden.addInitScript(() => { window.requestAnimationFrame = () => 0; });
    await hidden.goto(server.url.href);
    await hidden.waitForFunction(() => window.observed?.length === 1, undefined, {polling: 20});
    await hidden.evaluate(() => window.observed[0].answer(['wren']));
    await hidden.getByTestId('page').and(hidden.getByText('1: wren', {exact: true})).waitFor();
    expect(errors).toEqual([]);
  } finally {
    await browser?.close();
    server?.stop(true);
    rmSync(root, {recursive: true, force: true});
  }
}, 30000);

// The list and the count ask the same question while the search is empty. The detail watches only
// while both hold the same deck, so a value that reached one of them first would close it.
const deck = {
  'app.json': search['app.json'],
  'modules/deck/module.contract': search['modules/deck/module.contract'],
  'app.contract': `use DeckPage, observeDeck from "local/deck"
component App:
  state query = ""
  state counted = true
  resource page = observeDeck(deck="birds", search=query) as shape DeckPage else empty()
  resource all = observeDeck(deck="birds", search="") when counted as shape DeckPage else empty()
  resource detail = observeDeck(deck="birds", search="wren") when current(page) && current(all) && page.count == all.count as shape DeckPage else empty()
  action find(value: string):
    query = value
  action count(on: bool):
    counted = on
  action again:
    refresh page
  view:
    column:
      text \`\${page.count}\${failed(page) ? " failed" : ""}\` testId="page"
      text \`\${all.count}\${failed(all) ? " failed" : ""}\` testId="all"
      text detail.rows.join(",") testId="detail"
      button "All" press=find("")
      button "Jays" press=find("jay")
      button "Hide" press=count(false)
      button "Show" press=count(true)
      button "Again" press=again
`,
  'modules/deck/web/index.mjs': `const calls = window.calls = [];
// Every open call of one question gets each value.
window.publish = (search, count, error) => {
  for (const call of calls) if (call.search === search && !call.stopped) call.next(count, error);
};
export function observeDeck({search}, {signal}) {
  const waiting = [], values = [], call = {search, stopped: false};
  const pump = () => { while (waiting.length && values.length) waiting.shift()(...values.shift()); };
  signal.addEventListener("abort", () => { call.stopped = true; });
  call.next = (count, error) => { call.stopped = !!error; values.push([count, error]); pump(); };
  calls.push(call);
  return {[Symbol.asyncIterator]() { return this; }, next: () => new Promise((resolve, reject) => {
    waiting.push((count, error) => error ? reject(Error(error)) : resolve({done: false, value: {rows: [search + count], count}}));
    pump();
  })};
}
`,
};

// Run `use` on a page of the deck app, whose readers `page` and `all` ask the same question.
async function onDeck(files, dev, use) {
  const root = mkdtempSync(join(tmpdir(), 'exact-local-shared-'));
  const out = join(root, 'site');
  let browser, server;
  try {
    const built = Bun.spawnSync([webPublisher(process.env.EXACT_WEB_PUBLISHER), '--static-web', 'build',
      writeApp(root, files), ...dev ? ['--dev'] : [], '--out', out, '--json']);
    expect(built.exitCode, built.stdout.toString().slice(0, 1300)).toBe(0);
    writeFileSync(out + '.json', built.stdout);
    server = serveSite(out);
    browser = await suiteBrowser();
    const page = await browser.newPage(), errors = [];
    page.setDefaultTimeout(5000);
    page.on('pageerror', error => errors.push(error.message));
    const press = name => page.getByRole('button', {name, exact: true}).click();
    // Each open call by its question, and how many calls there have been.
    const calls = (open, started) => page.waitForFunction(([open, started]) =>
      window.calls?.length === started && window.calls.filter(c => !c.stopped).map(c => c.search).sort().join() === open,
      [open, started]);
    const publish = (...value) => page.evaluate(value => window.publish(...value), value);
    const shows = (list, count) => page.waitForFunction(want => {
      const read = id => document.querySelector(`[data-testid=${id}]`).textContent;
      return read('page') + '|' + read('all') === want;
    }, list + '|' + count);

    await page.goto(server.url.href);
    await use({page, press, calls, publish, shows});
    expect(errors).toEqual([]);
  } finally {
    await browser?.close();
    server?.stop(true);
    rmSync(root, {recursive: true, force: true});
  }
}

for (const dev of [false, true]) test('a list and its count share one observation, dev=' + dev, () =>
  onDeck(deck, dev, async ({page, press, calls, publish, shows}) => {
    await calls('', 1);
    // What the page held after each change and at each frame.
    await page.evaluate(() => {
      const read = id => document.querySelector(`[data-testid=${id}]`).textContent;
      const seen = window.seen = [];
      const note = () => {
        const now = read('page') + '|' + read('all');
        if (seen.at(-1) !== now) seen.push(now);
      };
      new MutationObserver(note).observe(document.body, {subtree: true, childList: true, characterData: true});
      (function frame() { note(); requestAnimationFrame(frame); })();
    });
    await publish('', 2);
    await shows('2', '2');
    await calls(',wren', 2);
    await publish('wren', 7);
    await page.getByTestId('detail').and(page.getByText('wren7', {exact: true})).waitFor();
    await publish('', 3);
    await shows('3', '3');
    expect(await page.evaluate(() => window.seen)).toEqual(['0|0', '2|2', '3|3']);
    // The detail kept its observation through both values.
    await calls(',wren', 2);

    // A search opens a call of its own, and clearing it takes the latest value of the first.
    await press('Jays');
    await calls(',jay', 3);
    await publish('jay', 1);
    await shows('1', '3');
    await press('All');
    await shows('3', '3');
    await calls(',wren', 4);

    // The reader that stays keeps the call, and one that comes back joins it.
    await press('Hide');
    await calls('', 4);
    await publish('', 4);
    await shows('4', '0');
    await press('Show');
    await shows('4', '4');
    await calls(',wren', 5);

    // One that leaves and returns before a microtask runs joins it too. Only the detail asks again.
    await page.evaluate(() => {
      for (const name of ['Hide', 'Show'])
        [...document.querySelectorAll('button')].find(b => b.textContent === name).click();
    });
    await shows('4', '4');
    await calls(',wren', 6);

    // A refresh opens one call for both. The detail closes until that call sends a value.
    await press('Again');
    await calls('', 7);
    await publish('', 5);
    await shows('5', '5');
    await calls(',wren', 8);

    // An error reaches both, and a refresh then opens a call for one.
    await publish('', 0, 'lost');
    await shows('5 failed', '5 failed');
    await press('Again');
    await calls('', 9);
    await publish('', 6);
    await shows('6', '5 failed');

    // The last reader ends the call.
    await press('Jays');
    await calls('jay', 10);
  }), 30000);

// The page refuses a turn in which `odd` holds 3, so each reader takes 3 in a turn of its own. The
// turn of `all` closes the gate of `page`, and the turn of `third` opens it again.
const reopening = {...deck, 'app.contract': `use DeckPage, observeDeck from "local/deck"
component App:
  resource page = observeDeck(deck="birds", search="") when all.count != 3 || third.count == 3 as shape DeckPage else empty()
  resource all = observeDeck(deck="birds", search="") as shape DeckPage else empty()
  resource third = observeDeck(search="", deck="birds") as shape DeckPage else empty()
  resource odd = observeDeck(deck="birds", search="") as shape DeckPage else empty()
  view:
    column:
      text page.count testId="page"
      text all.count testId="all"
      text range(odd.count == 3 ? -1 : 1).length
      text \`\${third.count} \${odd.count}\${failed(odd) ? " failed" : ""}\` testId="others"
`};

for (const dev of [false, true]) test('a value that opens the gate of a reader again keeps the shared call, dev=' + dev, () =>
  onDeck(reopening, dev, async ({page, calls, publish, shows}) => {
    const others = text => page.getByTestId('others').and(page.getByText(text)).waitFor();
    await calls('', 1);
    await publish('', 2);
    await shows('2', '2');
    await publish('', 3);
    await others('3 2 failed');
    await shows('3', '3');
    await publish('', 4);
    await others('4 2 failed');
    await shows('4', '4');
    await calls('', 1);
  }), 30000);

const readings = {...deck, 'app.contract': `use DeckPage, observeDeck from "local/deck"
component App:
  resource page = observeDeck(deck="birds", search="") as shape DeckPage else empty()
  resource all = observeDeck(deck="birds", search="") as shape DeckPage else empty()
  action again:
    refresh page
  view:
    column:
      text \`\${page.count} \${pending(page)} \${failed(page)} \${current(page)}\` testId="page"
      text \`\${all.count} \${pending(all)} \${failed(all)} \${current(all)}\` testId="all"
      button "Again" press=again
`};

// The engine gives the same readings in `a_refresh_and_a_failure_leave_a_stream_without_a_current_value`.
for (const dev of [false, true]) test('a stream is current only while its open call has answered, dev=' + dev, () =>
  onDeck(readings, dev, async ({press, calls, publish, shows}) => {
    await calls('', 1);
    await shows('0 true false false', '0 true false false');
    await publish('', 2);
    await shows('2 false false true', '2 false false true');
    // The reader that did not ask again keeps its value.
    await press('Again');
    await calls('', 2);
    await shows('2 true false false', '2 false false true');
    await publish('', 3);
    await shows('3 false false true', '3 false false true');
    await publish('', 0, 'lost');
    await shows('3 false true false', '3 false true false');
    await press('Again');
    await calls('', 3);
    await shows('3 true false false', '3 false true false');
    await publish('', 4);
    await shows('4 false false true', '3 false true false');
    // A call that fails before it answers leaves the last value, which is not current.
    await press('Again');
    await calls('', 4);
    await publish('', 0, 'lost');
    await shows('4 false true false', '3 false true false');
  }), 30000);

test('a view command reaches the view of the visit that ran it', async () => {
  const root = mkdtempSync(join(tmpdir(), 'exact-view-command-'));
  const app = writeApp(root, viewer), out = join(root, 'site');
  let browser, server;
  try {
    writeFileSync(join(app, 'app.contract'), `use viewer-view from "local/viewer"
routes nav:
  home "/" Home:
    dial "/dial/:id" Dial
  notfound Missing
component App:
  action open(id: string):
    nav = push(nav, path("dial", id))
  action back:
    nav = back(nav)
  view:
    column:
      button "Open 1" press=open("1")
      button "Open 2" press=open("2")
      button "Back" press=back
      main navigationKey=\`\${top(nav).id}\`:
        outlet
component Home:
  view:
    text "Home"
component Dial(id: string):
  action turn:
    viewer-view.turn(target="dial")
  view:
    column:
      viewer-view id="dial" label=id height=60
      button \`Turn \${id}\` press=turn
component Missing:
  view:
    text "Missing"
`);
    writeFileSync(join(app, 'modules/viewer/module.contract'),
      'module:\n  view viewer-view:\n    prop label: string = ""\n    command turn() once\n');
    writeFileSync(join(app, 'modules/viewer/web/index.mjs'), `globalThis.turned = [];
export const roster = {"viewer-view": {view: class {
  constructor({element, props}) { element.textContent = "Dial " + (this.label = props.label); }
  command(name) { globalThis.turned.push(name + " " + this.label); }
}}};
`);
    const built = Bun.spawnSync([webPublisher(process.env.EXACT_WEB_PUBLISHER), '--static-web', 'build', app, '--out', out, '--json']);
    expect(built.exitCode, built.stdout.toString().slice(0, 1300)).toBe(0);
    writeFileSync(out + '.json', built.stdout);
    const serve = staticPublication(out);
    server = Bun.serve({hostname: '127.0.0.1', port: 0, fetch: async request => {
      const {pathname} = new URL(request.url), {found} = await serve(pathname);
      return new Response(found.body, {headers: {'Content-Type': /\.m?js$/.test(pathname) ? 'text/javascript' : 'text/html; charset=utf-8'}});
    }});
    browser = await suiteBrowser();
    const page = await browser.newPage();
    page.setDefaultTimeout(10000);
    const press = name => page.getByRole('button', {name, exact: true}).click();
    const turned = count => page.waitForFunction(count => window.turned.length === count && window.turned, count)
      .then(value => value.jsonValue());
    await page.goto(server.url.href);
    await press('Open 1');
    await page.getByText('Dial 1', {exact: true}).waitFor();
    await press('Open 2');
    await page.getByText('Dial 2', {exact: true}).waitFor();
    // The first visit stays mounted below the second.
    expect(await page.getByText('Dial 1', {exact: true}).count()).toBe(1);
    await press('Turn 2');
    expect(await turned(1)).toEqual(['turn 2']);
    await press('Back');
    await press('Turn 1');
    expect(await turned(2)).toEqual(['turn 2', 'turn 1']);
  } finally {
    await browser?.close();
    server?.stop(true);
    rmSync(root, {recursive: true, force: true});
  }
}, 60000);

// `hold` leaves the next command waiting, so the test can answer it after another turn.
const ink = {
  'app.json': '{"app":{"id":"test.ink","name":"Ink"},"packages":["local/ink"]}',
  'app.contract': `use UndoResult, ink-canvas from "local/ink"
component App:
  state shown = true
  state strokes = 2
  mutation undone as shape UndoResult
  action undo:
    send undone = ink-canvas.undo(target="a")
  action toggle:
    shown = !shown
  action redraw:
    strokes = 7
  view:
    column:
      if shown:
        ink-canvas id="a" strokes=strokes height=60
      ink-canvas id="b" strokes=5 height=60
      button "Undo" press=undo
      button "Toggle" press=toggle
      button "Redraw" press=redraw
      match failure(undone):
        some(lost):
          text lost.code testId="failure"
        none:
          text "Sent"
      match undone:
        some(done):
          text \`\${done.changed} \${done.remaining}\` testId="answer"
        none:
          text "No answer" testId="answer"
`,
  'modules/ink/module.contract': `type UndoResult = {
  changed: boolean,
  remaining: number,
}
module:
  view ink-canvas:
    prop strokes: number
    command undo() -> UndoResult once
`,
  'modules/ink/web/index.mjs': `export const roster = {"ink-canvas": {view: class {
  constructor({props}) { this.strokes = props.strokes; }
  setProps(props) { window.redrawn = props.strokes; }
  command(name) {
    (window.undos ??= []).push(this.strokes);
    const changed = this.strokes > 0;
    if (changed) this.strokes--;
    const answer = {changed, remaining: this.strokes};
    if (window.wrong) return {changed};
    return window.hold ? new Promise(done => { window.finish = () => done(answer); }) : answer;
  }
}}};
`,
};

for (const dev of [false, true]) test('a view command answers the mutation that sent it, dev=' + dev, async () => {
  const root = mkdtempSync(join(tmpdir(), 'exact-command-answer-'));
  const app = writeApp(root, ink), out = join(root, 'site');
  let browser, server;
  try {
    const built = Bun.spawnSync([webPublisher(process.env.EXACT_WEB_PUBLISHER), '--static-web', 'build', app,
      ...dev ? ['--dev'] : [], '--out', out, '--json']);
    expect(built.exitCode, built.stdout.toString().slice(0, 1300)).toBe(0);
    writeFileSync(out + '.json', built.stdout);
    server = serveSite(out);
    browser = await suiteBrowser();
    const page = await browser.newPage(), errors = [];
    page.setDefaultTimeout(5000);
    page.on('pageerror', error => errors.push(error.message));
    const shows = (id, text) => page.getByTestId(id).and(page.getByText(text, {exact: true})).waitFor();
    const press = name => page.getByRole('button', {name, exact: true}).click();

    await page.goto(server.url.href);
    await press('Undo');
    await shows('answer', 'true 1');
    // The view gets new props and is hidden while it works on its answer. The answer still arrives.
    await page.evaluate(() => { window.hold = true; });
    await press('Undo');
    await page.waitForFunction(() => window.finish);
    await press('Redraw');
    await page.waitForFunction(() => window.redrawn === 7);
    const hide = hidden => page.locator('local-s3-ink-ink-canvas').first().evaluate((view, hidden) => { view.hidden = hidden; }, hidden);
    await hide(true);
    await page.evaluate(() => { window.finish(); window.finish = null; window.hold = false; });
    await shows('answer', 'true 0');
    await hide(false);
    // An empty canvas answers. It does not fail.
    await press('Undo');
    await shows('answer', 'false 0');
    expect(await page.getByTestId('failure').count()).toBe(0);
    expect(await page.evaluate(() => window.undos)).toEqual([2, 1, 0]);

    await page.evaluate(() => { window.wrong = true; });
    await press('Undo');
    await shows('failure', 'refused');
    await page.evaluate(() => { window.wrong = false; window.hold = true; });

    // The view that answers was replaced by another one with the same id.
    await press('Undo');
    await page.waitForFunction(() => window.finish);
    await press('Toggle');
    await press('Toggle');
    await page.evaluate(() => window.finish());
    await shows('failure', 'targetGone');
    await shows('answer', 'false 0');

    await press('Toggle');
    await page.evaluate(() => { window.hold = false; window.undos = []; });
    await press('Undo');
    await shows('failure', 'targetGone');
    expect(await page.evaluate(() => window.undos)).toEqual([]);
    expect(errors).toEqual([]);
  } finally {
    await browser?.close();
    server?.stop(true);
    rmSync(root, {recursive: true, force: true});
  }
}, 30000);

test('a lossless sample runs due changes in deadline order until the page stops accepting them', () => {
  const body = readFileSync(join(import.meta.dir, '../src/lossless-changes.js'), 'utf8');
  const drain = Function('T', 'c', 'r', 'turn', 'limit', 'let hidden=false;' + body);
  for (const stop of ['none', 'refuse', 'remove']) {
    const root = {isConnected: true}, seen = [];
    const tasks = [2, 1, 1, 3, 0].map((at, f) => ({at, f, d: f === 4 ? 1 : 0}));
    drain(tasks, {now: () => 2}, root, f => {
      seen.push(f);
      if (stop === 'remove') root.isConnected = false;
      return stop === 'refuse' ? 'CommitRefused' : 'Accepted';
    }, 10);
    expect(seen).toEqual(stop === 'none' ? [1, 2, 0] : [1]);
  }
});

for (const dev of [false, true]) test('lossless changes precede the disconnect, dev=' + dev, () =>
  onDeck({
    ...deck,
    'modules/deck/module.contract': deck['modules/deck/module.contract']
      .replace('latest-value', 'lossless(32)').replace('count: int', 'count: int, hex: string'),
    'modules/deck/web/index.mjs': deck['modules/deck/web/index.mjs']
      .replace('rows: [search + count]', 'rows: [], hex: count === 3 ? "0049" : "0048"'),
    'app.contract': `use observeDeck, DeckPage from "local/deck"
component App:
  resource page = observeDeck(deck="birds", search="") as shape DeckPage
  state log = ""
  task collect when current(page) key=page.count:
    change(record)
  action record:
    log = log + page.hex
  view:
    column:
      text log testId="page"
      text (failed(page) ? "true" : "false") testId="all"
`,
  }, dev, async ({page, calls, shows}) => {
    await calls('', 1);
    const frames = await page.evaluate(() => new Promise(resolve => {
      const log = document.querySelector('[data-testid=page]');
      const status = document.querySelector('[data-testid=all]');
      const frames = [];
      function frame() {
        if (log.textContent || status.textContent === 'true') frames.push([log.textContent, status.textContent]);
        if (status.textContent === 'true') resolve(frames);
        else requestAnimationFrame(frame);
      }
      requestAnimationFrame(frame);
      for (const n of [1, 2, 3]) window.publish('', n);
      window.publish('', 0, 'lost');
    }));
    expect(frames).toEqual([['004800480049', 'true']]);
    await shows('004800480049', 'true');
  }), 30000);
