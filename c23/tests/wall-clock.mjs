import assert from 'node:assert/strict';

// web/tests/clock-browser.test.mjs starts one minute before the spring DST
// change. Keep the browser clock and the session's elapsed clock distinct.
const start=Date.UTC(2026,2,8,6,59);
export const clockOptions={
  context:{locale:'fr-CA',timezoneId:'America/New_York',colorScheme:'dark',viewport:{width:700,height:500}},
  // Two screenshot runs need the same random input. Functional journeys use
  // the real browser generator and check its range and session lifetime.
  beforeCapture:async page=>page.addInitScript(()=>{
    const random=crypto.getRandomValues.bind(crypto);
    crypto.getRandomValues=a=>a instanceof Uint32Array && a.length===1 ? a.fill(4000000001) : random(a);
  })
};
export async function prepareClock(page) {
  await page.clock.install({time:new Date(start)});
  await page.clock.pauseAt(new Date(start+2000));
}
export async function verifyClock(get,page,body) {
  const text=id=>get(id).textContent();
  const value=async id=>Number(await text(id));
  await page.waitForFunction(()=>document.querySelector('[data-testid=width]')?.textContent==='700');
  assert.equal(await text('scheme'),'dark');
  await page.emulateMedia({colorScheme:'light'});
  await page.clock.runFor(32);
  assert.equal(await text('scheme'),'light');
  const epoch=await value('epoch');
  assert.equal(epoch,start+2000);
  assert.equal(await value('also'),epoch);
  assert.equal(await value('offset'),-300);
  assert.equal(await text('history'),'-300 -240');
  assert.equal(await text('locale'),'fr-CA');
  assert.equal(await text('format'),await page.evaluate(()=>Intl.DateTimeFormat().resolvedOptions().locale));
  assert.equal(await text('zone'),'America/New_York');
  assert.equal(await value('week'),7);
  const other=await page.context().browser().newPage({locale:'de-DE'});
  try {
    await other.route('**/*',route=>route.fulfill({body,contentType:'text/html'}));
    await other.goto(page.url());
    await other.waitForFunction(()=>document.querySelector('[data-testid=locale]')?.textContent==='de-DE');
    assert.equal(await other.getByTestId('week').textContent(),'1');
  } finally { await other.close(); }
  assert.equal(await text('resolved'),'fr-CA');
  const seed=await value('seed');
  assert.equal(seed>>>0,seed);
  const click=name=>page.getByRole('button',{name,exact:true}).dispatchEvent('click');
  await page.clock.fastForward(61000);
  assert.equal(await value('offset'),-240);
  assert.equal(await text('history'),'-300 -240');
  await click('Refresh');
  await click('Sample');
  assert.equal(await value('elapsed'),61032);
  assert.equal(await value('epoch'),epoch);
  assert.equal(await value('offset'),-240);
  assert.equal(await value('seed'),seed);
  await page.evaluate(()=>dispatchEvent(new PageTransitionEvent('pagehide')));
  await page.clock.setSystemTime(new Date(Date.UTC(2026,11,1)));
  await page.emulateMedia({colorScheme:'dark'});
  await page.evaluate(()=>dispatchEvent(new Event('focus')));
  await page.clock.fastForward(120000);
  assert.equal(await value('epoch'),epoch);
  assert.equal(await value('offset'),-240);
  assert.equal(await text('scheme'),'light');
}
export async function wallClock(check) {
  await check('fixtures/wall-clock',verifyClock,'web/tests',prepareClock,null,null,clockOptions);
}
