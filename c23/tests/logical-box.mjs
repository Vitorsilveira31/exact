// LLP 1261.001. Logical spacing has one block length, one or two inline
// lengths and cannot share an axis with an authored physical declaration.
import assert from 'node:assert/strict';
import {execFileSync,spawnSync} from 'node:child_process';
import {mkdtempSync,readFileSync,rmSync,writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';

export async function logicalBox(browser) {
  const suite=readFileSync('../contract/cli/tests/it/llp1261.rs','utf8').split('fn llp1261_logical_shorthands()')[1];
  const original=suite.match(/let ok_src = r#"([^]*?)"#;/)[1];
  const dir=mkdtempSync(join(tmpdir(),'exact-spacing-'));
  const app=join(dir,'app.contract');
  const column=attrs=>'component App:\n  view:\n    column '+attrs+'\n';
  function check(source,...errors) {
    writeFileSync(app,source);
    const result=spawnSync('build/contract',['--web',app],{encoding:'utf8'});
    assert.equal(result.status,errors.length?1:0,source+result.stderr);
    for (const word of errors) assert(result.stderr.includes(word),source+result.stderr);
  }
  try {
    check(original);
    for (const name of ['margin','padding']) {
      check(column(name+'-inline="8px 16px"'));
      check(column(name+'-block="8px 16px"'),'lower-css-shorthand');
      check(column(name+'-inline="2px 4px 8px"'),'lower-attr-value');
      for (const axis of ['inline','inline-start','inline-end','block']) {
        const row=name+'-'+axis;
        check(column(row+'=8 '+name+(axis==='block'?'-left':'-top')+'=4'));
        const edges=axis==='block'?['top','bottom']:['left','right'];
        for (const physical of [name,...edges.map(side=>name+'-'+side)]) {
          check(column(row+'=8 '+physical+'=4'),'lower-attr-value',row,physical);
          check(column(physical+'=0 '+row+'=8'),'lower-attr-value',row,physical);
        }
        if (axis.startsWith('inline-')) check(column(':\n      :hover:\n        '+row+'=8'),':hover:');
      }
    }
    check(suite.match(/let class_conflict = r#"([^]*?)"#;/)[1],'margin-inline-end','margin-left');
    check('style Card:\n  padding=0\n'+column('class=Card padding-block=8'),'padding-block','padding');
    check(original.replace('padding-block=8','padding-block=(pad > 0 ? "0" : "2px 4px")'),'lower-css-shorthand');
    check(column('padding-inline="auto"'),'lower-attr-value');
    check(column('margin-inline="bogus"'),'lower-attr-value');
    check(column('margin-inline="space.missing"'),'forma-unknown-token');
    check(column('margin-inline="space.md"'));
    check('style Inset:\n  margin-top=0\n'+column('class=Inset margin-block=4'),'margin-top','margin-block');
    check(column('padding-block=-4'),'lower-attr-value');
    const live=original.replace('state pad = 12','state wide = false')
      .replace('padding-inline=pad','padding-inline=(wide ? 16 : 12)')
      .replace('  view:', '  action grow:\n    wide = true\n  view:')+
      '      column testId="row" direction="rtl" padding-inline="calc(2px + 2px) 16px" margin-inline-start=4 margin-inline-end=8:\n'+
      '        button "Grow" press=grow\n';
    const fromClass='style Pair:\n  padding-inline="1px 2px"\nstyle Edge:\n  padding-inline-end=2\n'+
      'component App:\n  view:\n    column:\n'+
      '      column testId="a" class=Pair padding-inline-start=8 margin-inline="8 16"\n'+
      '      column testId="b" class=Edge padding-inline="8px 12px"\n';
    const inline=readFileSync('../engine/core-engine/tests/layout_env_1245/inline_sides.rs','utf8')
      .split('r#"')[1].split('"#,')[0];
    for (const source of [inline,original,live,fromClass]) {
      writeFileSync(app,source);
      execFileSync('make',['-s','web','APP='+app],{stdio:'inherit'});
      const body=readFileSync('build/web/index.html');
      const page=await browser.newPage({viewport:{width:390,height:810}});
      try {
        page.setDefaultTimeout(5000);
        await page.route('**/*',r=>r.fulfill({body,contentType:'text/html'}));
        await page.goto('https://spacing.invalid/');
        if (source===inline) {
          const ids=['outer','content','inner','nested','start','end'];
          const first=[[7,0,190,10],[19,0,174,10],[9,10,186,10],[17,10,162,10],[164,20,16,8],[176,30,16,8]];
          const second=[[3,0,190,10],[7,0,174,10],[2,10,192,10],[18,10,168,10],[20,20,16,8],[8,30,16,8]];
          for (let step=0;step<3;step++) {
            if (step) await page.getByTestId('toggle').click();
            const boxes=await page.evaluate(names=>{
              const rect=key=>document.querySelector('[data-testid="'+key+'"]').getBoundingClientRect();
              const origin=document.querySelector('[data-testid="outer"]').parentElement.getBoundingClientRect();
              return names.map(key=>{
                const r=rect(key);
                return [r.x-origin.x,r.y-origin.y,r.width,r.height];
              });
            },ids);
            assert.deepEqual(boxes,step===1 ? second : first);
          }
          continue;
        }
        const sides=locator=>locator.evaluate(el=>{
          const s=getComputedStyle(el);
          return [s.paddingLeft,s.paddingRight,s.paddingTop,s.paddingBottom,s.marginTop,s.marginBottom];
        });
        if (source===fromClass) {
          const row=page.getByTestId('a');
          assert.deepEqual((await sides(row)).slice(0,2),['8px','2px']);
          assert.deepEqual(await row.evaluate(el=>[getComputedStyle(el).marginLeft,getComputedStyle(el).marginRight]),['8px','16px']);
          assert.deepEqual((await sides(page.getByTestId('b'))).slice(0,2),['8px','12px']);
          continue;
        }
        const root=page.locator('body > div').first();
        assert.deepEqual(await sides(root),['12px','12px','8px','8px','20px','20px']);
        if (source===live) {
          const row=page.getByTestId('row');
          assert.deepEqual((await sides(row)).slice(0,2),['16px','4px']);
          assert.deepEqual(await row.evaluate(el=>[getComputedStyle(el).marginLeft,getComputedStyle(el).marginRight]),['8px','4px']);
          await page.getByRole('button',{name:'Grow'}).click();
          assert.deepEqual((await sides(root)).slice(0,2),['16px','16px']);
        }
      } finally {await page.close();}
    }
  } finally {rmSync(dir,{recursive:true,force:true});}
  console.log('PASS logical spacing and physical edge conflicts');
}
