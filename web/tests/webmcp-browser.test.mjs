import {expect, test} from 'bun:test';
import {readFileSync} from 'node:fs';
import {fileURLToPath} from 'node:url';
import {exerciseSource} from './support/exercise-source.mjs';

const both = [[], ['--dev']];
const manifest = tools => ({name:'Shopping', app:{id:'dev.exact.shopping', name:'Shopping'}, intents:{tools}});

const shopping = `component App:
  state items: string[] = []
  state lastFailed = false
  derive count = items.length
  tool listItems reads "The shopping list, one item per line." = listItems
    returns items.join("\\n")
  tool addItem writes additive closed "Add an item. Fails for an empty name." = addItem
    returns \`\${items.length} on the list\`
    fails when lastFailed
    available when items.length < 2
  tool rename writes "Rename the first item." = rename
    returns count
  tool clearList destroys "Remove every item." = clearList
  action listItems
  action addItem(name: string, aisle: enum<"produce", "dairy">, quantity: number):
    let refused = name.trim() == ""
    lastFailed = refused
    if !refused:
      items = items.concat([\`\${quantity} \${name.trim()} (\${aisle})\`])
  action rename(name: string):
    items = [name].concat(items.slice(1))
    focus("name")
  action clearList:
    items = []
  view:
    column:
      input id="name" aria-label="Name"
      text \`Items: \${count}\`
      for i in items key=i:
        text i
`;
const shoppingFaces = {
  listItems: {title:'List Items'},
  addItem: {title:'Add Item', parameters: {
    name: {title:'Name', description:'The item to buy.'},
    aisle: {title:'Aisle'},
    quantity: {title:'Quantity', type:'integer'},
  }},
  rename: {title:'Rename Item'},
  clearList: {title:'Clear List'},
};

const saving = `type Reply = { ok: bool }

source keep(id: string) -> Reply:
  url "https://notes.example/keep"
  method "POST"
  body json

component App:
  state log = ""
  mutation saved as shape Reply then landed
  tool save writes "Save a note." = save
    returns log
    fails when failed(saved)
  tool note writes additive closed "Add a note." = note
    returns log
  action save(id: string):
    log = \`\${log}save;\`
    send saved = keep(id)
  action landed:
    log = \`\${log}landed;\`
  action note(text: string):
    log = \`\${log}\${text};\`
  view:
    column:
      text \`Log: \${log}\`
      button "Save" press=save("pressed")
`;
const savingFaces = {save:{title:'Save'}, note:{title:'Note'}};

/** Stand in for the browser's tools, whose calls a test starts, cancels and reads by number. */
const standIn = page => page.addInitScript(() => {
  const tools = new Map(), calls = [];
  document.modelContext = {
    async registerTool({execute, ...tool}, options) {
      if (tools.has(tool.name)) throw Error('Duplicate tool name');
      tools.set(tool.name, {tool, execute, options: Object.keys(options)});
      options.signal.addEventListener('abort', () => tools.delete(tool.name));
    },
  };
  globalThis.agent = {
    list: () => [...tools.values()].map(({tool, options}) => ({...tool, options})),
    // `client` has what else this browser passes to a call.
    start(name, input, client) {
      const control = new AbortController();
      const answer = tools.get(name).execute(input, {signal: control.signal, ...client});
      return calls.push({control, answer}) - 1;
    },
    cancel: call => calls[call].control.abort(),
    answer: call => calls[call].answer,
  };
});
const start = (page, name, input) => page.evaluate(([name, input]) => agent.start(name, input), [name, input]);
const answer = (page, call) => page.evaluate(call => agent.answer(call), call);
const call = async (page, name, input) => answer(page, await start(page, name, input));
const cancel = (page, call) => page.evaluate(call => agent.cancel(call), call);

const ended = {certainty:'applied', reason:'', stale:false, skipped:[], value:null, message:''};
const ok = (value, more) => ({...ended, outcome:'ok', value, ...more});
const refused = (reason, message) => ({...ended, outcome:'refused', certainty:'none', reason, message});
const uncertain = 'It may have taken effect. Read before calling again.';

/** Hold each save. `next` resolves with the oldest one that no caller has taken. */
async function hold(page) {
  const waiting = [], takers = [];
  await page.route('https://notes.example/**', route => {
    const taker = takers.shift();
    if (taker) taker(route); else waiting.push(route);
  });
  return () => waiting.length ? Promise.resolve(waiting.shift()) : new Promise(done => takers.push(done));
}
const reply = route => route.fulfill({json:{ok:true}, headers:{'Access-Control-Allow-Origin':'*'}});

/** The page's tools, as the browser takes them. */
async function describes(page) {
  await standIn(page);
  await page.goto('https://app.test/');
  const tools = await page.evaluate(() => agent.list());
  // `clearList` has no web face, and no option offers a tool to another origin.
  expect(tools.map(tool => [tool.name, tool.title, tool.options])).toEqual([
    ['listItems', 'List Items', ['signal']],
    ['addItem', 'Add Item', ['signal']],
    ['rename', 'Rename Item', ['signal']],
  ]);
  const [list, add, rename] = tools;
  expect(add.description).toBe('Add an item. Fails for an empty name.');
  expect(add.inputSchema).toEqual({
    type:'object',
    properties: {
      name: {title:'Name', description:'The item to buy.', type:'string'},
      aisle: {title:'Aisle', type:'string', enum:['produce', 'dairy']},
      quantity: {title:'Quantity', type:'integer'},
    },
    required:['name', 'aisle', 'quantity'], additionalProperties:false,
  });
  expect(add.outputSchema.required).toEqual(['outcome', 'certainty', 'reason', 'stale', 'skipped', 'value', 'message']);
  expect(rename.outputSchema.properties.value.anyOf).toEqual([{type:'number'}, {type:'null'}]);
  const hints = {readOnlyHint:false, destructiveHint:false, consequentialHint:false, untrustedContentHint:true};
  expect(add.annotations).toEqual(hints);
  expect(list.annotations).toEqual({...hints, readOnlyHint:true});
  expect(rename.annotations).toEqual({...hints, consequentialHint:true, untrustedContentHint:false});
}

/** A call that is cancelled while it waits never runs, and one that has begun runs to its end. */
async function cancels(page) {
  await standIn(page);
  const next = await hold(page), log = text => page.getByText(text, {exact:true}).waitFor();
  await page.goto('https://app.test/');
  const first = await start(page, 'save', {id:'a'}), saved = await next();
  expect(saved.request().postData()).toBe('{"id":"a"}');
  const second = await start(page, 'note', {text:'never'});
  const third = await start(page, 'note', {text:'third'});
  await log('Log: save;');
  await cancel(page, second);
  await cancel(page, first);
  await reply(saved);
  expect(await answer(page, second)).toEqual(refused('cancelled', 'The caller cancelled it before it ran'));
  expect(await answer(page, first)).toEqual(ok('save;landed;'));
  expect(await answer(page, third)).toEqual(ok('save;landed;third;'));
  await log('Log: save;landed;third;');
  return next;
}

test('the assistant lists the tools of the page and uses its actions', () =>
  exerciseSource(shopping, both, async (page, {show}) => {
    await describes(page);
    const milk = {name:'Milk', aisle:'dairy', quantity:2};
    for (const [input, message] of [
      [{...milk, quantity:'2'}, '`quantity` must be of type integer'],
      [{...milk, quantity:1.5}, '`quantity` must be of type integer'],
      [{...milk, aisle:'garden'}, '`aisle` must be one of produce, dairy'],
      [{name:'Milk', aisle:'dairy'}, '`quantity` is missing'],
      [{...milk, note:''}, 'There is no parameter `note`'],
      ['Milk', 'The arguments must be an object'],
    ]) expect(await call(page, 'addItem', input)).toEqual(refused('arguments', message));
    await show('Items: 0');

    expect(await call(page, 'addItem', milk)).toEqual(ok('1 on the list'));
    await show('2 Milk (dairy)');
    expect(await call(page, 'addItem', {...milk, name:' '})).toEqual(
      {...ok('1 on the list'), outcome:'failed', certainty:'uncertain', message:uncertain});
    // A call leaves the person's focus alone and says so.
    expect(await call(page, 'rename', {name:'Bread'})).toEqual(ok(1, {skipped:['focus']}));
    expect(await page.evaluate(() => document.activeElement === document.body)).toBe(true);
    expect(await call(page, 'addItem', {...milk, name:'Eggs'})).toEqual(ok('2 on the list'));
    expect(await call(page, 'addItem', milk)).toEqual(refused('unavailable', 'The tool is not available now'));
    expect(await call(page, 'listItems')).toEqual(ok('Bread\n2 Eggs (dairy)'));
    expect(await page.evaluate(() => agent.list().length)).toBe(3);
  }, manifest(shoppingFaces)), 60000);

test('calls run one after another and end when their work has settled', () =>
  exerciseSource(saving, both, async (page, {click}) => {
    const next = await cancels(page);
    const records = await page.evaluate(() => document.body.toolCalls);
    if (records) expect(records.map(row => [row.tool, row.outcome, row.cancelled])).toEqual([
      ['note', 'refused', true], ['save', 'ok', true], ['note', 'ok', false],
    ]);

    const failing = await start(page, 'save', {id:'b'});
    await (await next()).abort();
    expect(await answer(page, failing)).toMatchObject({outcome:'failed', certainty:'uncertain'});

    // The person's press replaces the send that the call waits for.
    const replaced = await start(page, 'save', {id:'c'});
    await next();
    await click('Save');
    expect(await answer(page, replaced)).toEqual({...ended, outcome:'superseded', certainty:'uncertain',
      message:'Something else on the page replaced the request `keep`. ' + uncertain});
    await reply(await next());
  }, manifest(savingFaces)), 60000);

test('the page answers its calls when it closes', () =>
  exerciseSource(saving, both, async page => {
    await standIn(page);
    const next = await hold(page);
    await page.goto('https://app.test/');
    const open = await start(page, 'save', {id:'d'});
    await next();
    const held = await start(page, 'note', {text:'held'});
    // The browser can show the page again from its back/forward cache, so its calls go on.
    await page.evaluate(() => dispatchEvent(new PageTransitionEvent('pagehide', {persisted:true})));
    expect(await page.evaluate(() => agent.list().length)).toBe(2);
    await page.evaluate(calls => {
      for (const call of calls) agent.answer(call).then(answer => { sessionStorage[call] = JSON.stringify(answer); });
    }, [open, held]);
    await page.reload();
    const [first, second] = await page.evaluate(calls => calls.map(call => JSON.parse(sessionStorage[call] ?? null)), [open, held]);
    expect(first).toMatchObject({outcome:'interrupted', certainty:'uncertain'});
    expect(second).toEqual(refused('unavailable', 'The page has closed'));

    await page.evaluate(() => document.body.dispatchEvent(new Event('exact-retire')));
    expect(await page.evaluate(() => agent.list())).toEqual([]);
  }, manifest(savingFaces)), 60000);

const queued = `source keep(id: string) -> number:
  url "https://notes.example/keep"
  method "POST"
  body json

component App:
  mutation saved as shape number queue
  tool save writes "Save two notes." = save
    returns match saved { case some(v) => v, case none => 0 }
  action save(id: string):
    send saved = keep(id)
    send saved = keep(\`\${id}2\`)
  view:
    column:
      button "Save" press=save("pressed")
      text \`Saved: \${match saved { case some(v) => v, case none => 0 }}\` width=(match saved { case some(v) => v, case none => 20 })
`;

// Its panes stay while the reader moves, so a turn that recovers from a refused reply sends nothing.
const covered = `routes nav:
  home "/" render=build
  about "/about" render=build

type Reply = { ok: bool, size: number }

source keep(id: string) -> Reply:
  url "https://notes.example/keep"
  method "POST"
  body json
source check(id: string) -> Reply:
  url "https://notes.example/check/{id}"

component App:
  state trips = 0
  mutation saved as shape Reply
  resource checked = check("a") when failed(saved) as shape Reply
  tool addTrip writes additive closed "Add a trip." = addTrip
    returns \`\${trips} trips\`
  action addTrip(id: string):
    trips = trips + 1
    send saved = keep(id)
  action count:
    trips = trips + 1
  action follow(url: string):
    nav = push(nav, url)
  view:
    column navigationKey=\`\${top(nav).id}\` navigationBack="back" navigate=follow:
      button "Save" press=addTrip("pressed")
      button "Count" press=count
      text \`Trips: \${trips}\`
      a href=path("home") "Home"
      a href=path("about") "About"
      text (failed(saved) ? "Failed" : "Fine") width=(match saved { case some(v) => v.size, case none => 90 })
      for tab in nav.tabs key=tab.name:
        for visit in tab.stack key=visit.id:
          column navigationKey=\`\${visit.id}\`:
            text \`This is \${visit.name}\`
`;

test('a page with a tool recovers from a refused reply as a page without one', async () => {
  const recovers = async face => {
    const seen = [];
    await exerciseSource(covered, both, async (page, {click, show}) => {
      const sent = [];
      await standIn(page);
      const next = await hold(page);
      await page.goto('https://app.test/');
      page.on('request', request => sent.push(new URL(request.url()).pathname));
      await click('Save');
      await (await next()).fulfill({json:{ok:true, size:-1}, headers:{'Access-Control-Allow-Origin':'*'}});
      await show('Failed');
      // Any request of the recovery has started when a later one has.
      await page.evaluate(() => fetch('https://app.test/index.html'));
      seen.push([...sent]);
    }, manifest({addTrip:{title:'Add Trip', ...face}}));
    return seen;
  };
  const without = await recovers({doors:['apple']});
  expect(without).toEqual([['/keep', '/index.html'], ['/keep', '/index.html']]);
  expect(await recovers({})).toEqual(without);
}, 60000);

test('a call waits for each of the sends that it queued', () =>
  exerciseSource(queued, both, async page => {
    await standIn(page);
    const next = await hold(page);
    await page.goto('https://app.test/');
    const saved = await start(page, 'save', {id:'a'});
    for (const [body, json] of [['{"id":"a"}', 30], ['{"id":"a2"}', 40]]) {
      const route = await next();
      expect(route.request().postData()).toBe(body);
      await route.fulfill({json, headers:{'Access-Control-Allow-Origin':'*'}});
    }
    expect(await answer(page, saved)).toEqual(ok(40));
  }, manifest({save:{title:'Save'}})), 60000);

const cities = `source zone() -> string:
  url "https://notes.example/zone"

component App:
  state city = "Oslo"
  state stored = 0
  resource place = locate(city) as shape string
  resource hour = zone() as shape string
  mutation kept as shape string queue then landed
  tool visit reads "Show a city." = visit
    returns place
  tool keep writes "Keep two cities." = keep
    returns stored
  action visit(name: string):
    city = name
  action keep(name: string):
    send kept = store(name)
    send kept = store(\`\${name}2\`)
  action landed:
    stored = stored + 1
  view:
    column:
      text \`At \${place}\`
      text \`Hour \${hour}\`
      button "Rome" press=visit("Rome")
`;
const served = `export async function locate(name: string): Promise<string> { return name; }
export async function store(name: string): Promise<string> { return name; }
`;
// The published module, whose calls the test answers.
const heldModule = `const reply = name => new Promise(done => asked.push([name, done]));
export {reply as locate, reply as store};`;

test('a call waits for the reads and sends that app.ts serves', () =>
  exerciseSource(cities, both, async (page, {show, click}) => {
    await standIn(page);
    await page.addInitScript(() => {
      globalThis.asked = [];
      // Call a tool as soon as the browser has it.
      const {registerTool} = document.modelContext;
      document.modelContext.registerTool = (tool, options) => {
        if (tool.name === 'keep') globalThis.eager = tool.execute({name:'early'}, {});
        return registerTool(tool, options);
      };
    });
    await page.route('https://app.test/**/*.mjs', route => route.fulfill({contentType:'text/javascript', body:heldModule}));
    const next = await hold(page);
    const settle = async (name, value) => {
      await page.waitForFunction(name => asked.some(row => row[0] === name), name);
      await page.evaluate(([name, value]) => asked.splice(asked.findIndex(row => row[0] === name), 1)[0][1](value), [name, value]);
    };
    await page.goto('https://app.test/');
    // The page has started its own reads before it offers a tool, so they are no part of the call.
    await settle('early', '');
    await settle('early2', '');
    expect(await page.evaluate(() => eager)).toEqual(ok(2));
    await (await next()).fulfill({json:'noon', headers:{'Access-Control-Allow-Origin':'*'}});
    await show('Hour noon');
    await settle('Oslo', 'Oslo, Norway');
    await show('At Oslo, Norway');

    const visit = await start(page, 'visit', {name:'Lima'});
    await settle('Lima', 'Lima, Peru');
    expect(await answer(page, visit)).toEqual(ok('Lima, Peru'));
    const replaced = await start(page, 'visit', {name:'Cairo'});
    await page.waitForFunction(() => asked.some(row => row[0] === 'Cairo'));
    await click('Rome');
    expect(await answer(page, replaced)).toEqual({...ended, outcome:'superseded',
      message:'Something else on the page replaced the request `locate`.'});
    const failing = await start(page, 'keep', {name:'x'});
    await settle('x', '');
    await settle('x2', '');
    expect(await answer(page, failing)).toEqual(ok(4));
  }, manifest({visit:{title:'Visit'}, keep:{title:'Keep'}}), {'app.ts':served}), 60000);

const panel = `component App:
  state open = true
  state log = ""
  tool note writes "Add a note." = note
    returns log
    available when log != "blocked;"
  action note(text: string):
    log = \`\${log}\${text};\`
  action close:
    open = false
  action entered:
    log = \`\${log}in;\`
  action left:
    log = \`\${log}out;\`
  view:
    column:
      text \`Log: \${log}\`
      button "Close" press=close
      if open:
        input aria-label="Name" focus=entered blur=left
`;

test('a call that arrives while the page is being patched runs once, in its own turn', () =>
  exerciseSource(panel, both, async (page, {show, edit}) => {
    await standIn(page);
    await page.goto('https://app.test/');
    await edit('Name').focus();
    await show('Log: in;');
    // The patch takes the focused field away, and the browser reports that at once.
    const [during, noted] = await page.evaluate(async () => {
      let started, during;
      addEventListener('blur', () => {
        started = [agent.start('note', {text:'a'}), agent.start('note', {text:'b'})];
        during = document.body.textContent.includes('a;');
      }, {capture:true, once:true});
      document.querySelector('button').click();
      return [during, await Promise.all(started.map(call => agent.answer(call)))];
    });
    expect(during).toBe(false);
    const text = await page.getByText(/^Log/).textContent();
    expect(noted.map(({outcome, value}) => [outcome, value?.match(/[ab]/g).join('')])).toEqual([['ok', 'a'], ['ok', 'ab']]);
    expect([...text.matchAll(/[ab];/g)]).toHaveLength(2);
  }, manifest({note:{title:'Note'}})), 60000);

const ratios = `component App:
  state total = 1
  state people = 1
  tool split writes "Split the total." = share
    returns total / people
  tool share writes "Set the people." = share
    returns people
    fails when people < 0
    available when people > 0
  action share(count: number):
    people = count
  view:
    text \`People: \${people}\`
`;

test('a call whose turn the page refuses says what became of its action', () =>
  exerciseSource(ratios, [[]], async (page, {show, file}) => {
    await standIn(page);
    const undone = {...refused('refused-commit'), message:expect.any(String)};
    await page.goto('https://app.test/');
    expect(await call(page, 'split', {count:0})).toEqual(undone);
    await show('People: 1');
    expect(await call(page, 'split', {count:2})).toEqual(ok(0.5));

    // No checked clause throws, so make each one throw in turn.
    const html = readFileSync(new URL(file), 'utf8');
    for (const [clause, answered, people] of [
      ['available', {...undone, message:'no answer'}, 'People: 1'],
      ['returns', {...ended, outcome:'failed', certainty:'uncertain', reason:'refused-commit', message:'no answer. ' + uncertain}, 'People: 3'],
      ['fails', {...ended, outcome:'failed', certainty:'uncertain', reason:'refused-commit', message:'no answer. ' + uncertain}, 'People: 3'],
    ]) {
      const at = html.lastIndexOf(clause + ':()=>');
      expect(at).toBeGreaterThan(0);
      const body = html.slice(0, at) + clause + ":()=>{throw Error('no answer')},_:()=>" + html.slice(at + clause.length + 5);
      await page.route('https://app.test/', route => route.fulfill({contentType:'text/html', body}));
      await page.goto('https://app.test/');
      expect(await call(page, 'share', {count:3})).toEqual(answered);
      await show(people);
    }
  }, manifest({split:{title:'Split'}, share:{title:'Share'}})), 60000);

const trips = `routes nav:
  home "/" render=build
  about "/about" render=build

type Reply = { ok: bool }

source keep(id: string) -> Reply:
  url "https://notes.example/keep"
  method "POST"
  body json

component App:
  state trips = 0
  mutation saved as shape Reply then landed
  tool addTrip writes additive closed "Add a trip." = addTrip
    returns \`\${trips} trips\`
  action addTrip(id: string):
    send saved = keep(id)
  action landed:
    trips = trips + 1
  action follow(url: string):
    nav = push(nav, url)
  view:
    column navigationKey=\`\${top(nav).id}\` navigationBack="back" navigate=follow:
      text \`Trips: \${trips}\`
      a href=path("home") "Home"
      a href=path("about") "About"
      match top(nav).name:
        case "about":
          text "About this app"
        _:
          text "Welcome"
`;

test('the tools of an app with routes stay while the reader moves between them', () =>
  exerciseSource(trips, both, async (page, {show, file}) => {
    await standIn(page);
    const next = await hold(page);
    await page.route('https://app.test/about', route => route.fulfill({path:fileURLToPath(new URL('about/index.html', file))}));
    const add = async () => {
      const started = await start(page, 'addTrip', {id:'a'});
      await reply(await next());
      return answer(page, started);
    };
    await page.goto('https://app.test/');
    expect(await add()).toEqual(ok('1 trips'));
    await page.getByRole('link', {name:'About'}).click();
    await show('About this app');
    expect(await page.evaluate(() => agent.list().map(tool => tool.name))).toEqual(['addTrip']);
    expect(await add()).toEqual(ok('2 trips'));
    await show('Trips: 2');
    await page.goBack();
    await show('Welcome');
    expect(await add()).toEqual(ok('3 trips'));
  }, manifest({addTrip:{title:'Add Trip'}})), 60000);

test('a call that waits ten seconds for its work times out', () =>
  exerciseSource(saving, [[]], async page => {
    await standIn(page);
    await page.clock.install();
    const next = await hold(page);
    await page.goto('https://app.test/');
    const slow = await start(page, 'save', {id:'a'});
    await next();
    await page.clock.runFor(10000);
    expect(await answer(page, slow)).toMatchObject({outcome:'timeout', certainty:'uncertain'});
    expect(await call(page, 'note', {text:'after'})).toEqual(ok('save;after;'));
  }, manifest(savingFaces)), 60000);

test('a browser without WebMCP and an app without a web face stay silent', async () => {
  const quiet = async page => {
    const logged = [];
    page.on('console', message => logged.push(message.text()));
    await page.goto('https://app.test/');
    await page.getByText('Items: 0', {exact:true}).waitFor();
    expect(logged).toEqual([]);
  };
  const published = file => readFileSync(new URL(file), 'utf8');
  await exerciseSource(shopping, [[]], async (page, {file}) => {
    await quiet(page);
    expect(published(file)).toContain('registerTool');
  }, manifest(shoppingFaces));
  const apple = Object.entries(shoppingFaces).map(([name, face]) => [name, {...face, doors:['apple']}]);
  await exerciseSource(shopping, [[]], async (page, {file}) => {
    await quiet(page);
    expect(published(file)).not.toContain('<script');
  }, manifest(Object.fromEntries(apple)));
}, 60000);

const deleting = `component App:
  state items: string[] = ["Milk", "Eggs"]
  state deleted = 0
  tool remove destroys "Remove an item for good." = remove
    returns deleted
    available when items.length > 0
  tool count reads "Count the items." = count
    returns items.length
  action remove(name: string):
    items = items.filter(i => i != name)
    deleted = deleted + 1
  action count
  view:
    column:
      button "Clear" press=remove("Eggs")
      text \`Deleted: \${deleted}\`
      for i in items key=i:
        text i
`;
const deletingFaces = {
  remove: {title:'Remove Item', doors:['web'], parameters:{name:{title:'Name'}},
    confirm:{message:'Remove this item for good?', cancel:'Keep it'}},
  count: {title:'Count'},
};
const question = page => page.getByRole('alertdialog', {name:'Remove Item'});
const declined = refused('declined', 'The person did not approve it');
const open = async (page, input = {name:'Milk'}) => {
  const started = await start(page, 'remove', input);
  await question(page).waitFor();
  return started;
};
const press = (page, name) => question(page).getByRole('button', {name, exact:true}).click();
const untouched = async page => {
  expect(await question(page).count()).toBe(0);
  await page.getByText('Deleted: 0', {exact:true}).waitFor();
  await page.getByText('Milk', {exact:true}).waitFor();
};

/** Each way in which the person refuses. */
async function declines(page) {
  await standIn(page);
  await page.goto('https://app.test/');
  for (const refuse of [() => press(page, 'Keep it'), () => page.keyboard.press('Escape'), () => page.keyboard.press('Enter')]) {
    const started = await open(page);
    await refuse();
    expect(await answer(page, started)).toEqual(declined);
    await untouched(page);
  }
}

/** Each way in which the page cannot ask. */
async function unasked(page) {
  await standIn(page);
  await page.goto('https://app.test/');
  const silent = refused('person-required', 'The page could not ask the person');
  // A browser's own answer is no approval.
  for (const request of ['async () => true', "async () => { throw Error('no') }"]) {
    expect(await page.evaluate(request => agent.answer(
      agent.start('remove', {name:'Milk'}, {requestUserInteraction: (0, eval)(request)})), request)).toEqual(silent);
    await untouched(page);
  }
  await page.evaluate(() => { delete HTMLDialogElement.prototype.showModal; });
  expect(await call(page, 'remove', {name:'Milk'})).toEqual(silent);
  await untouched(page);
}

test('a tool that destroys runs once the person approves it', () =>
  exerciseSource(deleting, both, async (page, {show}) => {
    await declines(page);
    const [tool] = await page.evaluate(() => agent.list());
    expect(tool.annotations).toMatchObject({readOnlyHint:false, destructiveHint:true, consequentialHint:true});
    expect(tool.confirm).toBeUndefined();

    // A call that cannot run asks nothing.
    expect(await call(page, 'remove', {})).toEqual(refused('arguments', '`name` is missing'));

    // The person sees the arguments that run, whatever the caller does to its object, and a later call waits.
    await page.evaluate(() => { globalThis.sent = {name:'Milk'}; globalThis.asked = agent.start('remove', sent); });
    await question(page).waitFor();
    expect(await question(page).getByText('Name: Milk', {exact:true}).count()).toBe(1);
    const description = await question(page).evaluate(node => document.getElementById(node.getAttribute('aria-describedby')).textContent);
    expect(description).toContain('Remove this item for good?');
    await page.evaluate(() => { sent.name = 'Eggs'; });
    const later = await start(page, 'count');
    await show('Deleted: 0');
    await question(page).getByRole('button', {name:'Remove Item'}).evaluate(node => { node.click(); node.click(); });
    expect(await answer(page, await page.evaluate(() => asked))).toEqual(ok(1));
    expect(await answer(page, later)).toEqual(ok(1));
    await show('Deleted: 1');
    await show('Eggs');
    expect(await question(page).count()).toBe(0);
  }, manifest(deletingFaces)), 60000);

test('a call that asks the person ends with its caller and with the page', () =>
  exerciseSource(deleting, both, async page => {
    await standIn(page);
    await page.goto('https://app.test/');
    const cancelled = await open(page);
    await cancel(page, cancelled);
    expect(await answer(page, cancelled)).toEqual(refused('cancelled', 'The caller cancelled it before it ran'));
    await untouched(page);
    const left = await open(page);
    await page.evaluate(() => document.body.dispatchEvent(new Event('exact-retire')));
    expect(await answer(page, left)).toEqual(refused('unavailable', 'The page has closed'));
    await untouched(page);
  }, manifest(deletingFaces)), 60000);

test('the page asks inside the interaction that the browser grants, and never runs unasked', () =>
  exerciseSource(deleting, [[]], async (page, {show}) => {
    await unasked(page);
    await page.reload();
    const granted = await page.evaluate(() => {
      globalThis.interactions = [];
      return agent.start('remove', {name:'Milk'}, {async requestUserInteraction(ask) {
        interactions.push('began');
        await ask();
        interactions.push('ended');
      }});
    });
    await question(page).waitFor();
    expect(await page.evaluate(() => interactions)).toEqual(['began']);
    await press(page, 'Remove Item');
    expect(await answer(page, granted)).toEqual(ok(1));
    expect(await page.evaluate(() => interactions)).toEqual(['began', 'ended']);
    await show('Deleted: 1');
  }, manifest(deletingFaces)), 60000);

/** Serve the published page with `from` replaced, and expect the check to refuse it. */
const seeded = (name, source, faces, from, to, check) => test('seeded: ' + name, () =>
  exerciseSource(source, [[]], async (page, {file}) => {
    const html = readFileSync(new URL(file), 'utf8');
    expect(html.split(from)).toHaveLength(2);
    await page.route('https://app.test/', route =>
      route.fulfill({contentType:'text/html', body:html.replace(from, () => to)}));
    await expect(check(page)).rejects.toThrow('expect(received)');
  }, manifest(faces)), 60000);

seeded('a tool registered without its schema', shopping, shoppingFaces,
  '...described, execute', '...described, inputSchema: undefined, execute', describes);
seeded('a cancelled call that runs all the same', saving, savingFaces,
  "waiting.splice(at, 1);answer(call, 'refused', 'none', 'cancelled', null, 'The caller cancelled it before it ran');",
  '', cancels);
seeded('a tool that deletes when the person refuses', deleting, deletingFaces,
  'keep.onclick = dialog.onclose = decline;', 'keep.onclick = dialog.onclose = () => decide();', declines);
seeded('a tool that deletes when the page cannot ask', deleting, deletingFaces,
  '.then(unasked, unasked)', '.then(() => decide(), () => decide())', unasked);
