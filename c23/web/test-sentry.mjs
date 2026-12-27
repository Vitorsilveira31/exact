import assert from 'node:assert/strict';

export function mockReports() {
  const entries=[];
  return {
    entries,
    url:'http://127.0.0.1:48761/api/1/envelope/?sentry_key=public&sentry_version=7',
    async request(route) {
      const req=route.request();
      const [header,item,body]=req.postData().trim().split('\n').map(JSON.parse);
      entries.push({header,item,body,headers:req.headers(),method:req.method()});
      return route.fulfill({status:entries.length===5?503:200,headers:{'access-control-allow-origin':'*'},body:'{}'});
    },
  };
}
export async function tryReports(page,id,mock,capture) {
  const wait=n=>page.waitForTimeout(n);
  for (let i=0;!mock.entries.length && i<80;i++) await wait(50);
  const first=mock.entries[0].body;
  assert.equal(first.transaction,'Checkout');
  assert.equal(first.type,'transaction');
  const times=first.measurements;
  assert(times.time_to_initial_display.value>0);
  assert(times.time_to_full_display.value>=times.time_to_initial_display.value);
  await id('send').click();
  await id('event-id').waitFor();
  const event=await id('event-id').innerText();
  const error=mock.entries[1].body;
  assert.equal(error.event_id,event);
  assert.equal(error.exception.values[0].type,'CheckoutError');
  assert(await id('feedback').isDisabled());
  await id('note').fill('  Synthetic test  ');
  await id('feedback').click();
  await id('feedback-sent').waitFor();
  const feedback=mock.entries[2].body;
  assert.equal(feedback.contexts.feedback.associated_event_id,event);
  assert.equal(feedback.contexts.feedback.message,'Synthetic test');
  assert.notEqual(feedback.event_id,event);
  await capture();
  await id('message').click();
  await id('note').waitFor();
  assert.equal(mock.entries[3].body.message,'Checkout opened');
  await id('send').click();
  await page.getByText('No event ID. Check the reporting settings.').waitFor();
  assert.equal(mock.entries.length,5);
  for (const {header,item,body,headers,method} of mock.entries) {
    assert.equal(method,'POST');
    assert.equal(headers['content-type'],'text/plain');
    assert(!(headers.authorization || headers.cookie || headers.referer));
    assert(['transaction','event','feedback'].includes(item.type));
    assert.match(header.event_id,/^[0-9a-f]{32}$/);
    assert.equal(header.event_id,body.event_id);
  }
  assert.equal(new Set(mock.entries.map(e=>e.header.event_id)).size,5);
}
