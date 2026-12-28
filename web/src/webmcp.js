// The app's `tool` lines as WebMCP tools (https://webmachinelearning.github.io/webmcp/).
// A call runs its action in a turn, as a press does, and ends when the work it started has
// settled. The next call then takes its turn. `execute` answers every outcome and never rejects.
if (document.modelContext?.registerTool) {
  const waiting = [], registered = new AbortController();
  const uncertain = 'It may have taken effect. Read before calling again.';
  // `settle` answers for the call in the turn that is running, once that turn has a verdict.
  let running = null, settle = null, $skipped;
  /*development{*/r.toolCalls = [];/*}else{*//*}development*/
  const answer = (call, outcome, certainty, reason = '', value = null, message = '') => {
    clearTimeout(call.timer);
    const {skipped} = call, result = {outcome, certainty, reason, stale: false, skipped, value, message};
    /*development{*/r.toolCalls = [...r.toolCalls.slice(-19), {tool: call.tool.name, cancelled: call.cancelled, ...result}];/*}else{*//*}development*/
    call.resolve(result);
  };
  const end = (...result) => {
    const call = running;
    running = null;
    answer(call, ...result);
    queueMicrotask(next);
  };
  const refuse = (reason, message) => end('refused', 'none', reason, null, message);
  // `returns` and `fails` read the page's caches, which belong to a turn.
  const finish = call => turn(() => {
    if (running !== call) return;
    const {returns, fails} = call.tool;
    let value = null, failed = false;
    settle = verdict => verdict !== 'Accepted'
      ? end('failed', 'uncertain', 'refused-commit', null, turn.error.message + '. ' + uncertain)
      : failed ? end('failed', 'uncertain', '', value, uncertain) : end('ok', 'applied', '', value);
    if (returns) value = returns() ?? null;
    if (fails) failed = fails();
  });
  // The arguments in the action's order. `required` lists every parameter in that order.
  const check = ({properties, required}, input) => {
    if (!input || typeof input !== 'object' || Array.isArray(input)) throw Error('The arguments must be an object');
    const extra = Object.keys(input).find(name => !required.includes(name));
    if (extra !== undefined) throw Error('There is no parameter `' + extra + '`');
    return required.map(name => {
      const value = input[name], {type, enum: members} = properties[name];
      if (!Object.hasOwn(input, name)) throw Error('`' + name + '` is missing');
      if (members ? !members.includes(value) : type === 'integer' ? !Number.isInteger(value)
        : type === 'number' ? !Number.isFinite(value) : typeof value !== type)
        throw Error('`' + name + '` must be ' + (members ? 'one of ' + members.join(', ') : 'of type ' + type));
      return value;
    });
  };
  /*confirms{*/
  // Ask the person before a tool that destroys. Only a press on the button that names the tool
  // lets the call go on. `decide` with a refusal ends the call, and without one runs it.
  const ask = call => {
    const {title, confirm, inputSchema: {properties, required}} = call.tool;
    let dialog, asked;
    const decide = call.decide = (...refusal) => {
      if (!call.decide) return;
      call.decide = null;
      if (dialog) {
        // Closing gives the focus back.
        if (dialog.open) dialog.close();
        dialog.parentElement.remove();
      }
      asked?.();
      if (refusal.length) return refuse(...refusal);
      running = null;
      waiting.unshift(call);
      next();
    };
    const decline = () => decide('declined', 'The person did not approve it');
    const show = () => new Promise(resolve => {
      if (!call.decide) return resolve();
      asked = resolve;
      const add = (parent, tag, text = '') => {
        const node = parent.appendChild(document.createElement(tag));
        node.textContent = text;
        return node;
      };
      // A patch removes what it does not know from the body, so the dialog stands beside it.
      const host = add(document.documentElement, 'div');
      host.style.font = getComputedStyle(r).font;
      dialog = add(host, 'dialog');
      dialog.setAttribute('role', 'alertdialog');
      dialog.setAttribute('aria-label', title);
      dialog.setAttribute('aria-describedby', 'exact-confirm');
      const said = add(dialog, 'div');
      said.id = 'exact-confirm';
      said.style.overflowWrap = 'anywhere';
      add(said, 'div', confirm.message);
      required.forEach((name, i) => add(said, 'div', (properties[name].title ?? name) + ': ' + call.args[i]));
      const keep = add(dialog, 'button', confirm.cancel ?? 'Cancel');
      keep.autofocus = true;
      keep.onclick = dialog.onclose = decline;
      add(dialog, 'button', title).onclick = () => decide();
      dialog.showModal();
    });
    const unasked = () => decide('person-required', 'The page could not ask the person');
    // The dialog moves the focus, which can start a turn, so it waits for this one to end.
    // What the browser answers is no approval.
    (async () => {
      await null;
      await (call.client?.requestUserInteraction ? call.client.requestUserInteraction(show) : show());
    })().then(unasked, unasked);
  };
  /*}else{*//*}confirms*/
  /*work{*/
  // What the page waits for, each with the row or send that names its source: the reads and sends
  // that are out, and the replies whose action is due. A read that `app.ts` serves is known by its
  // number.
  const open = () => new Map([
    /*reads{*/...resources.filter(row => row.pending || row.pendingMore)
      .map(row => [row.appEsm ? row.seq : row.active, row]),/*}else{*//*}reads*/
    /*writes{*/...mutations.flatMap(m => [...[...m.active, ...(m.waiting ?? [])].map(sent => [sent, sent]),
      [Number.isFinite(m.due) && m, m]]),/*}else{*//*}writes*/
  ].filter(([item]) => item));
  const named = ({source}) => /*writes{*/Array.isArray(source) ? source[1] : sourceNames[source] ?? /*}else{*//*}writes*/source;
  // Whether an item left the page without an answer.
  const dropped = (item, {appEsm}) => /*reads{*/appEsm ? !resources.some(row => row.seq === item) : /*}else{*//*}reads*/item.controller?.signal.aborted;
  let before = open();
  const follow = () => {
    const call = running, now = open(), added = [...now].filter(([item]) => !before.has(item));
    before = now;
    if (!call?.work) return;
    let settled = false, lost;
    for (const [item, from] of call.work) if (!now.has(item)) {
      call.work.delete(item);
      if (dropped(item, from)) lost = from;
      else settled = true;
    }
    // The turn that settles some of the call's work can replace the rest. That is the call's own.
    if (settled) for (const [item, from] of added) call.work.set(item, from);
    else if (lost) {
      const sent = lost.mutation !== undefined;
      return end('superseded', sent ? 'uncertain' : 'applied', '', null,
        'Something else on the page replaced the request `' + named(lost) + '`.' + (sent ? ' ' + uncertain : ''));
    }
    if (!call.work.size) {
      call.work = null;
      queueMicrotask(() => finish(call));
    }
  };
  /*}else{*//*}work*/
  // Each turn of the page ends with this call (`webmcp.rs`).
  turn.settled = verdict => {
    const own = settle;
    settle = null;
    own?.(verdict);
    /*work{*/follow();
    // A refused reply can be marked failed without a turn.
    if (verdict !== 'Accepted') queueMicrotask(follow);/*}else{*//*}work*/
  };
  // A turn can put its body off, so the body takes the call.
  const next = () => {
    if (!running && waiting.length) turn((...mode) => {
      if (running || !waiting.length) return;
      const call = running = waiting.shift(), {tool} = call;
      let refusal/*confirms{*/, asking = false/*}else{*//*}confirms*/;
      settle = verdict => {
        // A refused turn has put back everything it changed.
        if (verdict !== 'Accepted') refuse('refused-commit', turn.error.message);
        else if (refusal) refuse(...refusal);
        /*confirms{*/else if (asking) ask(call);/*}else{*//*}confirms*/
        /*work{*/else {
          call.work = new Map([...open()].filter(([item]) => !before.has(item)));
          call.timer = setTimeout(() => end('timeout', 'uncertain', '', null, uncertain), 10000);
        }/*}else{*/else queueMicrotask(() => finish(call));/*}work*/
      };
      if (tool.available && !tool.available()) {
        refusal = ['unavailable', 'The tool is not available now'];
        return;
      }
      let args;
      try {
        args = check(tool.inputSchema, call.input);
      } catch (error) {
        refusal = ['arguments', error.message];
        return;
      }
      /*confirms{*/
      // An approved call comes back with the arguments that the person saw.
      if (tool.confirm && !call.args) {
        call.args = args;
        call.input = Object.fromEntries(tool.inputSchema.required.map((name, i) => [name, args[i]]));
        asking = true;
        return;
      }
      /*}else{*//*}confirms*/
      $skipped = call.skipped;
      tool.run(...args)(...mode);
    });
  };
  const closed = call => answer(call, 'refused', 'none', 'unavailable', null, 'The page has closed');
  const execute = (tool, input, signal/*confirms{*/, client/*}else{*//*}confirms*/) => new Promise(resolve => {
    const call = {tool, input: input ?? {}, resolve, skipped: [], cancelled: false/*confirms{*/, client/*}else{*//*}confirms*/};
    if (registered.signal.aborted) return closed(call);
    const cancel = () => {
      call.cancelled = true;
      const at = waiting.indexOf(call);
      /*confirms{*/if (call.decide) return call.decide('cancelled', 'The caller cancelled it before it ran');/*}else{*//*}confirms*/
      if (at < 0) return;
      waiting.splice(at, 1);
      answer(call, 'refused', 'none', 'cancelled', null, 'The caller cancelled it before it ran');
    };
    waiting.push(call);
    if (signal?.aborted) return cancel();
    signal?.addEventListener('abort', cancel, {once: true});
    next();
  });
  const retire = event => {
    // The browser can show the page again from its back/forward cache.
    if (event.persisted) return;
    registered.abort();
    waiting.splice(0).forEach(closed);
    /*confirms{*/running?.decide?.('unavailable', 'The page has closed');/*}else{*//*}confirms*/
    if (running) end('interrupted', 'uncertain', '', null, uncertain);
  };
  r.addEventListener('exact-retire', retire, {signal: registered.signal});
  addEventListener('pagehide', retire, {signal: registered.signal});
  for (const tool of [/*tools*/]) {
    const {run, returns, fails, available, /*confirms{*/confirm, /*}else{*//*}confirms*/...described} = tool;
    // Without `exposedTo`, no frame of another origin sees the tool.
    (async () => document.modelContext.registerTool({
      ...described, execute: (input, options) => execute(tool, input, options?.signal/*confirms{*/, options/*}else{*//*}confirms*/),
    }, {signal: registered.signal}))().catch(error => {
      // The permissions policy keeps tools out of a page inside another origin's frame.
      if (!registered.signal.aborted && error?.name !== 'NotAllowedError')
        console.error('exact: the browser did not take the tool ' + tool.name + '.', error);
    });
  }
}
