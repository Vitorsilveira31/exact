// Keep window names opaque. The Rust publisher uses the FNV-1a digest
// of the UTF-8 entity key, or the route name for a single-window policy.
function targetName(name,target,single,identity) {
  let key=single?'exact:route:'+name:'exact:entity:'+name+':'+target.pathname;
  if (!single && identity && target.search) {
    const values=new Map();
    for (const pair of target.search.slice(1).split('&')) {
      const mark=pair.indexOf('=');
      if (mark<0) continue;
      try {
        values.set(decodeURIComponent(pair.slice(0,mark)),decodeURIComponent(pair.slice(mark+1)));
      } catch { /* An invalid percent escape cannot identify a visit. */ }
    }
    const encode=s=>encodeURIComponent(s).replace(/[!'()*]/g,c=>'%'+c.charCodeAt(0).toString(16).toUpperCase());
    const kept=Object.keys(identity).sort().filter(k=>values.has(k) && values.get(k)!==identity[k]);
    if (kept.length) key+='?'+kept.map(k=>encode(k)+'='+encode(values.get(k))).join('&');
  }
  let hash=0xcbf29ce484222325n;
  for (const byte of new TextEncoder().encode(key))
    hash=BigInt.asUintN(64,(hash^BigInt(byte))*0x100000001b3n);
  return 'exact_'+hash.toString(16).padStart(16,'0');
}

const windows=new WeakMap();
export function openRoute(owner,{url,name,reuse,single,identity}) {
  const target=new URL(url,owner.location.href);
  if (target.origin!==owner.location.origin || !url.startsWith('/') || url.startsWith('//')) return;
  if (!reuse) {
    owner.open(url,'_blank','noopener');
    return;
  }
  let held=windows.get(owner);
  if (!held) windows.set(owner,held=new Map());
  for (const [key,child] of held) if (child.closed) held.delete(key);
  const key=targetName(name,target,single,identity);
  const child=held.get(key);
  if (child) {
    try {
      child.focus();
      if (child.location.pathname+child.location.search!==target.pathname+target.search)
        child.location.assign(url);
      return;
    } catch {
      // A previously opened window may now belong to another origin.
      held.delete(key);
    }
  }
  const opened=owner.open(url,key);
  if (opened) {
    held.set(key,opened);
    opened.focus();
  }
}
