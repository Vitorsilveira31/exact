import assert from 'node:assert/strict';

export async function tryGestures(page,id,capture) {
  const mouse = page.mouse;
  const word = name => id(name).innerText();
  async function center(name,y=0.5) {
    const b = await id(name).boundingBox();
    return [b.x+b.width/2,b.y+b.height*y];
  }
  async function drag(name,x,y,offset=0.5,hold=0) {
    const [left,top] = await center(name,offset);
    await mouse.move(left,top);
    await mouse.down();
    if (hold) await page.waitForTimeout(hold);
    await mouse.move(left+x,top+y,{steps:8});
    await mouse.up();
  }
  async function drop(name,target,ratio) {
    await id(name).hover();
    const [x,y] = await center(name);
    await mouse.move(x,y);
    await mouse.down();
    // Start along the list axis before crossing to another column.
    await mouse.move(x,y-12,{steps:2});
    await mouse.move(...await center(target,ratio),{steps:9});
    await mouse.up();
  }
  await drag('swipe-card',20,0);
  assert.equal(await word('swipe-subtitle'),'Swipes: 0 (none)');
  await drag('swipe-card',120,0);
  assert.equal(await word('swipe-subtitle'),'Swipes: 1 (right)');
  const swipeOffset = () => id('swipe-card').evaluate(el=>parseFloat(el.style.translate));
  assert.equal(await swipeOffset(),110);
  // The first return swipe only closes the card. A second one crosses
  // the left threshold from rest and commits the opposite direction.
  await drag('swipe-card',-120,0);
  assert.equal(await swipeOffset(),0);
  assert.equal(await word('swipe-subtitle'),'Swipes: 1 (right)');
  await drag('swipe-card',-120,0);
  assert.equal(await word('swipe-subtitle'),'Swipes: 2 (left)');
  assert.equal(await swipeOffset(),-110);
  await drag('swipe-card',120,0);
  assert.equal(await swipeOffset(),0);
  await drag('swipe-row-Row B',120,0);
  await drag('swipe-row-Row B',-120,0);
  assert.equal(await id('swipe-row-Row B').count(),0);
  const rowX = item => id('swipe-row-Row '+item).evaluate(el=>el.getBoundingClientRect().x);
  assert.equal(await rowX('A'),await rowX('C'));
  await drag('photo-card',75,0);
  assert.equal(await word('photo-subtitle'),'Photo commits: 1');
  const translate = () => id('photo-card').evaluate(n=>parseFloat(n.style.translate));
  // The first of eight equal increments crosses the slop and starts the pan.
  assert.equal(await translate(),75*7/8);
  await id('photo-card').dblclick();
  assert.equal(await translate(),0);
  // Independent IDs exercise pinch and cancellation even without a touchscreen.
  await id('photo-card').evaluate(el=>{
    function send(type,pointerId,clientX) {
      el.dispatchEvent(new PointerEvent('pointer'+type,{pointerType:'touch',pointerId,clientX,clientY:100}));
    }
    send('down',4,100); send('down',5,160);
    send('move',5,220); send('up',5,220); send('up',4,100);
    send('down',6,100); send('move',6,180); send('cancel',6,180);
  });
  assert.equal(await word('photo-subtitle'),'Photo commits: 2');
  assert.equal(await id('photo-card').evaluate(n=>n.style.scale),'2');
  await id('reset-photo').click();
  await drag('hold-drag-card',25,0,0.5,420);
  assert.equal(await word('hold-subtitle'),'Holds: 1 · Drops: 1');
  await drag('height-drawer',0,-65);
  assert.equal(await word('drawer-subtitle'),'Drawer: 124px');
  // Click outside the card to clear any native drag selection.
  await mouse.click(8,4);
  await capture();
  await id('toggle-drawer').click();
  assert.equal(await word('drawer-subtitle'),'Drawer: 64px');
  await drag('detent-sheet',0,-190,0.1);
  assert.equal(await word('detent-subtitle'),'Detent: -220px');
  if (process.env.EXACT_REFERENCE) {
    // The reference delegates upward scrolling to the browser.
    await mouse.move(...await center('sheet-scroll'));
    await mouse.wheel(0,60);
    await page.waitForFunction(()=>document.querySelector('[data-testid="sheet-scroll"]')?.scrollTop>0);
  } else await drag('sheet-scroll',0,-60);
  assert(await id('sheet-scroll').evaluate(el=>el.scrollTop>0));
  await drag('sheet-scroll',0,230);
  assert.equal(await word('detent-subtitle'),'Detent: 0px');
  await id('tab-reorder').click();
  await drop('single-grip-t3','single-row-t1',0.2);
  assert.equal(await word('reorder-status'),'Drops: 1 · t3->t1');
  assert.match(await word('single-summary'),/t3, t1, t2, t4/);
  await drop('board-grip-c1','col-done',0.33);
  assert.equal(await word('reorder-status'),'Drops: 2 · c1:col-todo->col-done@end');
  await capture();
  await drop('board-grip-c1','board-row-c3',0.1);
  assert.equal(await word('reorder-status'),'Drops: 3 · c1:col-done->col-todo@c3');
  await id('reset-reorder').click();
  assert.equal(await word('reorder-status'),'Drops: 0 · none');
}
