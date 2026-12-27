import assert from 'node:assert/strict';

export async function tryDuo(page,find,capture) {
  const id=name=>find(name).filter({visible:true});
  const tap=name=>id(name).click();
  const label=(name,hasText)=>id(name).filter({hasText}).waitFor();
  const back=async()=>{ await page.keyboard.press('Escape'); await id('combos-title').waitFor(); };
  const {width,height}=page.viewportSize();
  await label('fact-size',width+'×'+height);
  const viewport=()=>page.locator('meta[name=viewport]').getAttribute('content');
  assert.match(await viewport(),/viewport-fit=cover,interactive-widget=resizes-content/);
  await label('fact-h','1');
  await label('fact-v','1');
  await label('detail-title','The division region');
  await tap('item-2');
  await label('detail-title','Two postures, no more');
  const split=async()=>{
    const a=await id('pane-list').boundingBox(), b=await id('pane-detail').boundingBox();
    return b.x>=a.x+a.width-1;
  };
  assert.equal(await split(),width>=700);
  const alternate=width<700?890:412;
  await page.setViewportSize({width:alternate,height});
  await label('fact-size',alternate+'×'+height);
  assert.equal(await split(),alternate>=700);
  await page.setViewportSize({width,height});
  await label('fact-size',width+'×'+height);
  await label('detail-title','Two postures, no more');

  // Simulate a viewport reporting two segments along each axis in turn.
  // The host still uses the official segment observer on resize.
  for (const [columns,rows] of [[2,1],[1,2],[1,1]]) {
    await page.evaluate(([x,y])=>{
      const segments=[{x:0,y:0}];
      if (x===2) segments.push({x:innerWidth/2,y:0});
      if (y===2) segments.push({x:0,y:innerHeight/2});
      Object.defineProperty(window,'viewport',{value:{segments},configurable:true});
      dispatchEvent(new Event('resize'));
    },[columns,rows]);
    await label('fact-h',String(columns));
    await label('fact-v',String(rows));
    await label('fact-posture',columns*rows>1?'folded':'continuous');
  }

  await tap('tab-panes');
  await label('panes-policy','Responsive layout');
  await id('panes-workspace-draft').fill('A sample');
  await label('panes-workspace-echo','A sample');
  await tap('panes-workspace-increment');
  await label('panes-workspace-count','1');
  await tap('panes-workspace-clear');
  await tap('panes-workspace-cancel');
  assert.equal(await id('panes-workspace-draft').inputValue(),'A sample');
  await tap('panes-next');
  await tap('pushed-back');
  await tap('tab-images');
  await label('screen-images','0 rows over four pictures');
  await tap('tab-reflow');
  await label('document','A long document');
  await id('feed-200').waitFor();
  assert.equal(await id('document').locator('h2').count(),14);
  assert.equal(await id('document').locator('pre').count(),14);
  await capture();

  await tap('tab-keyboard');
  await tap('keyboard-open-search');
  await id('keyboard-search-field').fill('sample');
  await id('keyboard-search-field').blur();
  await page.keyboard.press('Escape');
  await label('keyboard-checks','Last committed search: sample');
  await tap('keyboard-open-form');
  await tap('keyboard-focus-last');
  assert(await id('keyboard-last').evaluate(el=>el===document.activeElement));
  await tap('keyboard-focus-first');
  assert(await id('keyboard-first').evaluate(el=>el===document.activeElement));
  await page.keyboard.press('Escape');

  await tap('tab-arrangement');
  await tap('arrangement-1-next');
  await id('arrangement-2-title').waitFor();
  await page.keyboard.press('Escape');
  await id('arrangement-1-title').waitFor();
  await tap('tab-combos');
  await tap('open-note');
  await id('note-title-input').fill('Sample');
  await id('note-textarea').fill('Fold me');
  await label('note-state','editing');
  await tap('note-dismiss');
  await label('note-state','idle');
  await capture();
  const handle=await id('sheet-handle').boundingBox();
  const x=handle.x+10,y=handle.y+8;
  await page.mouse.move(x,y);
  await page.mouse.down();
  await page.mouse.move(x,y+172,{steps:5});
  await page.mouse.up();
  assert.equal(await id('note-sheet').evaluate(el=>parseFloat(el.style.height)),200);
  await tap('note-back');
  await label('draft-echo','Sample / Fold me');

  await tap('open-geometry');
  assert.match(await viewport(),/viewport-fit=auto,interactive-widget=resizes-content/);
  await tap('sa-geometry-measure');
  await label('sa-geometry-window','Viewport at tap');
  await label('sa-geometry-window','Label in box');
  assert.equal(await id('sa-geometry-units-verdict').innerText(),'as expected');
  await back();
  await tap('open-edge-art');
  const photo=page.locator('#sa-art-hero:visible');
  await photo.waitFor();
  assert(await photo.evaluate(async el=>{ await el.decode(); return el.naturalWidth>0; }));
  await back();
  await tap('open-scroll-owner');
  await page.getByRole('combobox',{name:'View'}).selectOption('Summary');
  await page.getByRole('button',{name:'Count'}).click();
  await page.getByText('Count 1',{exact:true}).waitFor();
  await back();
  await tap('open-split-search');
  await tap('open-cards');
  await page.getByRole('searchbox').fill('Hinge');
  await label('split-search-text','Hinge');
  await page.keyboard.press('Escape');
  await id('open-cards').waitFor();
  await back();
  await tap('open-native-views');
  const guest=page.frameLocator('iframe[title="Embedded safe area"]');
  await guest.locator('output').filter({hasText:'top 0'}).waitFor();
  await tap('sa-native-toggle');
  await label('sa-native-toggle','Extend reach');
  await back();
  await tap('open-dialog');
  await tap('dialog-open-centred');
  await tap('dialog-centred-close');
  await back();
  await tap('open-popover');
  await tap('popover-open-stays');
  await tap('popover-done');
  await back();
  await tap('open-sheet-page');
  await tap('sheet-page-open');
  await tap('sheet-page-done');
  await back();
  await tap('tab-fold');
  await label('detail-title','Two postures, no more');
}
