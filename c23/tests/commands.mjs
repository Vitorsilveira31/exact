// Exercise the real command stream from Wasm with a local presentation
// adapter. No window, clipboard, permission or network API is invoked.
import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { readFileSync } from 'node:fs';
import { deliverCommands } from '../web/commands.js';
import { binding } from '../web/props.js';

execFileSync('make',['-s','web','APP=../semantics/corpus/actions/commands.contract'],{stdio:'inherit'});
const {instance:{exports:ex}} = await WebAssembly.instantiate(readFileSync('build/app.wasm'));
const {read} = binding(ex);
ex.ex_init();
const ids = Array.from({length:ex.ex_count()}, (_,i)=>read(ex.ex_id(i)));
const tap = id => ex.ex_press(ids.indexOf(id));
const value = () => read(ex.ex_text(ids.indexOf('n')));
const seen = [];
const note = (...args) => seen.push([value(),...args]);
const field = {
  id:'field',
  focus() {doc.activeElement=this; note('focus',this.id);},
  blur() {doc.activeElement=doc.body; note('blur',this.id);},
};
const doc = {
  activeElement:null, body:{contains:node=>node===field},
  getElementById:id=>id===field.id ? field : null,
  defaultView:{focus() {note('window');}},
  documentElement:{style:{set colorScheme(s) {note('scheme',s);}}},
  dispatchEvent(event) {
    assert.equal(event.type,'exact-command');
    const {kind,args}=event.detail;
    note(kind,args);
  },
};
const publish = () => deliverCommands(ex,read,doc);
assert.equal(tap('presentation'),1);
assert.equal(value(),'2');
assert.deepEqual(seen,[]);
publish();
assert.deepEqual(seen,[
  ['2','focus','field'], ['2','blur','field'], ['2','window'],
  ['2','scheme','dark'], ['2','copyText',{text:'copied'}],
  ['2','haptic',{kind:'selection'}], ['2','scheme',''],
]);
seen.length=0;
assert.equal(tap('broken'),0);
publish();
assert.equal(value(),'2');
assert.deepEqual(seen,[]);
assert.equal(tap('copy'),1);
publish();
publish();
assert.deepEqual(seen,[['2','copyText',{text:'n is 2'}],['2','haptic',{kind:'success'}]]);
console.log('commands: Wasm presentation, focus, blur and rollback passed');
