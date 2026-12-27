// This example only submits envelopes built by the C runtime to the
// repository's development collector. The endpoint is not configurable.
const url='http://127.0.0.1:48761/api/1/envelope/?sentry_key=public&sentry_version=7';

function eventId() {
  if (typeof crypto.randomUUID === 'function') {
    try { return crypto.randomUUID().replaceAll('-', ''); } catch { /* Try random bytes below. */ }
  }
  const bytes = crypto.getRandomValues(new Uint8Array(16));
  bytes[6] = (bytes[6] & 15) | 64;
  bytes[8] = (bytes[8] & 63) | 128;
  return Array.from(bytes, n => n.toString(16).padStart(2, '0')).join('');
}

export function sentry(ex,read,write,refresh) {
  const active=new Map();
  async function deliver(body) {
    const ctrl=new AbortController();
    const timeout=setTimeout(()=>ctrl.abort(),15000);
    try {
      const reply=await fetch(url,{
        method:'POST',body,signal:ctrl.signal,headers:{'Content-Type':'text/plain'},
        cache:'no-store',credentials:'omit',redirect:'error',referrerPolicy:'no-referrer',
      });
      if (!reply.ok) console.warn('The local reporter rejected the envelope',reply.status);
    } catch {
      console.warn('The local reporter could not be reached.');
    } finally {
      clearTimeout(timeout);
      ctrl.abort();
    }
  }
  function send(i,token) {
    let body='';
    try {
      body=read(ex.ex_report_envelope(i,token,write(eventId()),Date.now()));
    } catch { /* Entropy unavailable. Report a capture failure to the app. */ }
    // The Web reporter returns a receipt as soon as it captures the
    // event. A later transport failure cannot invalidate that receipt.
    if (body) void deliver(body);
    queueMicrotask(()=>{
      if (active.get(i)!==token) return;
      active.delete(i);
      if (ex.ex_report_finish(i,token,+!!body)) refresh();
    });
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
