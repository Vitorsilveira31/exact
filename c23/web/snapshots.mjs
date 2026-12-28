// Only read explicit sibling JSON files for GETs the model actually
// requests. Never fetch an undeclared source during publication.
import {lstatSync,readFileSync} from 'node:fs';
import {join} from 'node:path';

export function localSnapshots(ex,read,dir,web,limit) {
  const {snapshots,url_states:states=[]}=web;
  if (!ex.ex_snapshot || !snapshots || Array.isArray(snapshots) ||
      typeof snapshots!=='object' || !Array.isArray(states))
    throw Error('Invalid Web snapshot configuration');
  const paths=['/'];
  if (ex.ex_snapshot_path) {
    for (let i=0;;++i) {
      const ptr=ex.ex_snapshot_path(i);
      if (!ptr) break;
      const path=read(ptr);
      if (path && !path.includes(':')) paths.push(path);
    }
  }
  const urls=[...new Set([...paths,...states])];
  for (const url of urls) {
    if (typeof url!=='string' || !/^\/(?:[\w-]+(?:\/[\w-]+)*)?(?:\?[^#\s]+)?$/.test(url))
      throw Error('Invalid snapshot URL state');
  }
  function settle() {
    const seen=new Set();
    for (;;) {
      let work=false;
      for (let i=0; i<ex.ex_request_count(); ++i) {
        const token=ex.ex_request_token(i);
        if (token<=0) continue;
        const url=read(ex.ex_request_url(i));
        if (read(ex.ex_request_method(i))!=='GET' || !Object.hasOwn(snapshots,url))
          throw Error('Missing local Web snapshot for request '+i);
        const key=i+':'+url;
        if (seen.has(key)) throw Error('Cyclic snapshot request');
        seen.add(key);
        const file=snapshots[url];
        if (typeof file!=='string' || !/^[\w-][\w.-]*\.json$/.test(file))
          throw Error('A snapshot must be a sibling JSON file');
        const path=join(dir,file);
        const stat=lstatSync(path,{throwIfNoEntry:false});
        if (!stat?.isFile() || stat.size>limit) throw Error('Missing or invalid snapshot '+file);
        const bytes=readFileSync(path);
        if (bytes.length>limit) throw Error('Oversized snapshot '+file);
        const buffer=ex.ex_response_buffer();
        new Uint8Array(ex.memory.buffer,buffer,bytes.length).set(bytes);
        if (!ex.ex_snapshot(i,token,buffer,bytes.length)) throw Error('Invalid snapshot response '+file);
        work=true;
      }
      if (!work) return;
    }
  }
  return {urls,settle};
}
