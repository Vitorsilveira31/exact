import assert from 'node:assert/strict';
import {mkdtempSync, readFileSync, rmSync, writeFileSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';

export async function inputHints(run) {
  await run('password', async get => {
    const field=get('passphrase');
    assert.equal(await field.getAttribute('type'),'password');
    await field.fill('0123456');
    assert.equal(await field.inputValue(),'0123456');
  },'../host/windows/tests/password.contract');
  await run('input-hints',async get => {
    const field=get('phone');
    assert.equal(await field.getAttribute('type'),'password');
    assert.equal(await field.getAttribute('inputmode'),'tel');
    await field.fill('0123456');
    for (const type of ['text','password']) {
      await get('reveal').click();
      assert.equal(await field.getAttribute('type'),type);
      assert.equal(await field.inputValue(),'0123456');
    }
    assert.equal(await field.getAttribute('autocorrect'),'on');
    assert.equal(await get('price').getAttribute('autocorrect'),'off');
    assert.equal(await get('price').getAttribute('spellcheck'),'false');
  },'tests/input-hints.contract');

  // Exercise the original publisher fixture, including the field that
  // loses its explicit setting when the conditional branch changes.
  const file=readFileSync('../web/tests/support/writing-suggestions.mjs','utf8');
  const source=file.match(/const source = `([^`]+)`;/)?.[1];
  assert(source);
  const dir=mkdtempSync(join(tmpdir(),'writing-'));
  try {
    const app=join(dir,'app.contract');
    writeFileSync(app,source);
    await run('writing-suggestions',async get => {
      const read=()=>Promise.all(['plain','answer','notes','letter','word'].map(id=>
        get(id).evaluate(n=>[n.getAttribute('writingsuggestions'),n.writingSuggestions,n.spellcheck].join(' '))));
      assert.deepEqual(await read(),[' true true','false false true','false false true','true true true','false false true']);
      await get('flip').click();
      assert.deepEqual(await read(),[' true true','false false true','true true true','true true true',' true true']);
    },app);
    writeFileSync(app,source.replaceAll('writingsuggestions','autocorrect'));
    await run('autocorrect',async get => {
      assert.equal(await get('answer').getAttribute('autocorrect'),'off');
      assert.equal(await get('letter').getAttribute('autocorrect'),'on');
      assert.equal(await get('notes').getAttribute('autocorrect'),'off');
      await get('flip').click();
      assert.equal(await get('notes').getAttribute('autocorrect'),'on');
    },app);
  } finally { rmSync(dir,{recursive:true,force:true}); }
}
