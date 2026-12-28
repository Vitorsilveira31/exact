import {expect, test} from 'bun:test';
import {exerciseSource} from './support/exercise-source.mjs';

const app = failed => `type Ack = { error: string }

api desk:
  url "https://desk.example"
  source decide(id: string) -> Ack:
    post "/decide"
    body json
  source revoke(id: string) -> Ack:
    post "/revoke"
    body json

component App:
  state log = ""
  mutation decided as shape Ack then noteError${failed}
  mutation revoked as shape Ack queue then noteError
  mutation quiet as shape Ack then done
  action noteError(r: Ack):
    log = \`\${log}\${r.error},\`
  action done:
    log = \`\${log}done,\`
  action decide:
    send decided = desk.decide("a")
  action clear:
    decided = none
  action revoke:
    send revoked = desk.revoke("b")
  action plain:
    send quiet = desk.revoke("c")
  view:
    column:
      button "Decide" press=decide
      button "Clear" press=clear
      button "Revoke" press=revoke
      button "Plain" press=plain
      text log testId="log"
      text \`\${match decided { case some(r) => r.error, case none => "empty" }}\` testId="slot"
`;

const FAILED = `
    on failed(e):
      log = \`\${log}\${e.code},\``;

const reads = page => (id, text) => page.getByTestId(id).and(page.getByText(text, {exact: true})).waitFor();

for (const failed of ['', FAILED]) {
  test('a shared handler gets each reply' + (failed && ' beside a failure handler'), () =>
    exerciseSource(app(failed), [[], ['--dev']], async (page, {click}) => {
      const answers = [], shows = reads(page);
      await page.route('https://desk.example/**', route => route.fulfill(answers.shift()));
      const press = async (name, answer) => {
        answers.push(typeof answer === 'number' ? {status: answer} : {json: {error: answer}});
        await click(name);
      };
      await page.goto('https://app.test/');
      await press('Decide', 'no');
      await shows('log', 'no,');
      await press('Revoke', 'late');
      await shows('log', 'no,late,');
      await press('Plain', 'unread');
      await shows('log', 'no,late,done,');
      if (failed) {
        await press('Decide', 500);
        await shows('log', 'no,late,done,error,');
      }
    }), 60000);
}

test('the handler keeps its reply when the mutation is cleared before it runs', () =>
  exerciseSource(app(''), [['--dev']], async (page, {click}) => {
    const shows = reads(page), held = Promise.withResolvers();
    await page.route('https://desk.example/**', route => held.resolve(route));
    await page.goto('https://app.test/');
    await click('Decide');
    await held.promise;
    const between = await page.evaluate(() => {
      const {exact} = document.body, read = id => document.querySelector(`[data-testid=${id}]`).textContent;
      exact.deferLanding = true;
      exact.deliver(exact.capabilities.at(-1), {status: 200, body: '{"error":"kept"}'});
      const landed = read('slot');
      [...document.querySelectorAll('button')].find(b => b.textContent === 'Clear').click();
      return [landed, read('slot'), read('log')];
    });
    expect(between).toEqual(['kept', 'empty', '']);
    await page.evaluate(() => { document.body.exact.deferLanding = false; });
    await shows('log', 'kept,');
  }), 60000);

const routed = `type Ack = { error: string }
type Item = { id: string, start: number }

api desk:
  url "https://desk.example"
  source decide(id: string) -> Ack:
    post "/decide"
    body json

routes nav:
  board "/" Board render=build
  about "/about" About render=build
  notfound render=build

component App:
  view:
    column:
      outlet

component About:
  view:
    text "About"

component Child(id: string, start: number):
  state log = ""
  derive key = \`\${id}:\${start}\`
  mutation sent as shape Ack
    then landed
    on failed(e):
      log = \`\${key} \${start} \${e.code}\`
  action ask:
    send sent = desk.decide(id)
  action landed:
    log = \`\${key} \${start} \${sent?.error ?? ""}\`
  view:
    column:
      button \`Send \${id}\` press=ask
      text log testId=id

component Board:
  state item: Item? = some(Item(id="one", start=1))
  state rows: Item[] = [Item(id="two", start=2)]
  view:
    column:
      match item:
        some(it):
          Child(id=it.id, start=it.start)
          for row in rows key=row.id:
            if row.start > it.start:
              Child(id=row.id, start=it.start)
        none:
          text "empty"
`;

test('a handler in a row of a routed page reads the values of the row', () =>
  exerciseSource(routed, [[], ['--dev']], async (page, {click}) => {
    const answers = [{json: {error: 'yes'}}, {status: 500}], shows = reads(page);
    await page.route('https://desk.example/**', route => route.fulfill(answers.shift()));
    await page.goto('https://app.test/');
    await click('Send one');
    await shows('one', 'one:1 1 yes');
    await click('Send two');
    await shows('two', 'two:1 1 error');
  }), 60000);
