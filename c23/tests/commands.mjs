// Exercise the real command stream from Wasm with a local presentation
// adapter. No window, clipboard, permission or network API is invoked.
import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { readFileSync } from 'node:fs';
import { deliverCommands, focusTarget } from '../web/commands.js';
import { binding } from '../web/props.js';

const app='../semantics/corpus/actions/commands.contract';
// This corpus exercises window focus in a test adapter. Both Web
// publishers refuse focus() without an element ID. Build only the
// platform-neutral Wasm for delivery, and check the Web refusal separately.
execFileSync('make',['-s','build/app.wasm','contract_flags=','APP='+app],{stdio:'inherit'});
assert.throws(()=>execFileSync('build/contract',['--web',app],{stdio:'pipe'}),
  error=>error.status===1 && error.stderr.toString().includes('browser Command focus needs one element id'));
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

// The Web command target must belong to this app and be unambiguous.
function checkTargets(items,expected,row) {
  const calls=[];
  const el={id:'entry',focus:()=>calls.push('focus'),scrollIntoView:()=>calls.push('scroll')};
  const doc={getElementById:()=>el};
  const nodes=items?.(el,calls);
  const queue=[['focus',{id:'entry'}],['scrollIntoView',{id:'entry'}],
    ['scrollIntoView',{id:'entry',key:0,row}]];
  const host={
    ex_effect_kind:()=>queue[0]?.[0],
    ex_effect_args:()=>JSON.stringify(queue[0][1]),
    ex_effect_pop:()=>queue.shift(),
    ex_visible:i=>!nodes[i].hidden,
    ex_tag:()=>'list',
    ex_row_key_type:()=>2,
    ex_row_key:i=>String(i),
  };
  deliverCommands(host,s=>s,doc,nodes);
  assert.deepEqual(calls,expected);
  if (nodes) {
    calls.length=0;
    focusTarget(host,s=>s,doc,nodes,'entry');
    assert.deepEqual(calls,expected.filter(call=>call==='focus'));
  }
}
const direct=['focus','scroll'];
const targets=(el,calls)=>({el,list:{reveal:()=>calls.push('row')}});
checkTargets(undefined,direct);
checkTargets(()=>[],[]);
checkTargets((el,calls)=>[targets(el,calls)],[...direct,'row']);
checkTargets(()=>[{el:{id:'other'}}],[]);
checkTargets((el,calls)=>[{...targets(el,calls),covered:true}],[]);
checkTargets((el,calls)=>[targets(el,calls),targets({...el},calls)],[]);
checkTargets((el,calls)=>[targets(el,calls),targets({...el},calls)],['row'],1);
checkTargets((el,calls)=>[{el:{...el},hidden:true},targets(el,calls)],[...direct,'row']);
checkTargets((el,calls)=>[
  targets({...el,closest:selector=>selector==='[data-route-frame][inert]'},calls),targets(el,calls),
],[...direct,'row']);
for (const blocked of [
  {isConnected:false},
  {parentElement:{isConnected:false}},
  {getAttribute:key=>key==='aria-hidden'?'true':null},
  {parentElement:{hasAttribute:key=>key==='inert'}},
]) checkTargets((el,calls)=>[targets(Object.assign(el,blocked),calls)],[]);
checkTargets(el=>[{el:{id:'list',querySelectorAll:()=>[el]},list:{}}],direct);
