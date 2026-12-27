// The Web host reads text as byte spans. Its input channel, authored
// identifiers and route operations still require terminated strings.
import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { readFileSync } from 'node:fs';
import { binding, describe } from '../web/props.js';

execFileSync('make',['-s','web','APP=../semantics/corpus/routes/location-values.contract'],{stdio:'inherit'});
const {instance:{exports:ex}}=await WebAssembly.instantiate(readFileSync('build/app.wasm'));
const {read,write}=binding(ex);
ex.ex_init();
const ids=Array.from({length:ex.ex_count()},(_,i)=>read(ex.ex_id(i)));
const tap=id=>assert.equal(ex.ex_press(ids.indexOf(id)),1);
const text=id=>describe(ex,read,ids.indexOf(id)).text;
const go=url=>assert.equal(ex.ex_go(write(url)),1);

tap('names');
assert.equal(text('name'),'item');
assert.equal(text('capture'),'value');
assert.equal(text('query'),'text');
tap('controls');
assert.equal(text('capture'),'\x01');
assert.equal(text('query'),'\0\x7f');
const query=ids.indexOf('query');
assert.equal(ex.ex_text_length(query),2);
assert.deepEqual(Array.from(new Uint8Array(ex.memory.buffer,ex.ex_text(query),3)),[0,127,0]);

// A NUL in a key cannot turn it into a prefix alias. Match the whole key.
go('/item/a%00b?Mixed+Key%00x=wrong&Mixed+Key=ok%00%E2%82%AC');
assert.equal(text('capture'),'a\0b');
assert.equal(text('query'),'ok\0€');
assert.equal(ex.ex_text_length(query),6);
go('/item/%EF%BB%BFbom?Mixed+Key=%EF%BB%BF');
assert.equal(text('capture'),'\ufeffbom');
assert.equal(text('query'),'\ufeff');
go('/item/%C3%28?Mixed+Key=%F0%9F%00%EF%BF%BD');
assert.equal(text('capture'),'\ufffd(');
assert.equal(text('query'),'\ufffd\0\ufffd');
go('/item/%ff%fe?Mixed+Key=%ZZ');
assert.equal(text('capture'),'\ufffd\ufffd');
assert.equal(text('query'),'%ZZ');

tap('missing');
assert.equal(text('name'),'notfound');
assert.equal(text('url'),'/unknown/page?Mixed%20Key=text');
tap('long');
const part='x'.repeat(512);
assert.equal(text('capture'),part);
assert.equal(text('query'),part);
assert.equal(text('url'),'/item/'+part+'?Mixed%20Key='+part);
assert.equal(write('/item/a\0evil'),0);
assert.equal(write('/item/'+part+part),0);
console.log('location values: decoded bytes, matching, invalid UTF-8 and long captures passed');
