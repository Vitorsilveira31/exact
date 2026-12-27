import assert from 'node:assert/strict';

// Replay the captured-pointer sequence in web/tests/list-maximum-browser.test.mjs.
export async function pointerRows(check) {
  await check('fixtures/pointer-rows',async (get,page)=>{
    const row = page.getByRole('button').last();
    await page.evaluate(() => {
      document.addEventListener('contextmenu', e => { globalThis.menuEvent = e; }, {capture: true, once: true});
    });
    await row.click({button: 'right'});
    assert.equal(await get('sample').textContent(),'1/mouse/2');
    assert.equal(await page.evaluate(() => globalThis.menuEvent.defaultPrevented),true);
    const node = await row.elementHandle();
    const { x, y } = await row.boundingBox();
    const border = await row.evaluate(n => n.clientLeft);
    await page.mouse.move(x + border + 10, y + 20);
    assert.equal(await get('sample').textContent(),'mouse/0/10');
    await page.mouse.down();
    await page.keyboard.down('Shift');
    await page.mouse.move(x + border + 130, y + 20);
    await page.keyboard.up('Shift');
    await node.evaluate(n => n.dispatchEvent(new PointerEvent('pointermove', { pointerId: 23 })));
    assert.equal(await get('sample').textContent(),'mouse/1/130/shift');
    await page.mouse.move(x + 10, y + 20);
    await page.mouse.up();
    assert.equal(await get('counts').textContent(),'1/1/0');
    await row.click();
    assert.equal(await get('counts').textContent(),'2/2/1');
    await page.mouse.down();
    await page.mouse.move(x + 12, y + 20);
    await page.mouse.move(x + 14, y + 20);
    assert.equal(await node.evaluate(n => n.hasPointerCapture(1)),true);
    await node.evaluate(n => n.releasePointerCapture(1));
    await page.mouse.move(x + 18, y + 20);
    assert.equal(await get('counts').textContent(),'3/3/1');
    await page.mouse.up();
    assert.equal(await get('counts').textContent(),'3/3/1');
    await row.press('Space');
    assert.equal(await get('counts').textContent(),'3/3/2');
    await page.mouse.down();
    await node.evaluate(n => n.dispatchEvent(new PointerEvent('pointercancel', { pointerId: 1 })));
    await page.mouse.up();
    assert.equal(await get('counts').textContent(),'4/4/2');
    await page.mouse.down();
    await page.getByText('Remove').evaluate(n => n.click());
    await page.mouse.up();
    assert.equal(await node.evaluate(n => n.isConnected),false);
    await row.click();
    assert.equal(await get('counts').textContent(),'6/5/3');

    const hold = await page.getByRole('button', { name: 'Hold' }).boundingBox();
    const cdp = await page.context().newCDPSession(page);
    const point = { x: hold.x + 40, y: hold.y + 20 };
    for (const [type, counts] of [['touchCancel', '7/6/3'], ['touchEnd', '8/7/4']]) {
      await cdp.send('Input.dispatchTouchEvent', { type: 'touchStart', touchPoints: [point] });
      await cdp.send('Input.dispatchTouchEvent', { type, touchPoints: [] });
      assert.equal(await get('counts').textContent(),counts);
    }
    await cdp.detach();
  },'web/tests');
}
