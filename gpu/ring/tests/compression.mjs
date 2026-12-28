import assert from 'node:assert/strict';
import { readdir, writeFile } from 'node:fs/promises';
import { homedir } from 'node:os';
import { join } from 'node:path';
import { sizes } from '../build.mjs';
/** The most gzip bytes the ring's files may take, with every optional part. README.md gives the reason. */
export const byteBound=43500;
export async function compression(directory=join(homedir(),'.bun','bin')) {
  const names=await readdir(directory).catch(error=>{if(error.code==='ENOENT')return [];throw error;});
  const binaries=[...new Set([process.execPath,...names.filter(name=>/^bun(?:-\d[\d.]*)?$/.test(name)).map(name=>join(directory,name))])];
  const versions=new Map();
  for(const binary of binaries){
    const p=Bun.spawn([binary,import.meta.path,'--one'],{stdout:'pipe',stderr:'pipe'});
    const [out,err,status]=await Promise.all([new Response(p.stdout).text(),new Response(p.stderr).text(),p.exited]);
    assert.equal(status,0,err);const result=JSON.parse(out);versions.set(result.version,result);
  }
  const readings=[...versions.values()],totals=readings.map(r=>r.ring);
  const maximum=Math.max(...totals),minimum=Math.min(...totals);
  assert(maximum<=byteBound,'gzip threshold across installed Bun versions');
  return {compressor:'Bun node:zlib gzipSync defaults',readings,maximum,minimum,spread:maximum-minimum,bound:byteBound,margin:byteBound-maximum};
}
if(import.meta.main){
  if(process.argv.includes('--one')){
    const files=await sizes();console.log(JSON.stringify({version:Bun.version,ring:files.ring.reduce((n,f)=>n+f.gzip,0),web:files.web.reduce((n,f)=>n+f.gzip,0),files}));
  }else{
    const result=await compression();if(process.argv.includes('--record'))await writeFile('gpu/ring/compression-fix2.json',JSON.stringify(result,null,2));console.log(JSON.stringify(result));
  }
}
