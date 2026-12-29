import { expect, test } from 'bun:test';
import { copyFileSync, mkdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { staticPublication } from '../serve/static-publication.mjs';
import { webPublisher, withBrowserApp } from './support/browser.mjs';

const CONTRACT = `type Part = { path: string, start: number, end: number? }
type Sent = { status: number, etag: string?, tags: string[] }
component App:
  state path = ""
  resource note = greet("Ada", ["a", "b"]) as shape string
  mutation sent as shape Sent
  action choose(files: Picked[]):
    path = files.map(file => file.path).join("")
  action send(start: number, end: number?):
    send sent = sendPart(Part(path=path, start=start, end=end))
  action stray:
    send sent = sendPart(Part(path="app:/data/other", start=0, end=none))
  action crash:
    send sent = sendPart(Part(path="", start=0, end=none))
  action hang:
    send sent = sendPart(Part(path="hang", start=0, end=none))
  state taps = 0
  action tap:
    taps = taps + 1
  view:
    column:
      button "Tap" press=tap
      text \`\${taps} taps\` testId="taps"
      text note testId="note"
      text path testId="path"
      input type="file" aria-label="Clip" change=choose testId="file"
      button "Part" press=send(1, some(4))
      button "Rest" press=send(4, none)
      button "Past" press=send(4, some(9))
      button "Stray" press=stray
      button "Crash" press=crash
      button "Hang" press=hang
      if pending(sent):
        text "Sending" testId="answer"
      else:
        match failure(sent):
          some(f):
            text f.message testId="answer"
          none:
            text \`\${sent?.status ?? 0} \${sent?.etag ?? "-"} \${(sent?.tags ?? []).length}\` testId="answer"
`;

const APP = `export const grants = "net.fetch self\\nfs.read app:/data/clip"
export async function pickFiles(files: File[]) {
  await import.meta.storage.fs.writeFile('app:/data/clip', files[0])
  await import.meta.storage.fs.writeFile('app:/data/other', files[0])
  return [{path: 'app:/data/clip', name: files[0].name, type: files[0].type, size: files[0].size}]
}`;

const RUST = `use exact_data_seam::{Answer, DataError, DataSource, Outcome, Request, Store, Value};

#[derive(Default)]
struct Upload { asked: u32 }

fn text(value: &Value) -> &str { value.as_str().unwrap_or_default() }

impl DataSource for Upload {
    fn query(&mut self, source: &str, args: &[Value]) -> Result<Value, DataError> {
        match (source, args) {
            ("greet", [name, Value::List(marks)]) => Ok(Value::str(&format!("{} {}", text(name), marks.len()))),
            _ => Err(DataError::UnknownSource(source.into())),
        }
    }
    fn answer(&mut self, store: &mut Store, source: &str, args: &[Value]) -> Result<Answer, DataError> {
        let (true, [Value::Record(part)]) = (source == "sendPart", args) else {
            return self.answer_now(store, source, args);
        };
        let [path, start, Value::Option(end)] = &part[..] else { unreachable!() };
        assert!(!text(path).is_empty(), "no path");
        while text(path) == "hang" { std::hint::spin_loop(); }
        self.asked += 1;
        let end = end.as_deref().and_then(Value::as_number).map(|n| n as u64);
        let mut request = Request::post_json("/part", "").body_from(text(path))
            .body_range(start.as_number().unwrap() as u64, end);
        request.method = "PUT".into();
        request.headers = vec![("x-asked".into(), self.asked.to_string())];
        Ok(Answer::Later(request))
    }
    fn parse(&mut self, _: &mut Store, _: &str, _: &[Value], outcome: Outcome) -> Result<Answer, DataError> {
        match outcome {
            Outcome::Response(reply) => {
                let etag = reply.headers.iter().find(|(name, _)| name == "etag").map(|(_, tag)| Value::str(tag));
                let tags = reply.body.split(|b| *b == b',').map(|_| Value::str("t")).collect();
                Ok(Answer::Now(Value::record(vec![
                    Value::Number(reply.status as f64), Value::Option(etag.map(Into::into)), Value::list(tags),
                ])))
            }
            Outcome::Failed { kind, message } => Err(DataError::Unavailable(format!("{kind:?}: {message}"))),
            _ => unreachable!(),
        }
    }
}
impl Upload {
    fn answer_now(&mut self, _: &mut Store, source: &str, args: &[Value]) -> Result<Answer, DataError> {
        self.query(source, args).map(Answer::Now)
    }
}
exact_logic_abi::export!(Upload, Upload::default());
`;

/** Publishes the app with this crate in `logic/`. Returns the site and the policy of its page. */
async function publish(app, contract, typescript, rust) {
  const site = join(app, 'site');
  const write = (file, text) => writeFileSync(join(app, file), text);
  mkdirSync(join(app, 'logic/src'), {recursive: true});
  copyFileSync('rust-toolchain.toml', join(app, 'rust-toolchain.toml'));
  // A page with a policy of its own must still let the worker run the module.
  write('app.json', JSON.stringify({
    app: {id: 'org.exact.fixture.rust-upload', name: 'Upload'}, modules: ['app-sources'],
    rust: {module: {package: 'upload-logic'}},
    host: {web: {csp: {'img-src': ['https://pictures.example.com']}}},
  }));
  write('app.contract', contract);
  write('app.ts', typescript);
  write('logic/src/lib.rs', rust);
  write('logic/Cargo.toml', `[workspace]
[package]
name = "upload-logic"
version = "0.1.0"
edition = "2021"
[lib]
crate-type = ["cdylib"]
[dependencies]
exact-data-seam = { path = ${JSON.stringify(join(process.cwd(), 'data/seam'))} }
exact-logic-abi = { path = ${JSON.stringify(join(process.cwd(), 'logic/abi'))} }
`);
  // Later runs compile only the source above.
  const env = {...process.env, CARGO_TARGET_DIR: join(process.cwd(), 'target/rust-upload')};
  const build = Bun.spawnSync([webPublisher(process.env.EXACT_BIN), '--static-web', 'build', app, '--out', site, '--json'], {env});
  expect(build.exitCode, build.stdout.toString() + build.stderr.toString()).toBe(0);
  writeFileSync(site + '.json', build.stdout);
  return {site, policy: (await staticPublication(site)('/')).found.policy};
}

/** Serves the published files. `answer` takes every request for another path. */
function serve({site, policy}, answer) {
  return Bun.serve({
    hostname: '127.0.0.1', port: 0,
    async fetch(request) {
      const path = new URL(request.url).pathname;
      const file = Bun.file(join(site, path === '/' ? 'index.html' : path));
      if (request.method !== 'GET' || !await file.exists()) return answer(path, request);
      return new Response(file, path === '/' ? {headers: {'content-security-policy': policy}} : {});
    },
  });
}

test('a Rust source sends a range of a picked file', async () => {
  await withBrowserApp('rust-upload', async (app, browser) => {
    const published = await publish(app, CONTRACT, APP, RUST);
    const {policy} = published;
    expect(policy).toContain("'wasm-unsafe-eval'");
    expect(policy).toContain('worker-src blob:');

    const received = [];
    const answers = [
      new Response(null, {status: 307, headers: {location: '/moved'}}), new Response(null, {status: 503}),
      new Response(null, {status: 308, headers: {location: '/moved'}}),
      new Response('a,b,c', {status: 200, headers: {etag: 'e1'}}), new Response('', {status: 200}),
    ];
    const server = serve(published, async (path, request) => {
      const {headers} = request;
      received.push([path, await request.text(), headers.get('content-length'), headers.get('content-type'), headers.get('x-asked')]);
      return answers.shift();
    });
    try {
      const page = await browser.newPage();
      page.setDefaultTimeout(10000);
      const answer = async (button, text) => {
        await page.getByRole('button', {name: button}).click();
        await page.getByTestId('answer').filter({hasText: text}).waitFor();
      };
      const choose = async text => {
        await page.getByTestId('file').setInputFiles({name: 'clip.mp4', mimeType: 'video/mp4', buffer: Buffer.from(text)});
        await page.getByTestId('path').filter({hasText: 'app:/data/clip'}).waitFor();
      };
      await page.goto(server.url.href);
      await page.getByTestId('note').filter({hasText: 'Ada 2'}).waitFor();
      await choose('abcdef');
      await answer('Part', '503 - 1');
      await answer('Part', '200 e1 3');
      await answer('Rest', '200 - 1');
      const sent = [
        ['/part', 'bcd', '3', null, '1'], ['/moved', 'bcd', '3', null, '1'],
        ['/part', 'bcd', '3', null, '2'], ['/moved', 'bcd', '3', null, '2'],
        ['/part', 'ef', '2', null, '3'],
      ];
      expect(received).toEqual(sent);

      await answer('Past', 'Refused: exactBodyFrom: app:/data/clip has 6 bytes, not the bytes from 4 to 9');
      await answer('Stray', 'Refused: Grant fs.read for the exactBodyFrom path');
      await choose('ab');
      await answer('Part', 'has 2 bytes, not the bytes from 1 to 4');

      // A module that stopped lost what it counted, so no new one takes its place.
      const stopped = 'The Rust module stopped until the page reloads: ';
      await answer('Crash', stopped + 'unreachable');
      await answer('Part', stopped + 'unreachable');

      await page.clock.install();
      await page.reload();
      await page.getByTestId('note').filter({hasText: 'Ada 2'}).waitFor();
      await answer('Hang', 'Sending');
      await page.getByRole('button', {name: 'Tap'}).click();
      await page.getByTestId('taps').filter({hasText: '1 taps'}).waitFor();
      await page.clock.runFor(61000);
      await page.getByTestId('answer').filter({hasText: stopped + 'a call took 60 seconds'}).waitFor();
      expect(received).toEqual(sent);
    } finally {
      server.stop(true);
    }
  });
}, 180000);

// By source argument: the Rust request, the answer that the page shows and whether a request went out.
const FULL = 16 * 1024 * 1024;
const WORK = {
  get: ['get().independent_http(9)', '200 9', true],
  cached: ['Request::get("/get").cache(exact_data_seam::CacheMode::OnlyIfCached)', '200 9', false],
  post: ['post()', '200 9', true],
  long: ['get().independent_http(8)', 'Refused: The reply is larger than 8 bytes', true],
  full: ['get()', 'Refused: The reply is larger than 167', true],
  none: ['get().independent_http(0)', 'from 1 byte to 64 MiB', false],
  far: ['Request::post_json("/far", "").body_from("app:/data/clip").body_range((1 << 53) + 1, None)', 'start must be a whole number', false],
  stream: ['{ let mut request = get().independent_http(9); request.stream = true; request }', 'cannot run a stream', false],
  ordered: ['{ let mut request = get(); request.stream = true; request }', 'cannot run a stream', false],
  native: ['Request::native(vec![])', 'cannot run a native call', false],
  process: ['Request::process(vec![], false, 100)', 'cannot run a process', false],
  socket: ['Request::socket("wss://example.com/")', 'cannot run a WebSocket', false],
  storage: ['Request::storage(vec![1])', 'cannot run storage', false],
  topic: ['{ store.observe_topic("news"); get() }', 'cannot watch a topic', false],
  secret: ['{ store.set("token", "value")?; get() }', 'secret token is not granted', false],
  scope: ['{ let mut request = get(); request.grants = Some("net.fetch self".into()); request }', 'cannot narrow the grants', false],
  lane: ['post()', '200 9', true],
  apart: ['post().independent_http(9)', '200 9', true],
};
const WORK_CONTRACT = `component App:
  mutation told as shape string
  mutation also as shape string
  action ask(kind: string):
    send told = tell(kind)
  action twice(kind: string):
    send told = tell(kind)
    send also = tell(kind)
  view:
    column:
${Object.keys(WORK).map(kind => `      button "${kind}" press=${['lane', 'apart'].includes(kind) ? 'twice' : 'ask'}("${kind}")`).join('\n')}
      if pending(told) || pending(also):
        text "Asking" testId="told"
      else:
        match failure(told):
          some(f):
            text f.message testId="told"
          none:
            text told ?? "-" testId="told"
`;
const WORK_RUST = `use exact_data_seam::{Answer, DataError, DataSource, Outcome, Request, Store, Value};

struct Work;

impl DataSource for Work {
    fn grants(&self) -> &str { "secret.keep token" }
    fn activate(&mut self) -> Result<(), DataError> { ACTIVATE }
    fn query(&mut self, source: &str, _: &[Value]) -> Result<Value, DataError> {
        Err(DataError::UnknownSource(source.into()))
    }
    fn answer(&mut self, store: &mut Store, _: &str, args: &[Value]) -> Result<Answer, DataError> {
        let kind = args[0].as_str().unwrap().trim_end();
        let get = || Request::get(&format!("/{kind}"));
        let post = || Request::post_json(&format!("/{kind}"), "{}");
        Ok(Answer::Later(match kind {
${Object.entries(WORK).map(([kind, [request]]) => `            "${kind}" => ${request},`).join('\n')}
            "bare" | "body" => get(),
            "error" => Request::get(&format!("https://{}.example.com", "x".repeat(60))),
            _ => unreachable!(),
        }))
    }
    fn parse(&mut self, _: &mut Store, _: &str, _: &[Value], outcome: Outcome) -> Result<Answer, DataError> {
        Ok(Answer::Now(Value::str(&match outcome {
            Outcome::Response(reply) => format!("{} {}", reply.status, reply.body.len()),
            Outcome::Failed { kind, message } => format!("{kind:?}: {message}"),
            _ => unreachable!(),
        })))
    }
}
exact_logic_abi::export!(Work, Work);
`;
const WORK_APP = `export const grants = "net.fetch self\\nfs.read app:/data/clip"\n`;

test('a Rust source makes other HTTP requests, and the page names the work it cannot do', async () => {
  await withBrowserApp('rust-work', async (app, browser) => {
    const published = await publish(app, WORK_CONTRACT, WORK_APP, WORK_RUST.replace('ACTIVATE', 'Ok(())'));
    const received = [], open = {lane: 0, apart: 0}, most = {lane: 0, apart: 0};
    const server = serve(published, async (path, request) => {
      const kind = path.slice(1);
      received.push([kind, request.method, await request.text()]);
      if (kind in open) {
        most[kind] = Math.max(most[kind], ++open[kind]);
        // Long enough for a second request that does not wait for this reply.
        await Bun.sleep(300);
        open[kind]--;
      }
      const headers = kind === 'get' ? {'cache-control': 'max-age=600'} : {'x-large': 'x'.repeat(200)};
      return new Response(kind === 'bare' ? null : new Uint8Array(kind === 'full' ? FULL : 9), {headers});
    });
    try {
      const page = await browser.newPage();
      page.setDefaultTimeout(10000);
      await page.goto(server.url.href);
      const sent = [];
      for (const [kind, [work, answer, asks]] of Object.entries(WORK)) {
        const request = work.startsWith('post') ? [kind, 'POST', '{}'] : [kind, 'GET', ''];
        if (asks) sent.push(request);
        if (kind in open) sent.push(request);
        await page.getByRole('button', {name: kind, exact: true}).click();
        await page.getByTestId('told').filter({hasText: answer}).waitFor();
        await page.getByTestId('told').filter({hasNotText: 'Asking'}).waitFor();
        expect(received).toEqual(sent);
      }
      expect(most).toEqual({lane: 1, apart: 2});

      // The first size leaves 73 bytes for an outcome, and the second leaves too few for any.
      const [entry] = new Bun.Glob('exact-app-modules/*/index.mjs').scanSync(published.site);
      const told = await page.evaluate(async ([entry, sizes]) => {
        const {tell} = await import('/' + entry);
        const told = [];
        for (const [kind, size] of sizes) told.push(await tell(kind.padEnd(size)).catch(String));
        return told;
      }, [entry, [['bare', FULL - 110], ['body', FULL - 110], ['error', FULL - 110], ['post', FULL - 41]]]);
      expect(told).toEqual([
        'Refused: No room is left for the reply', 'Refused: No room is left for the reply',
        'Refused: ' + ('Grant net.fetch for https://' + 'x'.repeat(60)).slice(0, 68),
        'RangeError: A call to a Rust source holds at most 16 MiB',
      ]);
      expect(received).toEqual([...sent, ['bare', 'GET', ''], ['body', 'GET', '']]);
    } finally {
      server.stop(true);
    }
  });
}, 180000);

test('a Rust module that cannot start leaves no worker', async () => {
  await withBrowserApp('rust-start', async (app, browser) => {
    const refusal = 'Err(DataError::Unavailable("no table".into()))';
    const published = await publish(app, WORK_CONTRACT, WORK_APP, WORK_RUST.replace('ACTIVATE', refusal));
    const server = serve(published, () => new Response(null, {status: 404}));
    try {
      const page = await browser.newPage();
      page.setDefaultTimeout(10000);
      const workers = [];
      page.on('worker', worker => workers.push(worker));
      await page.goto(server.url.href);
      for (const kind of ['get', 'post']) {
        await page.getByRole('button', {name: kind, exact: true}).click();
        await page.getByTestId('told').filter({hasText: 'The Rust module stopped until the page reloads: no table'}).waitFor();
      }
      expect(workers.length).toBe(1);
      if (page.workers().length) await workers[0].waitForEvent('close');

      // The page answers for the error of a worker whose script fails.
      const [entry] = new Bun.Glob('exact-app-modules/*/index.mjs').scanSync(published.site);
      const failed = await page.evaluate(async entry => {
        let fault;
        window.Worker = class extends Worker {
          constructor() {
            super(URL.createObjectURL(new Blob(["throw Error('no script')"])));
            this.addEventListener('error', event => { fault = event; });
          }
        };
        const {tell} = await import('/' + entry + '?script');
        const told = await Promise.all(['get', 'post'].map(kind => tell(kind).catch(error => error.message)));
        return [fault.defaultPrevented, ...told.map(text => text.includes('no script'))];
      }, entry);
      expect(failed).toEqual([true, true, true]);
    } finally {
      server.stop(true);
    }
  });
}, 180000);
