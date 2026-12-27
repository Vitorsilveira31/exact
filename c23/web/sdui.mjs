// Keep the app's own setup functions, SurfaceHost, patcher and chart.
// Redirect its transport to explicit local dependencies for this single bundle.
import { readFileSync } from 'node:fs';
import { resolve } from 'node:path';
import { createHash } from 'node:crypto';

const dir='../apps/sdui-demo/web/';
const mode=process.env.SDUI_BACKEND || 'local';
if (!['local','server'].includes(mode)) throw Error('SDUI_BACKEND must be local or server');
export const connected=mode==='server';
export const demoCss=readFileSync(dir+'demo.css','utf8');
function client() {
  let source=readFileSync(dir+'demo-client.mjs','utf8');
  function change(find,replacement) {
    if (!source.includes(find)) throw Error('Unexpected SDUI client, missing '+find);
    source=source.replaceAll(find,replacement);
  }
  if (connected) {
    // Keep the client's native fetch, stream subscriptions and lifecycle.
    change('let metaCache = null;', 'export function start() { let metaCache = null;');
    return source+'\n}';
  }
  change('let metaCache = null;', 'export function start(fetch, pathName, artifact) { let metaCache = null;');
  change('window.location.pathname','pathName()');
  change('    islands,','    fetch, islands,');
  change('    arenaId:','    fetch, arenaId:');
  change('    pushUrl: `/api/stream?section=${encodeURIComponent(section)}`,','');
  change('      ctrl.subscribePush(`/api/stream?section=${encodeURIComponent(section)}`);','');
  change('        src: `${meta.sandboxOrigin}/artifact/pendulum`,','        srcdoc: artifact,');
  return source+'\n}';
}
export const demoPlugin={
  name:'exact-local-sdui',
  setup(build) {
    build.onResolve({filter:/^exact-sdui\//},({path})=>{
      const name=path.slice('exact-sdui/'.length);
      if (name==='client') return {path:resolve(dir+'demo-client.mjs')};
      const root=name==='chart'?'../web/src/sdui':'../web/sdui/src';
      return {path:resolve(root,name+'.mjs')};
    });
    build.onLoad({filter:/\/demo-client\.mjs$/},()=>({loader:'js',contents:client()}));
  },
};

export function artifactHash(ex) {
  const html=new TextDecoder().decode(new Uint8Array(ex.memory.buffer,ex.ex_demo_data(4),ex.ex_demo_size(4)));
  const scripts=[...html.matchAll(/<script>([\s\S]*?)<\/script>/g)];
  if (scripts.length!==1) throw Error('Unexpected pendulum artifact');
  return createHash('sha256').update(scripts[0][1].replaceAll('\r\n','\n')).digest('base64');
}
