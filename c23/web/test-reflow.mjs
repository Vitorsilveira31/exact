import assert from 'node:assert/strict';

export async function reflow(page, id, capture) {
  const scene = name => id('scene-' + name).click();
  const words = name => id(name).evaluate(el => el.textContent);
  const pieces = name => id(name).locator(':scope > span').count();
  async function drag(name, dx, dy) {
    const start = await id(name).evaluate(el => {
      el.scrollIntoView({ block: 'center' });
      const rect = el.getBoundingClientRect();
      // A hit on the clipped dragon must lie on the polygon itself.
      for (let y = Math.max(5, rect.top + 10); y < Math.min(rect.bottom, innerHeight - 5); y += 8)
        for (let x = rect.left + 5; x < rect.right; x += 8)
          if (el.contains(document.elementFromPoint(x, y))) return { x, y };
    });
    assert(start, 'No visible drag target at ' + name);
    await page.mouse.move(start.x, start.y);
    await page.mouse.down();
    await page.mouse.move(start.x + dx, start.y + dy, { steps: 6 });
    await page.mouse.up();
  }
  await id('balls-prose').waitFor();
  const position = await id('ball-1').evaluate(el => el.style.left + el.style.top);
  await page.waitForFunction(before => {
    const el = document.querySelector('[data-testid="ball-1"]');
    return el.style.left + el.style.top !== before;
  }, position);
  await id('pause').click();
  assert(await pieces('balls-prose') > 5);
  await capture();
  await id('appearance').click();
  assert.equal(await id('appearance').innerText(), 'Light paper');
  await scene('dragon');
  assert(await pieces('dragon-prose') > 10);
  const left = await id('dragon').evaluate(el => el.style.left);
  await drag('dragon', 30, 28);
  assert.notEqual(await id('dragon').evaluate(el => el.style.left), left);
  await capture();
  await scene('masonry');
  await id('card-0').waitFor();
  const cards = await words('masonry');
  await id('shuffle').click();
  assert.notEqual(await words('masonry'), cards);
  await capture();
  await scene('magazine');
  assert((await words('mag-0')).length > 20);
  const width = (await id('magazine-page').boundingBox()).width;
  await drag('magazine-handle', -54, 0);
  assert((await id('magazine-page').boundingBox()).width < width);
  await capture();
  await scene('ascii');
  await id('row-0').waitFor();
  const art = await words('ascii-art');
  await id('ascii-naive').click();
  assert.notEqual(await words('ascii-art'), art);
  await id('ascii-measured').click();
  assert.equal(await words('ascii-art'), art);
  await capture();
  await scene('wall');
  await id('wall-0').waitFor();
  await id('wall-scroll').evaluate(el => { el.scrollTop = el.scrollHeight; });
  await id('wall-0').waitFor({ state: 'hidden' });
  assert(await id('wall').locator(':scope > *').count() > 0);
  await capture();
  await scene('spread');
  assert(await pieces('spread-0') > 1);
  assert((await words('spread-quote-text')).length > 5);
  await id('spread-disc').waitFor();
}
