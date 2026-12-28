// Check each original root with the optional upstream CLI in a throwaway
// directory. The framework locates app.json and imports relative to that
// file. Do not borrow an app.ts, a renderer or any provider from the examples.
import {copyFileSync,mkdtempSync,readdirSync,readFileSync,rmSync,writeFileSync} from 'node:fs';
import {spawnSync} from 'node:child_process';
import {tmpdir} from 'node:os';
import {join,resolve,dirname} from 'node:path';

// Motion and route runtimes load generated siblings of index.html.
export function publishedWeb(output) {
  const assets=new Map();
  for (const file of readdirSync(output,{recursive:true})) {
    if (!/^(?:[\w.-]+\/)*[\w.-]+\.(?:m?js|wasm)$/.test(file)) continue;
    const contentType=file.endsWith('.wasm')?'application/wasm':'text/javascript';
    assets.set('/'+file,{contentType,body:readFileSync(join(output,file))});
  }
  return {accepted:true,html:readFileSync(join(output,'index.html')),assets};
}

export function checkWeb(executable,app,publish=false,compiler=null,verify=null) {
  const dir=mkdtempSync(join(tmpdir(),'exact-contract-'));
  try {
    const appInfo={id:'dev.exact.fixture',name:'Fixture'};
    writeFileSync(join(dir,'app.json'),JSON.stringify({app:appInfo}));
    copyFileSync(app,join(dir,'app.contract'));
    // Only the paired browser test includes the fixture's own design.
    // The standalone survey intentionally checks the Contract in isolation.
    if (!compiler && publish && (app.endsWith('/mode-viewport/app.contract') ||
        app.endsWith('/length-alias/app.contract')))
      copyFileSync(join(dirname(app),'app.forma'),join(dir,'app.forma'));
    if (app.endsWith('/contract/corpus/use/app.contract'))
      copyFileSync(join(dirname(app),'row.contract'),join(dir,'row.contract'));
    const cli=executable.includes('/') ? resolve(executable) : executable;
    const result=spawnSync(cli,['check','web','app.contract'],{cwd:dir,encoding:'utf8'});
    if (result.error) throw result.error;
    if (compiler) {
      const code=(result.stderr+result.stdout).match(/error\[([\w.-]+)\]/)?.[1];
      if (result.status!==0 && !(result.status===1 && code))
        throw Error(app+' unexpected Rust result: '+(result.stderr+result.stdout).slice(0,320));
      const checked=spawnSync(resolve(compiler),['--check','web','app.contract'],{cwd:dir,encoding:'utf8'});
      if (checked.error) throw checked.error;
      if (checked.stdout || checked.status!==result.status ||
          (checked.status===1 && !/\.contract:\d+: /.test(checked.stderr)))
        throw Error(app+' check mismatch: Rust '+(code || result.status)+', C23 '+
          checked.status+' '+(checked.stderr+checked.stdout).slice(0,320));
      const header=spawnSync(resolve(compiler),['--target','web','app.contract'],
        {cwd:dir,encoding:'utf8',stdio:['ignore','ignore','pipe']});
      if (header.error) throw header.error;
      const first=header.stderr.trim().split('\n')[0];
      if (header.status!==0 && !(header.status===1 && /\.contract:\d+: /.test(first)))
        throw Error(app+' unexpected C23 result: '+first);
      if (verify && !result.status && !header.status) verify(join(dir,'app.contract'),app);
      return {rust:result.status===0 ? null : code,c:header.status===0 ? null : first};
    }
    if (result.status===0) {
      if (!publish) return {accepted:true};
      const output=join(dir,'public');
      const build=spawnSync(cli,['--static-web','build',dir,'--out',output],{cwd:dir,encoding:'utf8'});
      if (build.error) throw build.error;
      if (build.status!==0) throw Error(app+' Rust publish failed: '+(build.stderr+build.stdout).slice(0,320));
      return publishedWeb(output);
    }
    const diagnostic=result.stderr+result.stdout;
    if (result.status===1 && /error\[web\.|\[analyze-root-props\]/.test(diagnostic)) return {accepted:false};
    throw Error(app+' unexpected Rust result: '+diagnostic.slice(0,320));
  } finally {
    rmSync(dir,{recursive:true,force:true});
  }
}
