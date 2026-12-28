// Use the upstream Web publisher's binary64 kernels as the reference.
import {execFileSync} from 'node:child_process';
import {readFileSync,mkdirSync,writeFileSync} from 'node:fs';
import assert from 'node:assert/strict';

const names=['sqrt','cbrt','atan2','exp','log','pow'];
const js=['math-high','exp-kernel',...names.slice(1)]
  .map(name=>readFileSync('../web/src/'+name+'.js','utf8')).join('\n');
const reference=new Function(js+'\nreturn [Math.sqrt,$cbrt,$atan2,$exp,$log,$pow]')();
const dir='build/real-math';
mkdirSync(dir,{recursive:true});
execFileSync('make',['-s','build/contract'],{stdio:'inherit'});
writeFileSync(dir+'/app.h',execFileSync('build/contract',
  ['--web','../engine/core-link/tests/fixtures/products/calls.contract']));
execFileSync(process.env.HOSTCC||'cc',['-std=c23','-Wall','-Wextra','-Werror','-O2','-I'+dir,
  'tests/real-math.c','-lm','-o',dir+'/check'],{stdio:'inherit'});

const input=[];
const edge=[0,-0,1,-1,.25,.5,-.5,1.5,2,3,4,8,9,27,1-2**-53,1+2**-52,-2,-3,Math.PI,
  2**32,2**52,2**53,-(2**53),2**64,Number.MIN_VALUE,-Number.MIN_VALUE,2**-1022,Number.MAX_VALUE,
  -Number.MAX_VALUE,Infinity,-Infinity,NaN,709.782712893384,-745.1332191019411];
for (const x of edge) for (const y of edge) input.push(x,y);
let seed=81509;
function next(){seed=(Math.imul(seed,1664525)+1013904223)>>>0;return seed;}
const bits=new DataView(new ArrayBuffer(8));
function random(){
  bits.setUint32(0,next());
  bits.setUint32(4,next());
  return bits.getFloat64(0);
}
for(let i=0;i<2500;i++) input.push(random(),random(),(next()/2**32-.5)*1500,next()/2**25-64,
                                    next()/2**29,next()/2**24-128);
const output=execFileSync(dir+'/check',{input:Buffer.from(new Float64Array(input).buffer),maxBuffer:2**20});
assert.equal(output.length,input.length*24);
const actual=new Float64Array(output.buffer,output.byteOffset,output.byteLength/8);
for(let i=0,k=0;i<input.length;i+=2){
  const x=input[i],y=input[i+1];
  for(const [j,expected] of reference.entries()){
    assert.equal(actual[k++],expected(x,y),names[j]+'('+x+','+y+')');
  }
}
console.log('PASS '+actual.length+' binary64 comparisons including signed zero');
