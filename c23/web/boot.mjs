// Only load the trusted upstream helper for modules that actually import
// it. The browser and the publication host use the same Intl lookup.
import {readFileSync} from 'node:fs';
import {binding} from './props.js';

let source,offsetAt;
export function offsetSource(module) {
  const required=WebAssembly.Module.imports(module).some(
    i=>i.module==='exact' && i.name==='utcOffsetAt');
  if (!required) return '';
  return source??=readFileSync(new URL('../../web/src/utc-offset-at.js',import.meta.url),'utf8');
}
export function bootWeb(bytes) {
  const module=bytes instanceof WebAssembly.Module ? bytes : new WebAssembly.Module(bytes);
  const helper=offsetSource(module);
  if (!helper) return new WebAssembly.Instance(module).exports;
  offsetAt??=new Function(helper+'\nreturn $utcOffsetAt;')();
  const ex=new WebAssembly.Instance(module,{
    exact:{utcOffsetAt:(ms,p)=>offsetAt(ms,read(p)) ?? NaN}
  }).exports;
  const {read}=binding(ex);
  return ex;
}
