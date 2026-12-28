// Give the upstream conditional width example the same device fields as
// the fold and pixel ratio examples. Two gates must freeze independently.
import assert from 'node:assert/strict';
import {execFileSync} from 'node:child_process';
import {mkdirSync,readFileSync,writeFileSync} from 'node:fs';
import {contractPixels} from './contract-pixels.mjs';
import {checkWeb} from './contract-reference.mjs';

const dir='build/gated-display';
const app=dir+'/app.contract';
const fields=['width','devicePosture','horizontalViewportSegments','verticalViewportSegments','devicePixelRatio'];
const sample=name=>fields.map(field=>'${'+name+'.'+field+'}').join('/');
const source=readFileSync('../web/tests/fixtures/viewport/gated.contract','utf8')
  .replace('  width: number,',fields.map(field=>'  '+field+': '+(field==='devicePosture'?'string':'number')+',').join('\n'))
  .replace('  view:', '  resource small = exactViewport() when window.width < 640 as shape Window\n  view:')
  .replace('${window.width}',sample('window'))
  .replace('${measured.width}',sample('measured'))
  +'      text `'+sample('small')+'` testId="small"\n';
mkdirSync(dir,{recursive:true});
writeFileSync(app,source);
writeFileSync(dir+'/app.json',JSON.stringify({app:{id:'dev.exact.fixture',name:'Fixture'}}));
const rust=checkWeb(process.env.RUST_EXACT,app,true);
assert.ok(rust.accepted);
execFileSync('make',['-s','web','APP='+app],{stdio:'inherit'});
const browser=await contractPixels();
async function samples(page,snapshot) {
  const session=await page.context().newCDPSession(page);
  let previous,wide='0//0/0/0',narrow;
  try {
    // CDP delivers folding and resizing as separate events. Resize alone
    // at each threshold so the last sample has a deterministic posture.
    for (const [width,orientation,density] of [[420,null,1],[700,null,1],[800,'vertical',2],
        [480,'vertical',2],[500,'horizontal',1.5],[740,'horizontal',1.5],[760,null,1],
        [460,null,1],[390,null,1]]) {
      await session.send('Emulation.setDeviceMetricsOverride',{
        width,height:810,deviceScaleFactor:density,mobile:false,
        displayFeature:orientation ? {orientation,offset:200,maskLength:40} : undefined,
        devicePosture:{type:orientation?'folded':'continuous'},
      });
      const live=[width,orientation?'folded':'continuous',orientation==='vertical'?2:1,
        orientation==='horizontal'?2:1,density].join('/');
      await page.waitForFunction(text=>document.querySelector('[data-testid=window]')?.textContent===text,live);
      if (width>=640 || previous>=640) wide=live;
      if (width<640 || previous<640) narrow=live;
      assert.equal(await page.getByTestId('measured').textContent(),wide);
      assert.equal(await page.getByTestId('small').textContent(),narrow);
      previous=width;
    }
    // Playwright restores its own viewport when taking a screenshot.
    // Capture once the emulation has returned to that size and density.
    await snapshot('restored');
  } finally { await session.detach(); }
}
try {
  await browser.compare('gated-display',rust.html,readFileSync('build/web/index.html'),rust.assets,null,samples);
  console.log('PASS gated displays');
} finally { await browser.close(); }
