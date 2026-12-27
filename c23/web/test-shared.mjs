import assert from 'node:assert/strict';

export async function sharedElements(page, id, capture, variant) {
  const tap = name => id(name).filter({ visible: true }).last().click();
  const frame = async name => {
    await id(name).waitFor();
    await page.evaluate(async () => {
      await Promise.all(Array.from(document.images, img => img.decode()));
      await new Promise(resolve => requestAnimationFrame(() => requestAnimationFrame(resolve)));
    });
    await capture();
  };
  // Wait for the first paint of async JPEGs as well as decode. Rounded
  // corners may otherwise sample the previous background during repaint.
  await id('thumb-p1').waitFor();
  await page.evaluate(() => Promise.all(Array.from(document.images, img => img.decode())));
  await page.screenshot();
  await frame('thumb-p1');
  await tap('open-p1');
  await frame('large');
  await tap('ahead-n');
  await frame('large');
  await tap('close');
  await tap('tab-list');
  await frame('row-p1');
  await tap('row-p1');
  await tap('ahead-n');
  await frame('large');
  await tap('close');
  await id('row-p26').waitFor();
  const list = await id('long').boundingBox();
  const item = await id('row-p26').boundingBox();
  assert(item.y >= list.y - 1 && item.y + item.height <= list.y + list.height + 1);
  assert(await page.locator('[data-testid^="row-p"]').count() < 50);
  await tap('tab-cards');
  await frame('card-c1');
  await tap('card-c2');
  await frame('card-detail');
  await tap('close-card');
  await tap('tab-tasks');
  await frame('task-t2');
  await tap('task-t2');
  assert.match(await id('task-t2').getAttribute('aria-label'), /^Undo /);
  await frame('task-t2');
  await tap('tab-zoom');
  await tap('zoom-open-p3');
  await frame('zoom-large');
  await tap('zoom-close');
  await tap('tab-routes');
  for (const route of ['camera', 'detail', 'scanner', 'plain']) {
    await tap('go-' + route);
    await frame(route);
    await tap(route === 'camera' ? 'camera-close' : 'route-back');
  }
  for (const [tab, mover, back, detail] of [
    ['player', 'player', 'watch-back', 'detail-player'], ['flight', 'flier', 'flight-back', 'flight-detail'],
  ]) {
    await tap('tab-' + tab);
    const video = id(mover + '-video'), button = id(mover + '-count');
    await video.waitFor();
    await video.evaluate(async el => {
      await el.play();
      el.dataset.initial = 'yes';
      el.addEventListener('loadstart', () => delete el.dataset.initial);
    });
    await tap(mover + '-count');
    await tap(tab + '-open');
    await id(detail).getByTestId(mover + '-video').waitFor();
    assert.equal(await button.innerText(), 'Count 1');
    await tap(back);
    await tap('tab-grid');
    await video.waitFor({ state: 'hidden' });
    await tap('tab-' + tab);
    assert.equal(await video.getAttribute('data-initial'), 'yes');
    assert(await video.evaluate(el => el.currentTime > 0 && !el.paused));
    await tap(tab + '-remove');
    await video.waitFor({ state: 'hidden' });
    assert.equal(await video.count(), 0);
    await tap(tab + '-remove');
    await video.waitFor();
    assert.equal(await video.getAttribute('data-initial'), null);
    assert.equal(await button.innerText(), 'Count 0');
  }
  await tap('tab-grid');
  await frame('thumb-p1');
  if (variant === 'c23') {
    await page.emulateMedia({ reducedMotion: 'no-preference' });
    await tap('open-p1');
    await id('large').waitFor();
    await tap('close');
    await id('thumb-p1').waitFor();
  }
}
