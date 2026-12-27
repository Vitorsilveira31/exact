import {start} from 'exact-sdui/client';

export function showcase(ex,read) {
  if (SDUI_SERVER) return start();
  const bytes=i=>new Uint8Array(ex.memory.buffer,ex.ex_demo_data(i),ex.ex_demo_size(i)).slice();
  const text=i=>new TextDecoder().decode(bytes(i));
  const path=()=>read(ex.ex_location()).split(/[?#]/)[0];
  // Same Response interface as the original SurfaceHost. There is deliberately
  // no fallback to window.fetch or to a remote service.
  async function local(target,options={}) {
    options.signal?.throwIfAborted();
    const url=new URL(target,'https://demo.invalid/');
    const method=options.method||'GET';
    if (url.origin!=='https://demo.invalid') throw Error('Unexpected SDUI origin');
    let index;
    if (method==='POST' && url.pathname==='/api/action') {
      const kinds=['bump_counter','refresh_feed','toggle_unknown'];
      const action=kinds.indexOf(url.searchParams.get('name'))+1;
      if (!action || !ex.ex_demo_action(action)) throw Error('Refused SDUI action');
      index=0;
    } else if (method==='GET') {
      switch (url.pathname) {
        case '/api/meta':
          return Response.json({envelopeDigest:text(5).trim(),sandboxOrigin:'local:opaque'});
        case '/api/screen': index=0; break;
        case '/api/widget/mortgage': index=1; break;
        case '/api/widget/quiz': index=2; break;
        case '/api/widget/math-diagram': index=3; break;
      }
    }
    if (index===undefined) throw Error('Unknown SDUI resource');
    const type=index===3?'application/json':index===0?'application/vnd.exact.x3rs+bin':'application/vnd.exact.x3wd+bin';
    return new Response(bytes(index),{headers:{'Content-Type':type}});
  }
  // srcdoc inherits the parent's CSP. This second policy admits only the
  // original canvas script. The sandbox grants neither same-origin nor forms.
  const policy=`<meta http-equiv="Content-Security-Policy" content="default-src 'none'; script-src 'sha256-${PENDULUM_HASH}'; style-src 'unsafe-inline'; connect-src 'none'; base-uri 'none'; form-action 'none'">`;
  const artifact=text(4).replace('<head>','<head>'+policy);
  start(local,path,artifact);
}
