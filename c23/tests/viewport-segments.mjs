import assert from 'node:assert/strict';

// Exercise real media queries, posture events and env(viewport-segment-*).
// At 390 x 810 the Rust build leaves a 40px hinge between two 175px panes.
export async function viewportSegments(get,page) {
  const session=await page.context().newCDPSession(page);
  async function check(posture,h,v) {
    await page.waitForFunction(expected=>['posture','h','v','size'].every((key,i)=>
      document.querySelector('[data-testid="fact-'+key+'"]')?.textContent===expected[i]),
      [posture,String(h),String(v),'390×810']);
    const list=await get('pane-list').boundingBox();
    const detail=await get('pane-detail').boundingBox();
    if (h===2) {
      assert.deepEqual(list,{x:0,y:0,width:175,height:810});
      assert.deepEqual(detail,{x:215,y:0,width:175,height:810});
      assert.deepEqual(await get('corner').boundingBox(),{x:171,y:806,width:8,height:8});
    } else {
      assert.equal(await get('corner').count(),0);
      assert.equal(list.width,390);
      assert.equal(detail.width,390);
      assert.equal(list.y+list.height,detail.y);
      assert.equal(detail.y+detail.height,810);
    }
  }
  try {
    assert.match(await page.locator('meta[name=viewport]').getAttribute('content'),/viewport-fit=cover/);
    await check('continuous',1,1);
    for (const orientation of ['vertical','horizontal',null]) {
      const offset=orientation==='vertical'?175:385;
      await session.send('Emulation.setDeviceMetricsOverride',{
        width:390,height:810,deviceScaleFactor:1,mobile:false,
        displayFeature:orientation ? {orientation,offset,maskLength:40} : undefined,
        devicePosture:{type:orientation?'folded':'continuous'},
      });
      await check(orientation?'folded':'continuous',
        orientation==='vertical'?2:1,orientation==='horizontal'?2:1);
    }
  } finally { await session.detach(); }
}
