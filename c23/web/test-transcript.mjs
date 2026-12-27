import assert from 'node:assert/strict';

export async function largeLiveList(page, id, capture, socket) {
  const wait = (name, text) => id(name).filter({ hasText: text }).waitFor();
  const total = n => wait('range', '200 loaded / ' + n + ' total');
  await id('prepare-1000').waitFor();
  await capture();
  await id('prepare-1000').click();
  await id('open').click();
  await total(1000);
  await wait('message-seed-1000', 'Message 1000');
  if (socket) return liveSocket(page, id, wait, total, socket);
  await capture();
  const scroll = async (top, key) => {
    await id('transcript').evaluate((el, up) => { el.scrollTop = up ? 0 : 1e8; }, top);
    await id('message-seed-' + key).waitFor();
    await page.waitForFunction(up => {
      const el = document.querySelector('[data-testid="transcript"]');
      const pin = el.querySelector('[data-testid="message-seed-' + (up ? 801 : 901) + '"]');
      const side = up ? 'top' : 'bottom';
      return pin && el.scrollTop > 0 && Math.abs(el.getBoundingClientRect()[side] -
        pin.getBoundingClientRect()[side]) <= 1;
    }, top);
  };
  await scroll(true, 801);
  await capture();
  await scroll(false, 901);
  await capture();
  await id('latest').click();
  await id('message-seed-1000').waitFor();
  await id('arrive').click();
  await total(1001);
  await wait('unread', '1 unread');
  await wait('message-arrival-1001', 'Arrival 1001');
  await capture();
  await id('read').click();
  await wait('unread', '0 unread');
  await id('offline').click();
  await id('draft').fill('Saved while offline');
  await id('send').click();
  await wait('queued', '1 queued');
  assert.equal(await id('draft').inputValue(), '');
  await page.reload();
  await wait('queued', '1 queued');
  await id('online').click();
  await wait('queued', '0 queued');
  await total(1002);
  await page.getByText('Saved while offline', { exact: true }).waitFor();
  await id('offline').click();
  await id('online').click();
  await total(1002);
}

// The app's own ephemeral loopback fixture exercises cursor recovery,
// duplicate suppression and replay with the original client ID.
async function liveSocket(page, id, wait, total, socket) {
  async function control(action, args = {}) {
    const res = await fetch(socket.url.replace(/^ws:/, 'http:') + '/control', {
      method: 'POST', redirect: 'error', body: JSON.stringify({ action, ...args }),
    });
    assert(res.ok, action + ' ' + await res.text());
  }
  const body = 'Saved before any connection';
  await control('reset');
  await id('draft').fill(body);
  await id('draft').press('Enter');
  await wait('queued', '1 queued');
  await control('expect-sends', { body, count: 0 });
  await control('drop-ack');
  await id('connect').click();
  await wait('socket-status', 'close');
  await control('expect-sends', { body, count: 1 });
  await page.reload();
  await wait('queued', '1 queued');
  await id('connect').click();
  await wait('queued', '0 queued');
  await control('expect-sends', { body, count: 2 });
  await total(1001);
  await control('echo', { body });
  await control('arrive', { id: 'first', body: 'First arrival' });
  await control('arrive', { id: 'first', body: 'First arrival' });
  await total(1002);
  await wait('unread', '1 unread');
  await control('burst', { count: 200 });
  await total(1202);
  await wait('unread', '201 unread');
  await wait('message-burst-200', 'Burst 200');
  await control('gap');
  await total(1205);
  await control('expect-resume', { count: 1203 });
  await wait('message-withheld', 'Withheld from the live socket');
  await id('disconnect').click();
}

export async function messagesStress(page, id, capture, variant) {
  const frame = async () => {
    await page.evaluate(() => new Promise(resolve => requestAnimationFrame(() => requestAnimationFrame(resolve))));
    await capture();
  };
  const stats = text => id('stats').filter({ hasText: text }).waitFor();
  const scroll = async (value, target) => {
    await id('transcript').evaluate((el, y) => { el.scrollTop = y; }, value);
    if (target) await id(target).waitFor();
  };
  await stats('100 logical · 100 supplied records · revision 0/120');
  await id('message-m-000000').waitFor();
  await frame();
  await id('step').click();
  await stats('revision 1/120 · 8 revised records');
  await scroll(1e8, 'message-m-000099');
  assert.match(await id('message-m-000099').innerText(), /Synthetic stream revision 1/);
  await frame();
  await id('history-1000').click();
  await id('message-m-000999').waitFor();
  await id('earlier').click();
  await id('message-m-000800').waitFor();
  await scroll(0);
  await frame();
  await id('later').click();
  await id('message-m-000900').waitFor();
  await id('toggle-eager').click();
  await stats('1000 supplied records');
  assert.equal(await page.locator('[data-testid^="message-m-"]').count(), 1000);
  await id('toggle-windowed').click();
  await id('reply-m-000000').waitFor();
  assert(await page.locator('[data-testid^="message-m-"]').count() < 100);
  await id('reply-m-000000').click();
  await id('reply-target').filter({ hasText: 'm-000000' }).waitFor();
  await id('cancel-reply').click();
  await frame();
  // C and the reference have different estimates for unmounted rows. This
  // changes subpixel text rounding at the end, so compare the scroll anchor.
  await scroll(1e8, 'message-m-000999');
  await page.waitForFunction(() => {
    const el = document.querySelector('[data-testid="transcript"]');
    return el.scrollHeight - el.clientHeight - el.scrollTop <= 1;
  });
  await id('reset').click();
  await id('message-m-000000').waitFor();
  await id('stress-input').fill('Echo test 🐝');
  await id('stress-input').press('Enter');
  await id('message-local-echo').filter({ hasText: 'Echo test 🐝' }).waitFor();
  await scroll(1e8);
  await frame();

  // The static reference data omits running clocks and real drag gestures.
  if (variant === 'c23') {
    await id('reset').click();
    await id('history-100000').click();
    await id('toggle-bounded').click();
    await id('window-range').filter({ hasText: '99800–99999' }).waitFor();
    await scroll(0, 'reply-hit-m-099800');
    await id('window-range').filter({ hasText: '99700–99899' }).waitFor();
    const target = id('reply-hit-m-099800');
    const box = await target.boundingBox();
    const x = box.x + 30, y = box.y + 16;
    await page.mouse.move(x, y);
    await page.mouse.down();
    await page.mouse.move(x + 128, y, { steps: 8 });
    await page.mouse.up();
    await id('reply-target').filter({ hasText: 'm-099800' }).waitFor();
    await id('cancel-reply').click();
    await id('latest').click();
    await id('reply-m-099999').waitFor();
    await id('batch-32').click();
    await id('start').click();
    await stats('32 revised records');
    await id('pause').click();
    // 512 UTF-16 units in Contract, 1536 UTF-8 bytes at the Wasm boundary.
    const draft = '木'.repeat(512);
    await id('stress-input').fill(draft);
    assert.equal(await id('stress-input').inputValue(), draft);
    await id('stress-input').press('End');
    await id('stress-input').press('x');
    await id('draft-error').waitFor();
    assert.equal(await id('stress-input').inputValue(), draft);
    await id('send').click();
    await id('message-local-echo').filter({ hasText: draft }).waitFor();
  }
  await id('reset').click();
  await id('message-m-000000').waitFor();
  await scroll(0);
}
