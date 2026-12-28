// The publication server runs this script with a recording fetch and
// the requested address. The browser passes the same Wasm instance and
// in-flight GETs on to the host, including delayed or unanswered reads.
function launch(encoded,binding) {
  const bytes=Uint8Array.from(atob(encoded),c=>c.charCodeAt(0));
  const ex=new WebAssembly.Instance(new WebAssembly.Module(bytes)).exports;
  const {read,write}=binding(ex);
  ex.ex_init();
  if (/^https?:$/.test(location.protocol)) {
    const path=(location.pathname.endsWith('/index.html') ? '/' : location.pathname)+location.search+location.hash;
    const ptr=path!=='/' && write(path);
    if (ptr) ex.ex_go(ptr);
  }
  const requests=new Map();
  document.body.exactOpening={ex,requests};
  // A restored session must ask for fresh data, even when the server
  // has included a matching answer in the new document.
  document.body.exactLaunchScript=globalThis.performance?.getEntriesByType('navigation')[0]?.type!=='reload';
  for (let i=0;i<ex.ex_request_count();i++) {
    const token=ex.ex_request_token(i);
    if (token<=0 || read(ex.ex_request_method(i))!=='GET' ||
        (ex.ex_request_header && read(ex.ex_request_header(i,0,0)))) continue;
    let url;
    try { url=new URL(read(ex.ex_request_url(i))); } catch { continue; }
    const local=url.protocol==='http:' && url.hostname==='127.0.0.1' &&
      location.protocol==='http:' && location.hostname==='127.0.0.1';
    if (url.username || url.password || (!local && url.protocol!=='https:')) continue;
    const controller=new AbortController();
    const response=fetch(url.href,{method:'GET',headers:{Accept:'application/json'},signal:controller.signal,
      redirect:'error',credentials:'omit',cache:'no-store',referrerPolicy:'no-referrer'}).catch(()=>null);
    requests.set(i,{token,url:url.href,controller,response,started:Date.now()});
  }
  delete document.body.exactLaunchScript;
}

export function openingScript(wasm,binding) {
  return '<script data-exact-route-requests>('+launch+')("'+wasm.toString('base64')+'",'+binding+');</script>';
}
