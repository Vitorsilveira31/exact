import {readFileSync} from 'node:fs';
import {expect, test} from 'bun:test';
import {exerciseSource} from './support/exercise-source.mjs';

export function editorTests(editor, signIn) {
test('a conditional editor preserves the last root writer’s refresh on cancellation', async () => {
  const source = `source read() -> string:
  url "https://save.example/list"
source write(title: string) -> string:
  url "https://save.example/{title}"
  method "POST"
component App:
  resource latest = read() as shape string
  mutation first as shape string refreshes latest
  mutation last as shape string refreshes latest
  state open = true
  action sendBoth:
    send first = write("first")
    send last = write("last")
  action cancel:
    last = none
  view:
    column:
      button "Send" press=sendBoth
      button "Cancel" press=cancel
      text latest
      if open:
        Editor()
component Editor:
  mutation saved as shape string
  action save:
    send saved = write("editor")
  view:
    button "Save" press=save
`;
  await exerciseSource(source, [['--dev']], async page => {
    await page.route('https://save.example/**', () => {});
    await page.goto('https://app.test/');
    expect(await page.evaluate(() => {
      const {exact} = document.body;
      const [send, cancel] = document.querySelectorAll('button');
      exact.deliver(exact.capabilities[0], {status:200, body:'"initial"'});
      send.click();
      exact.deliver(exact.capabilities[1], {status:500, body:''});
      const before = exact.work.length;
      cancel.click();
      return [before, exact.cancelled, exact.work.map(w => new URL(w.url).pathname)];
    })).toEqual([3, [3], ['/list', '/first', '/last', '/list']]);
  });
}, 30000);

test('an editor reads its list again after it cancels its save', async () => {
  const source = `source read() -> string:
  url "https://save.example/list"
source write(title: string) -> string:
  url "https://save.example/{title}"
  method "POST"
component App:
  state open = true
  action toggle:
    open = !open
  view:
    column:
      button "Toggle" press=toggle
      if open:
        Editor()
component Editor:
  resource latest = read() as shape string
  mutation saved as shape string refreshes latest
  action save:
    send saved = write("editor")
  action clear:
    saved = none
  view:
    column:
      button "Save" press=save
      button "Clear" press=clear
      text latest
`;
  await exerciseSource(source, [['--dev']], async page => {
    await page.route('https://save.example/**', () => {});
    await page.goto('https://app.test/');
    expect(await page.evaluate(() => {
      const {exact} = document.body;
      const press = i => document.querySelectorAll('button')[i].click();
      const cancel = () => {
        press(1);
        press(2);
      };
      cancel();
      press(0);
      press(0);
      cancel();
      return exact.work.map(w => new URL(w.url).pathname);
    })).toEqual(['/list', '/editor', '/list', '/list', '/editor', '/list']);
  });
}, 30000);

test('parallel replies from the previous editor leave pending and failed saves alone', async () => {
  const source = editor.replace('Reply then done', 'Reply parallel').replace('disabled=pending(saved) ', '');
  await exerciseSource(source, [['--dev']], async page => {
    await page.route('https://example.invalid/**', () => {});
    await page.goto('https://app.test/');
    expect(await page.evaluate(() => {
      const {exact} = document.body;
      const [edit, save] = document.querySelectorAll('button');
      save.click();
      save.click();
      edit.click();
      edit.click();
      document.querySelectorAll('button')[1].click();
      const reply = (index, status) => {
        exact.deliver(exact.capabilities[index], {status, body:'{"ok":true}'});
        return [document.querySelector('[data-testid=status]').textContent, document.querySelector('input').value];
      };
      return [reply(0, 500), reply(2, 500), reply(1, 200)];
    })).toEqual([['true|false|empty', ''], ['false|true|empty', 'retry'], ['false|true|empty', 'retry']]);
  });
}, 30000);

test('a detached queued header failure lets the next editor send without running the old handler', async () => {
  const source = editor.replace('Reply then done', 'Reply queue then done')
    .replace('    body json', '    header "X-Title" "{title}"\n    body json')
    .replace('    send saved = store.save(title)', `    send saved = store.save(title)
    if title == "A":
      send saved = store.save("bad\\nheader")`);
  await exerciseSource(source, [['--dev']], async (page, {click, edit}) => {
    await page.route('https://example.invalid/**', () => {});
    await page.goto('https://app.test/');
    await edit('Title').fill('A');
    await click('Save');
    await click('Edit');
    await click('Edit');
    await edit('Title').fill('B');
    await click('Save');
    expect(await page.evaluate(() => {
      const {exact} = document.body;
      const before = exact.work.length;
      exact.deliver(exact.capabilities[0], {status:200, body:'{"ok":true}'});
      const titles = exact.work.map(w => new Headers(w.headers).get('X-Title'));
      return [before, titles, document.querySelector('[data-testid=status]').textContent];
    })).toEqual([1, ['A', 'B'], 'true|false|empty']);
    expect(await edit('Title').inputValue()).toBe('B');
  });
}, 30000);

for (const [build, flags] of [['release', []], ['development', ['--dev']]]) {
  for (const initiallyOpen of [true, false]) {
    const state = initiallyOpen ? 'already detached' : 'still pending';
    test(`login resets an editor whose save is ${state} in ${build}`, async () => {
      const manifest = JSON.parse(readFileSync(new URL('./auth-cookie/app.json', import.meta.url)));
      const source = 'type Account = { state: string, subject: string, error: string }\n' +
        editor.replace('  state editing = true', `  resource account = exactAccount() as shape Account\n  state editing = ${initiallyOpen}`)
          .replace('      if editing:', '      text account.subject\n      if editing:');
      await exerciseSource(source, [flags], async (page, {click, show}) => {
        await page.route('https://example.invalid/**', () => {});
        await signIn(page, show);
        if (!initiallyOpen) await click('Edit');
        await click('Save');
        const status = page.getByTestId('status');
        expect(await status.textContent()).toBe('true|false|empty');
        if (initiallyOpen) {
          await click('Edit');
          await click('Edit');
          expect(await status.textContent()).toBe('false|false|empty');
        }
        await page.evaluate(() => {
          dispatchEvent(new PageTransitionEvent('pagehide', {persisted:true}));
          dispatchEvent(new PageTransitionEvent('pageshow', {persisted:true}));
        });
        await show('reader2');
        expect(await status.count()).toBe(initiallyOpen ? 1 : 0);
        if (!initiallyOpen) await click('Edit');
        expect(await status.textContent()).toBe('false|false|empty');
      }, manifest);
    }, 30000);
  }

  for (const owner of ['root', 'conditional']) {
    for (const {problem, header, handler} of [
      {problem:'an invalid header', header:true},
      {problem:'an invalid header with a handler', header:true, handler:true},
      {problem:'a refused width'},
    ]) {
      test(`${owner} queue sends B after ${problem} in ${build}`, async () => {
        const requests = [];
        const first = Promise.withResolvers();
        const second = Promise.withResolvers();
        const server = Bun.serve({hostname:'127.0.0.1', port:0, async fetch(request) {
          const title = request.headers.get('X-Title') ?? (await request.json()).title;
          requests.push(title);
          if (title === 'A') {
            await first.promise;
            return Response.json(header ? 24 : -1);
          }
          await second.promise;
          return Response.json(42);
        }});
        const child = `  state editing = true
  action toggle:
    editing = !editing
  view:
    column:
      button "Edit" press=toggle
      if editing:
        Editor()
component Editor:
`;
        const source = `api store:
  url "${server.url.origin}"
  source save(title: string) -> number:
    post "/notes"
    body json${header ? '\n    header "X-Title" "{title}"' : ''}
component App:
${owner === 'conditional' ? child : ''}  state handled = 0
  mutation saved as shape number queue${handler ? '\n    on failed(e):\n      handled = handled + 1' : ''}
  action first:
    send saved = store.save("A")${header ? '\n    send saved = store.save("bad\\nheader")' : ''}
  action second:
    send saved = store.save("B")
  view:
    column:
      button "Save A" press=first
      button "Save B" press=second
      text handled.toString() testId="handled"
      text \`\${pending(saved)}|\${failed(saved)}|\${match saved { case some(v) => v, case none => 0 }}\` width=(match saved { case some(v) => v, case none => 20 })
`;
        try {
          await exerciseSource(source, [flags], async (page, {serve, click, show}) => {
            await page.route(server.url.origin + '/**', route =>
              route.request().method() === 'POST' ? route.continue() : serve(route));
            await page.goto(server.url.href);
            await click('Save A');
            if (header && owner === 'conditional') {
              await click('Edit');
              await click('Edit');
            }
            await click('Save B');
            await show('true|false|0');
            const sendingB = page.waitForRequest(request => request.method() === 'POST' &&
              (request.headers()['x-title'] ?? request.postDataJSON().title) === 'B');
            first.resolve();
            await sendingB;
            const previous = header && owner === 'root' ? 24 : 0;
            await show(`true|false|${previous}`);
            expect(await page.getByTestId('handled').textContent()).toBe(handler && owner === 'root' ? '1' : '0');
            second.resolve();
            await show('false|false|42');
            expect(requests).toEqual(['A', 'B']);
            if (header) {
              await click('Save A');
              await show('false|true|24');
              expect(requests).toEqual(['A', 'B', 'A']);
            }
          });
        } finally {
          first.resolve();
          second.resolve();
          server.stop(true);
        }
      }, 30000);
    }
  }
}
}
