import assert from 'node:assert/strict';

const origin = 'http://127.0.0.1:48761';
const uuid = /^[0-9a-f]{12}4[0-9a-f]{3}[89ab][0-9a-f]{15}$/;

export async function mockReports(page, variant, reportIds) {
  const reference = variant === 'reference';
  if (reference) {
    await page.addInitScript(() => {
      const draw = crypto.randomUUID.bind(crypto);
      window.reportInputs = [];
      crypto.randomUUID = () => {
        const value = draw();
        window.reportInputs.push(value);
        return value;
      };
    });
  } else if (reportIds) {
    await page.addInitScript(ids => {
      crypto.randomUUID = () => ids.shift();
    }, reportIds);
  }
  const entries = [];
  const arrived = Array.from({length:5}, () => Promise.withResolvers());
  return {
    entries, reference, reportIds,
    matches(url) {
      return url.origin === origin && url.pathname === '/api/1/envelope/' &&
        url.searchParams.get('sentry_key') === 'public' && url.searchParams.get('sentry_version') === '7';
    },
    async request(route) {
      const req = route.request();
      const [header,item,body] = req.postData().trim().split('\n').map(JSON.parse);
      // The Web SDK also flushes auxiliary spans, logs and counters.
      const extra = reference && (item.type === 'span' && header.trace?.transaction !== 'Checkout' ||
        item.type === 'log' || item.type === 'trace_metric');
      const index = entries.length;
      if (!extra) entries.push({header,item,body,headers:req.headers(),method:req.method()});
      await route.fulfill({status:!extra && index === 4 ? 503 : 200, body:'{}'});
      if (!extra) arrived[index]?.resolve(body);
    },
    async received(index) {
      let timer;
      try {
        return await Promise.race([arrived[index].promise, new Promise((_, reject) => {
          timer = setTimeout(() => reject(Error('Missing Sentry envelope ' + index)), 10000);
        })]);
      } finally { clearTimeout(timer); }
    },
  };
}

function checkDisplay({header,item,body}, reference) {
  let times;
  if (reference) {
    assert.equal(item.type, 'span');
    assert.equal(header.trace.transaction, 'Checkout');
    const root = body.items.find(span => span.is_segment && span.name === 'Checkout');
    assert.equal(root.trace_id,header.trace.trace_id);
    times = root.attributes;
    for (const stage of ['initial','full']) {
      const child = body.items.find(s => s.attributes['sentry.op'].value === 'ui.load.' + stage + '_display');
      assert.equal(child.parent_span_id, root.span_id);
      assert.equal(times['time_to_' + stage + '_display.unit'].value, 'millisecond');
    }
  } else {
    assert.equal(item.type, 'transaction');
    assert.equal(body.transaction, 'Checkout');
    assert.equal(body.type, 'transaction');
    times = body.measurements;
    assert.equal(times.time_to_initial_display.unit, 'millisecond');
    assert.equal(times.time_to_full_display.unit, 'millisecond');
  }
  assert(times.time_to_initial_display.value > 0);
  assert(times.time_to_full_display.value >= times.time_to_initial_display.value);
}

function checkError(error) {
  const exception = error.exception.values[0];
  assert.equal(exception.type, 'CheckoutError');
  assert.equal(exception.value, 'The coupon has expired.');
  assert.equal(exception.mechanism.handled, true);
  assert.equal(error.contexts.error.code,42);
  assert.equal(error.user.id,'demo-customer');
  assert.equal(error.breadcrumbs.at(-1).category,'ui.action');
  assert.deepEqual(error.fingerprint,['{{ default }}','coupon-expired']);
  assert.deepEqual(error.contexts.coupon,{reason:'expired',applied:false,attempt:1});
}

export async function tryReports(page,id,mock,capture) {
  await mock.received(0);
  checkDisplay(mock.entries[0],mock.reference);
  await id('send').click();
  await id('event-id').waitFor();
  const event=await id('event-id').innerText();
  const error=await mock.received(1);
  assert.equal(error.event_id,event);
  checkError(error);
  assert(await id('feedback').isDisabled());
  assert.equal(await id('feedback').evaluate(button => getComputedStyle(button).opacity),'1');
  await id('note').fill('  Synthetic test  ');
  await id('feedback').click();
  await id('feedback-sent').waitFor();
  const feedback=await mock.received(2);
  assert.equal(feedback.contexts.feedback.associated_event_id,event);
  assert.equal(feedback.contexts.feedback.message,'Synthetic test');
  assert.equal(feedback.contexts.feedback.source,'custom');
  assert.notEqual(feedback.event_id,event);
  await capture();
  await id('message').click();
  await id('note').waitFor();
  const message=await mock.received(3);
  assert.equal(message.message,'Checkout opened');
  assert.equal(message.user,undefined);
  assert.equal(await id('event-id').innerText(),message.event_id);

  // A local receipt survives a 503. Standalone runs also exercise browsers
  // that only have getRandomValues.
  if (!mock.reportIds) await page.evaluate(() => { crypto.randomUUID=undefined; });
  const rejected=page.waitForResponse(r => mock.matches(new URL(r.url())) && r.status()===503);
  await id('send').click();
  await rejected;
  const last=await mock.received(4);
  checkError(last);
  await page.getByText(last.event_id,{exact:true}).waitFor();
  assert.equal(await id('event-id').innerText(),last.event_id);
  await capture();
  assert.equal(mock.entries.length,5);
  const ids=[];
  for (const {header,item,body,headers,method} of mock.entries) {
    assert.equal(method,'POST');
    assert.match(headers['content-type'],/^text\/plain(?:;charset=UTF-8)?$/i);
    assert(!(headers.authorization || headers.cookie));
    if (!mock.reference) assert(!headers.referer);
    else if (headers.referer) assert.equal(headers.referer,origin+'/');
    if (item.type==='span' && mock.reference) ids.push(header.trace.trace_id);
    else {
      assert(['transaction','event','feedback'].includes(item.type));
      assert.equal(body.platform,'javascript');
      assert.equal(header.event_id,body.event_id);
      ids.push(body.event_id);
    }
  }
  assert.equal(new Set(ids).size,5);
  for (const id of ids) assert.match(id,uuid);
  if (mock.reference) {
    const draws = await page.evaluate(() => window.reportInputs);
    for (const id of ids) {
      const input = draws.find(draw => draw.replaceAll('-','')===id);
      assert(input,'The SDK must obtain each identifier from the browser');
      mock.reportIds.push(input);
    }
  } else if (mock.reportIds) {
    assert.deepEqual(ids, mock.reportIds.map(value => value.replaceAll('-','')));
  }
  if (!mock.reference) {
    await page.evaluate(() => {
      crypto.randomUUID=undefined;
      crypto.getRandomValues=()=>{ throw Error('Randomness unavailable'); };
    });
    await id('send').click();
    await page.getByText('No event ID. Check the reporting settings.').waitFor();
    assert.equal(mock.entries.length,5);
  }
}
