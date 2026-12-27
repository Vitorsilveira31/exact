import assert from 'node:assert/strict';

// Browser placement checks from web/tests/disabled-buttons-browser.test.mjs.
const captions = {
  Hug: 'center', Width: 'center', Full: 'center', Tall: 'center', Square: 'center', Start: 'left', Center: 'center',
  End: 'right', Left: 'left', Right: 'right', Turns: 'right', Shared: 'center', Again: 'center',
  Stretched: 'center', One: 'center', Two: 'center', Cell: 'center', Sides: 'center', Send: 'center',
  Grows: 'center', Beside: 'center', 'Tall row': 'center', Symbol: 'center', 'Symbol end': 'right',
  'Symbol right': 'right', 'Symbol turns': 'right', 'May turn': 'center', Fits: 'center', Folds: 'center',
  'Symbol above': 'center', 'Above end': 'right', 'Good10 minutes': 'center', 'Postpone1 day': 'center',
  Rtl: 'center', 'Rtl start': 'right', 'Rtl left': 'left', 'Rtl symbol end': 'left'
};

export async function buttonCaptions(check) {
  await check('fixtures/button-captions',async (_,page)=>{
    const places = () => page.evaluate(() => Object.fromEntries([...document.querySelectorAll('button')].filter(button => button.offsetParent).map(button => {
      const texts = document.createTreeWalker(button, NodeFilter.SHOW_TEXT), boxes = [];
      while (texts.nextNode()) {
        const range = document.createRange();
        range.selectNodeContents(texts.currentNode);
        boxes.push(...range.getClientRects());
      }
      boxes.push(...[...button.querySelectorAll('svg')].map(svg => svg.getBoundingClientRect()));
      const box = button.getBoundingClientRect(), style = getComputedStyle(button);
      // The room that the padding and the border leave free on each side.
      const room = (side, edge) => edge - parseFloat(style[`padding${side}`]) - parseFloat(style[`border${side}Width`]);
      const above = room('Top', Math.min(...boxes.map(b => b.top)) - box.top);
      const below = room('Bottom', box.bottom - Math.max(...boxes.map(b => b.bottom)));
      // A column has its symbol and each text on a line of its own.
      const lines = style.flexDirection === 'column' ? boxes.map(b => [b]) : [boxes];
      const places = new Set(lines.map(line => {
        const left = room('Left', Math.min(...line.map(b => b.left)) - box.left);
        const right = room('Right', box.right - Math.max(...line.map(b => b.right)));
        return Math.abs(left - right) <= 2 ? 'center' : left <= 1 ? 'left' : right <= 1 ? 'right' : `${left} ${right}`;
      }));
      if (Math.abs(above - below) > 3) places.add(`${above} above, ${below} below`);
      return [button.textContent.trim(), [...places].join(', ')];
    })));
    assert.deepEqual(await places(),captions);
    assert.equal(await page.locator('button svg').count(),11);
    assert.equal(await page.locator('button svg path').count(),11);
    await page.getByText('Hug',{exact:true}).click();
    const turned={...captions,Turns:'left','Symbol turns':'left','May turn':'right',Shows:'right'};
    assert.deepEqual(await places(),turned);
    await page.setViewportSize({width:190,height:810});
    await page.getByText('Fits',{exact:true}).waitFor({state:'hidden'});
    delete turned.Fits;
    assert.deepEqual(await places(),turned);
  },'web/tests');
}
