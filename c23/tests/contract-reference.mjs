// Check each original root with the optional upstream CLI in a throwaway
// directory. The framework locates app.json and imports relative to that
// file. Do not borrow an app.ts, a renderer or any provider from the examples.
import {copyFileSync,mkdtempSync,rmSync,writeFileSync} from 'node:fs';
import {spawnSync} from 'node:child_process';
import {tmpdir} from 'node:os';
import {join,resolve,dirname} from 'node:path';

export function checkWeb(executable,app) {
  const dir=mkdtempSync(join(tmpdir(),'exact-contract-'));
  try {
    const appInfo={id:'dev.exact.fixture',name:'Fixture'};
    writeFileSync(join(dir,'app.json'),JSON.stringify({app:appInfo}));
    copyFileSync(app,join(dir,'app.contract'));
    if (app.endsWith('/use/app.contract')) copyFileSync(join(dirname(app),'row.contract'),join(dir,'row.contract'));
    const cli=executable.includes('/') ? resolve(executable) : executable;
    const result=spawnSync(cli,['check','web','app.contract'],{cwd:dir,encoding:'utf8'});
    if (result.error) throw result.error;
    if (result.status===0) return true;
    const diagnostic=result.stderr+result.stdout;
    if (result.status===1 && /error\[web\.|\[analyze-root-props\]/.test(diagnostic)) return false;
    throw Error(app+' unexpected Rust result: '+diagnostic.slice(0,320));
  } finally {
    rmSync(dir,{recursive:true,force:true});
  }
}
