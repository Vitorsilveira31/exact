// Compile the statically imported exports into the browser bundle. Neither
// the input URL nor the response data can select an arbitrary module path.
import {readFileSync,realpathSync} from 'node:fs';
import {dirname,join,sep} from 'node:path';

function localFile(root,pkg) {
  if (!/^[A-Za-z0-9_-]+$/.test(pkg)) throw Error('Invalid local package name');
  const base=realpathSync(root)+sep;
  const file=realpathSync(join(base,'modules',pkg,'web/index.mjs'));
  if (!file.startsWith(base)) throw Error('Local module outside app');
  return file;
}

export function viewPlugin(root,pkg) {
  const path=localFile(root,pkg);
  return {name:pkg,setup(build) {
    build.onResolve({filter:new RegExp('^local/'+pkg+'$')},()=>({path}));
  }};
}

export function readPlugin(root, reads) {
  const imports=reads.map(([pkg,method],i)=>{
    if (!/^[A-Za-z_][A-Za-z0-9_-]*$/.test(method))
      throw Error('Invalid local read name');
    const file=localFile(root,pkg);
    return 'import {'+JSON.stringify(method)+' as read'+i+'} from '+JSON.stringify(file)+';';
  });
  const table='const localFunctions=['+reads.map((_,i)=>'read'+i).join(',')+'];';
  return {name:'local-reads',setup(build) {
    build.onLoad({filter:/\/web\/requests\.js$/},({path})=>{
      if (path!==join(import.meta.dir,'requests.js')) return;
      return {loader:'js',resolveDir:dirname(path),
        contents:[...imports,table,readFileSync(path,'utf8')].join('\n')};
    });
  }};
}
