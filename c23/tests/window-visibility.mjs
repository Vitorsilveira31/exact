// Same displaced rows and viewport as web/tests/list-window-browser.test.mjs.
import assert from 'node:assert/strict';

export async function windowVisibility(check) {
  await check('fixtures/window-visibility',async (_,page)=>{
    await page.setViewportSize({width:420,height:480});
    await laidOutVisibility(page);
  },'web/tests');
}
const frames=page=>page.evaluate(()=>new Promise(done=>requestAnimationFrame(()=>requestAnimationFrame(()=>requestAnimationFrame(done)))));
const click=(page,id)=>page.getByTestId(id).evaluate(el=>el.click());
const fill=(page,size)=>click(page,'fill-'+size);
const scroll=(page,y)=>page.getByTestId('list').evaluate((el,y)=>el.scrollTop=y,y);

async function laidOutVisibility(page) {
  await fill(page,84);
  await frames(page);
  assert.equal(await page.getByTestId('starts').textContent(),'1');
  const displaced=await page.addStyleTag({content:'[data-testid=row-0],[data-testid=row-83]{transform:translateY(-1200px) !important}'});
  await scroll(page,20);
  await frames(page);
  assert.equal(await page.getByTestId('first').textContent(),'1');
  assert.equal(await page.getByTestId('within').textContent(),'-111');
  for(let i=0;i<2;i++){
    await scroll(page,100000);
    await frames(page);
  }
  assert.equal(await page.getByTestId('row-83').count(),1);
  assert.equal(await page.getByTestId('intersects').textContent(),'no');
  assert.equal(await page.getByTestId('edges').textContent(),'0');
  await displaced.evaluate(node=>node.remove());
  await scroll(page,100000);
  await frames(page);
  const visible = await page.getByTestId('row-83').evaluate(row=>{
    const box=row.getBoundingClientRect();
    const clip=row.closest('[data-testid=list]').getBoundingClientRect();
    return box.bottom>clip.top&&box.top<clip.bottom;
  });
  assert.equal(visible,true);
  await page.waitForFunction(()=>document.querySelector('[data-testid=intersects]').textContent==='yes',undefined,{timeout:1200});
  await scroll(page,0);
  await frames(page);
  assert.equal(await page.getByTestId('starts').textContent(),'1');
  const top=()=>page.getByTestId('row-0').evaluateAll(([row])=>row?.getBoundingClientRect().top??NaN);
  const stood=await top();
  await click(page,'prepend');
  await frames(page);
  assert.ok(Math.abs(await top()-stood)<1);
  assert.equal(await page.getByTestId('starts').textContent(),'1');
  await scroll(page,0);
  await frames(page);
  assert.equal(await page.getByTestId('row--12').count(),1);
  assert.equal(await page.getByTestId('starts').textContent(),'2');
}
