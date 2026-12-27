// Shell generation and the boot audit instantiate the same optional Intl
// import as a browser. The standalone document embeds the upstream source.
import {readFileSync} from 'node:fs';
import {binding} from './props.js';

export const offsetSource=readFileSync('../web/src/utc-offset-at.js','utf8');
const source=Buffer.from(offsetSource+'\nexport default $utcOffsetAt;').toString('base64');
const {default:offsetAt}=await import('data:text/javascript;base64,'+source);
export function bootWeb(bytes) {
  const module=new WebAssembly.Module(bytes);
  const ex=new WebAssembly.Instance(module,{
    exact:{utcOffsetAt:(ms,p)=>offsetAt(ms,read(p)) ?? NaN}
  }).exports;
  const {read}=binding(ex);
  return ex;
}
