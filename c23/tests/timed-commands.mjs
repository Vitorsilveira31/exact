// Consume published data only. These cases do not use audio assets, a
// MIDI device, a browser or any permission API.
import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { readFileSync } from 'node:fs';
import { binding } from '../web/props.js';

async function fixture(name) {
  const app='../semantics/corpus/actions/'+name+'.contract';
  execFileSync('make',['-s','web','APP='+app],{stdio:'inherit'});
  const {instance:{exports:ex}}=await WebAssembly.instantiate(readFileSync('build/app.wasm'));
  const {read}=binding(ex);
  ex.ex_init();
  const ids=Array.from({length:ex.ex_count()},(_,i)=>read(ex.ex_id(i)));
  const n=()=>read(ex.ex_text(ids.indexOf('n')));
  function tap(id,accepted=1) {
    const before=n();
    assert.equal(ex.ex_press(ids.indexOf(id)),accepted);
    if (!accepted) assert.equal(n(),before);
    const queue=[];
    for (let kind; (kind=read(ex.ex_effect_kind()));) {
      queue.push([kind,JSON.parse(read(ex.ex_effect_args()))]);
      ex.ex_effect_pop();
    }
    return queue;
  }
  return {tap,ex,read,n};
}

{
  const {tap,ex}=await fixture('play-sound');
  ex.ex_set_time(17);
  const defaults={src:'assets/tick.wav',at:null,gain:null,group:null,playbackRate:null,pan:null};
  assert.deepEqual(tap('broken',0),[]);
  assert.deepEqual(tap('tick'),[
    ['playSound',defaults],
    ['playSound',{...defaults,at:117,gain:0.5,group:'hat'}],
    ['playSound',{...defaults,playbackRate:2,pan:-0.5}],
  ]);
  assert.deepEqual(tap('stop'),[['stopSounds',{group:'hat'}],['stopSounds',{group:null}]]);
}
{
  const {tap,ex}=await fixture('send-midi');
  ex.ex_set_time(25);
  assert.deepEqual(tap('broken',0),[]);
  assert.deepEqual(tap('send'),[
    ['requestMIDIAccess',{}],
    ['sendMIDI',{output:'synth',data:[144,60,100],at:null}],
    ['sendMIDI',{output:'synth',data:[128,60,0],at:275}],
  ]);
}
{
  const {tap,ex,read,n}=await fixture('set-mode/app');
  const color=()=>read(ex.ex_token_value(0,0,1));
  const before=['copyText',{text:'before'}], after=['copyText',{text:'after'}];
  assert.equal(color(),'#000000');
  assert.deepEqual(tap('dim'),[before,after]);
  assert.equal(color(),'#15202b');
  assert.deepEqual(tap('black'),[]);
  assert.equal(color(),'#000000');
  assert.deepEqual(tap('mixed'),[
    before,
    ['sendMIDI',{output:'out',data:[144,60,100],at:null}],
    ['stopSounds',{group:null}],
    after,
  ]);
  assert.equal(n(),'111');
  assert.equal(color(),'#15202b');
}
console.log('timed commands: ordered arguments, clock, rollback and theme updates passed');
