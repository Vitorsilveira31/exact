import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';

// Active control and new log entries after each instruction, recorded
// against the Rust static Web build of the unmodified fixture in Chromium.
export async function focusBubble(get,page) {
  const file=new URL('../../contract/corpus/focus-bubble.steps',import.meta.url);
  const steps=readFileSync(file,'utf8').trim().split(/\r?\n/);
  const expected=[
    ['before',''],
    ['a','in:a:before;'],
    ['b','out:a:b;in:b:a;'],
    ['a','out:b:a;in:a:b;'],
    ['after','out:a:after;'],
    ['b','in:b:-;'],
    ['a','out:b:a;in:a:b;'],
    ['','out:a:-;'],
    ['stopA','stopped:stopA;'],
    ['stopB','stopped:stopA;stopped:stopB;'],
    ['after','stopped:stopB;'],
  ];
  assert.equal(steps.length,expected.length);
  let log='';
  async function step(instruction,[active,addition]) {
    const [verb,id,key]=instruction.split(' ');
    if (verb==='tap') await get(id).click();
    else {
      assert.equal(verb,'key');
      await get(id).press(key);
    }
    // Chromium releases a hidden field's focus during a rendering update.
    await page.evaluate(()=>new Promise(resolve=>requestAnimationFrame(()=>requestAnimationFrame(resolve))));
    assert.equal(await page.evaluate(()=>document.activeElement?.dataset.testid||''),active,instruction);
    log+=addition;
    assert.equal(await get('log').textContent(),log,instruction);
  }
  for (const [i,instruction] of steps.entries()) await step(instruction,expected[i]);
  // Pane forwards both FocusEvent callbacks through action props.
  await step('tap folder',['folder','in:folder:after;']);
  await step('tap note',['note','out:folder:note;in:note:folder;']);
  await step('tap after',['after','out:note:after;']);
}
