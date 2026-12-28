// Follow the edits in web/tests/routed-input-mutation-browser.test.mjs.
// The second field shares the first field's state through a component.
import assert from 'node:assert/strict';
import {execFileSync,spawnSync} from 'node:child_process';
import {mkdirSync,readFileSync,writeFileSync} from 'node:fs';
import {contractPixels} from './contract-pixels.mjs';
import {checkWeb} from './contract-reference.mjs';

const pixels=await contractPixels();
async function compare(name,app,exercise) {
  const rust=checkWeb(process.env.RUST_EXACT,app,true);
  assert.ok(rust.accepted);
  execFileSync('make',['-s','web','APP='+app],{stdio:'inherit'});
  await pixels.compare(name,rust.html,readFileSync('build/web/index.html'),rust.assets,null,exercise);
}
async function edit(page,snapshot) {
  const get=id=>page.getByTestId(id);
  async function check(front,back) {
    await page.waitForFunction(value=>document.querySelector('[data-testid=result]')?.textContent===value,
      front+' '+back);
    assert.equal(await get('front').inputValue(),front);
    assert.equal(await get('word').inputValue(),front);
    assert.equal(await get('back').inputValue(),back);
  }
  await check('cat','猫');
  await get('flip').click();
  await check('cat','犬');
  await snapshot('flip');
  await get('word').fill('dog');
  await check('dog','犬');
  await snapshot('word');
  await get('back').fill('子犬');
  await check('dog','子犬');
  await snapshot('back');
  await get('front').fill('puppy');
  await check('puppy','子犬');
  await snapshot('front');
}
async function amount(page,snapshot) {
  const result=page.getByTestId('result');
  assert.equal(await result.textContent(),'Amount 6');
  await page.getByRole('button',{name:'Divide'}).click();
  assert.equal(await result.textContent(),'Amount 6');
  await snapshot('refused');
  await page.getByRole('button',{name:'Halve'}).click();
  assert.equal(await result.textContent(),'Amount 3');
  await snapshot('halved');
}
try {
  await compare('draft-record','../apps/apple-fields/draft.contract',edit);
  console.log('PASS bound draft fields and component edits');
  const suite=readFileSync('../web/tests/routed-input-mutation-browser.test.mjs','utf8');
  const embedded=suite.match(/test\('a bound numeric field[^\n]*\n\s*const source = `([\s\S]*?)\n`;/);
  assert.ok(embedded,'missing upstream numeric binding fixture');
  const app='build/bound-amount/app.contract';
  mkdirSync('build/bound-amount',{recursive:true});
  writeFileSync(app,embedded[1].replace(/\\([`$])/g,'$1')+'\n');
  await compare('bound-amount',app,amount);
  console.log('PASS non-finite edit refused and next update accepted');
  // A list's length is a number but writing it would replace the list.
  const invalid=readFileSync(app,'utf8').replace('amount: number','amount: string[]')
    .replace('amount=6','amount=["six"]').replaceAll('draft.amount','draft.amount.length');
  writeFileSync('build/bound-amount/invalid.contract',invalid);
  const refused=spawnSync('build/contract',['--web','build/bound-amount/invalid.contract'],{encoding:'utf8'});
  assert.equal(refused.status,1);
  assert.match(refused.stderr,/expected a scalar field binding/);
} finally { await pixels.close(); }
