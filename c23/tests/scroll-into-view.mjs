// Use the original fixture and real Wasm nodes. The document is local:
// record copyText at the host boundary without accessing the clipboard.
import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { readFileSync } from 'node:fs';
import { deliverCommands } from '../web/commands.js';
import { binding } from '../web/props.js';

async function commands(fixture) {
  execFileSync('make',['-s','web','APP='+fixture],{stdio:'inherit'});
  const {instance:{exports:ex}}=await WebAssembly.instantiate(readFileSync('build/app.wasm'));
  const {read}=binding(ex);
  ex.ex_init();
  const seen=[];
  const items=Array.from({length:ex.ex_count()},(_,i)=>({el:{
    id:read(ex.ex_dom_id(i)),
    scrollIntoView(options) {seen.push([this.id || read(ex.ex_text(i)),options]);},
    scrollBy(options) {seen.push([this.id,options]);},
  }}));
  const doc={
    getElementById:id=>items.find(item=>item.el.id===id)?.el,
    dispatchEvent(event) {
      assert.equal(event.type,'exact-command');
      const {kind,args}=event.detail;
      seen.push([kind,args]);
    },
  };
  return function tap(id) {
    assert.equal(ex.ex_press(items.findIndex((_,i)=>read(ex.ex_id(i))===id)),1);
    deliverCommands(ex,read,doc,items);
    assert.equal(read(ex.ex_effect_kind()),'');
    return seen.splice(0);
  };
}
const tap=await commands('../semantics/corpus/actions/scroll-into-view.contract');
const end=['c',{block:'end',inline:'nearest',behavior:'auto'}];
const nearest=['go',{block:'nearest',inline:undefined,behavior:undefined}];
assert.deepEqual(tap('go'),[end]);
assert.deepEqual(tap('element'),[nearest]);
for (let pass=0;pass<2;pass++) {
  assert.deepEqual(tap('mixed'),[
    ['copyText',{text:'before'}],
    ['a',{block:'start',inline:'nearest',behavior:'auto'}],
    nearest,end,['copyText',{text:'after'}],
  ]);
}
console.log('scrollIntoView: Wasm row and element dispatch, ordering and repeat passed');
const scroll=await commands('tests/scroll-keys.contract');
assert.deepEqual(scroll('wrong'),[]);
assert.deepEqual(scroll('right').map(([label])=>label),['str:0','num:0','bool:true','true:true']);
console.log('scrollIntoView: string, number, boolean and enclosing row key types passed');
