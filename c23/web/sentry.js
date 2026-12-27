// This example only submits envelopes built by the C runtime to the
// repository's development collector. The endpoint is not configurable.
const url='http://127.0.0.1:48761/api/1/envelope/?sentry_key=public&sentry_version=7';

export function sentry(ex,read,write,refresh) {
  const active=new Map();
  async function send(i,token) {
    let ok=false;
    const ctrl=new AbortController();
    const timeout=setTimeout(()=>ctrl.abort(),15000);
    try {
      const random=crypto.getRandomValues(new Uint8Array(16));
      const id=Array.from(random,n=>n.toString(16).padStart(2,'0')).join('');
      const body=read(ex.ex_report_envelope(i,token,write(id),Date.now()));
      if (body) {
        const reply=await fetch(url,{
          method:'POST',body,signal:ctrl.signal,headers:{'Content-Type':'text/plain'},
          cache:'no-store',credentials:'omit',redirect:'error',referrerPolicy:'no-referrer',
        });
        ok=reply.ok;
      }
    } catch {
      // Network failures follow the same contract path as non-2xx replies.
    } finally {
      clearTimeout(timeout);
      ctrl.abort();
    }
    if (active.get(i)!==token) return;
    active.delete(i);
    if (ex.ex_report_finish(i,token,+ok)) refresh();
  }
  return ()=>{
    for (let i=0;i<ex.ex_service_count();i++) {
      const token=ex.ex_service_token(i);
      if (token<=0 || active.get(i)===token) continue;
      active.set(i,token);
      if (read(ex.ex_service_name(i))==='startReporting') {
        if (ex.ex_report_start(i,token,Math.floor(performance.timeOrigin))) queueMicrotask(refresh);
      } else send(i,token);
    }
  };
}
