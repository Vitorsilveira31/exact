import {expect, test} from 'bun:test';
import location from '../../modules/registry/declarations/location.json' with {type: 'json'};
import cookie from './auth-cookie/app.json' with {type: 'json'};
import {exerciseSource} from './support/exercise-source.mjs';

const app = `type Reply = { ok: bool }

source archive(id: string) -> Reply:
  url "https://mail.example/archive"
  method "POST"
  body json

source named(id: string) -> Reply:
  url "https://mail.example/named"
  method "POST"
  header "X-Id" "{id}"

component App:
  state rows = ["a", "b"]
  state failures = ""
  mutation archived as shape Reply parallel on failed(e, id):
    failures = \`\${failures}[\${id}:\${e.code}]\`
  action remove(id: string):
    send archived = archive(id) key=id
  action swap:
    rows = ["b", "a"]
  action hide:
    rows = ["b"]
  action all:
    rows = ["a", "b"]
  action refused:
    send archived = named("a\\nb") key="refused"
  view:
    column:
      button "Swap" press=swap
      button "Hide" press=hide
      button "All" press=all
      button "Refused" press=refused
      text \`\${pending(archived)} \${failures}\` testId="status"
      for id in rows key=id:
        row:
          button \`Archive \${id}\` press=remove(id)
          text (pending(archived, id) ? "Saving" : "Idle") testId=\`row-\${id}\`
`;

/** Hold each request to the server. `next` returns the oldest one that no caller has taken. */
async function hold(page) {
  const waiting = [], takers = [];
  await page.route('https://mail.example/**', route => {
    const taker = takers.shift();
    if (taker) taker(route); else waiting.push(route);
  });
  return () => waiting.length ? Promise.resolve(waiting.shift()) : new Promise(done => takers.push(done));
}

const reads = page => async (id, text) =>
  page.getByTestId(id).and(page.getByText(text, {exact:true})).waitFor();
const reply = route => route.fulfill({json:{ok:true}});

test('each row follows its own sends while the rows move and leave', () =>
  exerciseSource(app, [[], ['--dev']], async (page, {click}) => {
    const next = await hold(page), shows = reads(page);
    await page.goto('https://app.test/');
    await click('Archive a');
    const a = await next();
    expect(a.request().postData()).toBe('{"id":"a"}');
    await click('Archive b');
    const b = await next();
    await shows('row-a', 'Saving');
    await shows('row-b', 'Saving');
    await reply(b);
    await shows('row-b', 'Idle');
    await shows('row-a', 'Saving');
    await click('Swap');
    await shows('row-a', 'Saving');
    await shows('row-b', 'Idle');
    await click('Hide');
    await a.abort();
    await shows('status', 'false [a:offline]');
    await click('All');
    await shows('row-a', 'Idle');
    await click('Archive a');
    const retry = await next();
    expect(retry.request().postData()).toBe('{"id":"a"}');
    await shows('row-a', 'Saving');
    await shows('row-b', 'Idle');
    await reply(retry);
    await shows('row-a', 'Idle');
    await shows('status', 'false [a:offline]');
  }), 60000);

test('two sends of one key wait for the last, and failures keep their order', () =>
  exerciseSource(app, [[], ['--dev']], async (page, {click}) => {
    const next = await hold(page), shows = reads(page);
    await page.goto('https://app.test/');
    await click('Archive a');
    const first = await next();
    await click('Archive a');
    const second = await next();
    await reply(second);
    await click('Refused');
    await shows('status', 'true [refused:error]');
    await shows('row-a', 'Saving');
    await first.fulfill({status:500});
    await shows('row-a', 'Idle');
    await shows('status', 'false [refused:error][a:error]');
  }), 60000);

test('each repeated component follows its own keyed sends', () =>
  exerciseSource(`type Reply = { ok: bool }
source archive(id: string) -> Reply:
  url "https://mail.example/archive"
  method "POST"
  body json
component App:
  view:
    column:
      for id in ["a", "b"] key=id:
        Row(id=id)
component Row(id: string):
  state error = ""
  mutation saved as shape Reply parallel on failed(e, part):
    error = \`\${part}:\${e.code}\`
  action save(part: number):
    send saved = archive(id) key=part
  view:
    row:
      button \`\${id} one\` press=save(1)
      button \`\${id} two\` press=save(2)
      text \`\${pending(saved)} \${pending(saved, 1)} \${pending(saved, 2)} \${error}\` testId=id
`, [[], ['--dev']], async (page, {click}) => {
    const next = await hold(page), shows = reads(page);
    await page.goto('https://app.test/');
    await click('a one');
    const one = await next();
    await click('a two');
    const two = await next();
    await shows('a', 'true true true');
    await shows('b', 'false false false');
    await reply(two);
    await shows('a', 'true true false');
    await one.abort();
    await shows('a', 'false false false 1:offline');
    await shows('b', 'false false false');
  }), 60000);

test('a package call follows its key beside a mutation without keys', () =>
  exerciseSource(`use getCurrentPosition, geolocationPermission, GeolocationResult, GeolocationPermission from "${location.name}"
component App:
  mutation located as shape GeolocationResult parallel
  mutation asked as shape GeolocationPermission
  action find(id: string):
    send located = getCurrentPosition() key=id
  action ask:
    send asked = geolocationPermission()
  view:
    column:
      button "Find a" press=find("a")
      button "Find b" press=find("b")
      button "Ask" press=ask
      text \`\${pending(located, "a")} \${pending(located, "b")}\` testId="waiting"
      text (match located { case some(r) => r.status, case none => "none" }) testId="place"
      text (match asked { case some(r) => r.state, case none => "none" }) testId="permission"
`, [[], ['--dev']], async (page, {click}) => {
    const shows = reads(page);
    await page.addInitScript(() => {
      globalThis.held = [];
      navigator.geolocation.getCurrentPosition = (_, failed) => { held.push(() => failed({code:1})); };
      navigator.permissions.query = async () => ({state:'denied'});
    });
    await page.goto('https://app.test/');
    await click('Find a');
    await click('Find b');
    await page.waitForFunction(() => held.length === 2);
    await shows('waiting', 'true true');
    await page.evaluate(() => held[1]());
    await shows('waiting', 'true false');
    await shows('place', 'denied');
    await page.evaluate(() => held[0]());
    await shows('waiting', 'false false');
    await click('Ask');
    await shows('permission', 'denied');
  }, {name:'Places', app:{id:'dev.exact.places', name:'Places'}, packages:[location.name], grants:['geolocation']}), 60000);

test('a row that closes and opens again does not wait for its old send', () =>
  exerciseSource(`source archive(id: string) -> string:
  url "https://mail.example/archive"
  method "POST"
  body json
component App:
  state open = true
  action toggle:
    open = !open
  view:
    column:
      button "Toggle" press=toggle
      if open:
        Row(id="a")
component Row(id: string):
  state seen = ""
  mutation saved as shape string parallel
  action save:
    send saved = archive(id) key=id
    seen = \`own \${pending(saved, id)}\`
  action look:
    seen = \`look \${pending(saved, id)}\`
  view:
    column:
      button "Save" press=save
      button "Look" press=look
      text \`\${pending(saved)} \${pending(saved, id)} \${seen}\` testId="row"
`, [[], ['--dev']], async (page, {click}) => {
    const next = await hold(page), shows = reads(page);
    await page.goto('https://app.test/');
    await click('Save');
    const old = await next();
    // An action reads the sends that ran before it.
    await shows('row', 'true true own false');
    await click('Toggle');
    await click('Toggle');
    await shows('row', 'false false');
    await click('Look');
    await shows('row', 'false false look false');
    await click('Save');
    const current = await next();
    await old.fulfill({json:'old'});
    await shows('row', 'true true own false');
    await current.fulfill({json:'new'});
    await shows('row', 'false false own false');
  }), 60000);

test('an answer that the view refuses still ends the wait of its key', () =>
  exerciseSource(`type Reply = { ok: bool, count: number }
source archive(id: string) -> Reply:
  url "https://mail.example/archive"
  method "POST"
  body json
component App:
  state seen = ""
  mutation archived as shape Reply parallel
  action remove(id: string):
    send archived = archive(id) key=id
  action look:
    seen = \`look \${pending(archived, "a")}\`
  view:
    column:
      button "Archive a" press=remove("a")
      button "Archive b" press=remove("b")
      button "Look" press=look
      text \`\${pending(archived, "a")} \${pending(archived, "b")} \${seen}\` testId="status"
      for i in range(match archived { case some(r) => r.count, case none => 1 }) key=i:
        text \`Item \${i}\`
`, [[], ['--dev']], async (page, {click}) => {
    const next = await hold(page), shows = reads(page);
    await page.goto('https://app.test/');
    await click('Archive a');
    const a = await next();
    await click('Archive b');
    const b = await next();
    await shows('status', 'true true');
    await a.fulfill({json:{ok:true, count:-1}});
    await shows('status', 'false true');
    await click('Look');
    await shows('status', 'false true look false');
    await b.fulfill({json:{ok:true, count:2}});
    await shows('status', 'false false look false');
  }), 60000);

test('a login change ends each keyed send, also when the view refuses it', () =>
  exerciseSource(`type Account = { state: string, subject: string, error: string }
source keep(id: string) -> string:
  url "https://app.test/api/{id}"
  method "POST"
component App:
  state open = false
  state log = ""
  resource account = exactAccount() as shape Account
  mutation saved as shape string parallel on failed(e, id):
    log = \`\${log}[\${id}:\${e.code}]\`
  action save:
    send saved = keep("a") key="a"
  action look:
    open = true
    log = \`look \${pending(saved)} \${pending(saved, "a")}\`
  view:
    column:
      text account.state
      button "Save" press=save
      button "Look" press=look
      text \`\${pending(saved)} \${pending(saved, "a")} \${log}\` testId="status"
      for i in range(open || pending(account) || account.state == "signed-in" ? 1 : -1) key=i:
        text \`Item \${i}\`
`, [[], ['--dev']], async (page, {click, show}) => {
    const shows = reads(page), sent = [];
    const headers = {'Exact-Login':'first'.padEnd(22, '0'), 'Cache-Control':'no-store'};
    await page.route('**/auth/session', route => route.fulfill({headers, json:{state:'signed-in', subject:'alice', error:''}}));
    await page.route('**/api/*', route => { sent.push(route); });
    const fenced = page.waitForEvent('console', message => message.text().includes('a fence could not commit'));
    await page.goto('https://app.test/');
    await show('signed-in');
    await click('Save');
    await shows('status', 'true true');
    // Another tab starts to sign out. Until it reports back, this one has no login.
    await page.evaluate(name => new BroadcastChannel(name).postMessage({tab:'other', sure:false}),
      'exact-auth:com.exact.notebook:http://127.0.0.1:8787');
    await fenced;
    await click('Look');
    await shows('status', 'false false look false false');
    await click('Save');
    await shows('status', 'false false look false false');
    // The browser drops the answer of a cancelled request, so hand the page a late one too.
    await sent[0].fulfill({json:'late', headers}).catch(() => {});
    await click('Look');
    await shows('status', 'false false look false false');
    expect(sent.length).toBe(1);
  }, cookie), 60000);

const revisions = `type Reply = { revision: number }
source store(id: string) -> Reply:
  url "https://mail.example/store"
  method "POST"
  body json
component App:
  state rows = ["a", "b"]
  state log = ""
  mutation saved as shape Reply parallel then landed
  action save(id: string):
    send saved = store(id) key=id
  action landed(reply, id):
    log = \`\${log}[\${id}:\${reply.revision.toFixed(0)}]\`
  action hide:
    rows = ["b"]
  view:
    column:
      button "Hide" press=hide
      text log testId="log"
      text \`\${pending(saved)}\` testId="any"
      for id in rows key=id:
        button \`Save \${id}\` press=save(id)
`;

const revision = (route, revision) => route.fulfill({json:{revision}});

test('each parallel reply runs then once with its key, though its row has left', () =>
  exerciseSource(revisions, [[], ['--dev']], async (page, {click}) => {
    const next = await hold(page), shows = reads(page);
    const served = await page.goto('https://app.test/');
    // Nothing reads a failure, so the page has no decoder for one.
    expect(await served.text()).not.toContain('httpFailure');
    await click('Save a');
    const a = await next();
    expect(a.request().postData()).toBe('{"id":"a"}');
    await click('Save b');
    const b = await next();
    await revision(b, 41);
    await shows('log', '[b:41]');
    await click('Hide');
    await revision(a, 42);
    await shows('log', '[b:41][a:42]');
    await click('Save b');
    await (await next()).abort();
    await shows('any', 'false');
    await shows('log', '[b:41][a:42]');
  }), 60000);

test('replies and failures of one parallel mutation keep the order of acceptance', () =>
  exerciseSource(revisions
    .replace('then landed', 'then landed on failed(e, id):\n    log = `${log}[${id}:${e.code}]`')
    .replace(/ key=id\n/, ' key=(id + "!")\n'), [[], ['--dev']], async (page, {click}) => {
    const next = await hold(page), shows = reads(page);
    await page.goto('https://app.test/');
    await click('Save a');
    const a = await next();
    await click('Save b');
    const b = await next();
    await b.abort();
    await shows('log', '[b!:offline]');
    await revision(a, 42);
    await shows('log', '[b!:offline][a!:42]');
  }), 60000);

test('a repeated component receives the replies to its own sends, with no key', () =>
  exerciseSource(`type Reply = { revision: number }
source store(id: string) -> Reply:
  url "https://mail.example/store"
  method "POST"
  body json
component App:
  view:
    column:
      for id in ["a", "b"] key=id:
        Row(id=id)
component Row(id: string):
  state log = ""
  mutation saved as shape Reply parallel then landed
  action save:
    send saved = store(id)
  action landed(reply):
    log = \`\${log}[\${id}:\${reply.revision.toFixed(0)}]\`
  view:
    row:
      button \`Save \${id}\` press=save
      text \`log \${log}\` testId=id
`, [[], ['--dev']], async (page, {click}) => {
    const next = await hold(page), shows = reads(page);
    await page.goto('https://app.test/');
    await click('Save a');
    const first = await next();
    await click('Save a');
    const second = await next();
    await revision(second, 2);
    await shows('a', 'log [a:2]');
    await revision(first, 1);
    await shows('a', 'log [a:2][a:1]');
    await shows('b', 'log ');
  }), 60000);
