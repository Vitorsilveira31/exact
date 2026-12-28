import {readEvents} from './event-streams.js';

async function readPackage(url) {
  const which=Number(/^read\/([0-9]+)$/.exec(url.pathname)?.[1]);
  const fields=LOCAL_READS[which];
  if (!fields) throw Error('Unknown local read');
  const args=Object.fromEntries(fields.map(([name,type])=>{
    const value=url.searchParams.get(name);
    if (value===null) throw Error('Missing read argument');
    return [name,type==='string'?value:type==='boolean'?value==='true':Number(value)];
  }));
  const fn=localFunctions[which];
  return Response.json(await (fields.length?fn(args):fn()));
}

export function sources(ex, read, refresh, opening) {
  const pending = new Map();
  const feeds = LIVE_READS && new Map();
  function follow(i,feed,failed,changed) {
    clearTimeout(feed.timer);
    const ms=failed ? Math.min(1000*2**feed.failures++,30000) : changed ? 250 : 1000;
    if (!failed) feed.failures=0;
    feed.timer=setTimeout(()=>{
      feed.timer=0;
      if (!document.hidden && (feed.token=ex.ex_live_poll(i))) update();
    },ms);
  }
  if (LIVE_READS) {
    function wake() {
      if (document.hidden) return;
      for (const [i,feed] of feeds) {
        if (pending.has(i)) continue;
        clearTimeout(feed.timer);
        feed.failures=0;
        feed.token=ex.ex_live_poll(i);
      }
      update();
    }
    document.addEventListener('visibilitychange',wake);
    window.addEventListener('online',wake);
  }
  // Save only the bytes returned for a mounted outlet's GET. The Wasm
  // model owns visit lifetimes and validates restored replies as usual.
  const answers=VISIT_READS && new Map(), owners=VISIT_READS && [];
  const identity = IDENTITY && import('../../apps/process-identity/modules/diagnostics/web/index.mjs');
  let frame;
  async function run(i, request) {
    if (EVENT_STREAMS && EVENT_STREAMS[i])
      return readEvents(ex,read,refresh,pending,i,request,EVENT_STREAMS[i],RESPONSE_LIMIT);
    const { token, controller } = request;
    let bytes, timeout, length = 0, status = 0;
    try {
      const url = new URL(read(ex.ex_request_url(i)));
      const method = read(ex.ex_request_method(i));
      const studio = url.origin === 'http://127.0.0.1:4740' && !url.search && !url.hash;
      const readBoard = studio && url.pathname === '/board';
      const items = url.origin==='http://127.0.0.1:43189' && !url.search && !url.hash;
      const item = items && /^\/api\/items\/[^/]+$/.test(url.pathname);
      const note = NOTES && url.origin==='https://notes.example' && !url.search && !url.hash &&
        /^\/notes\/[^/]+$/.test(url.pathname);
      const operation = (studio && method === 'POST' &&
        (url.pathname === '/edit' || /^\/(?:select|deselect)\/[^/]+$/.test(url.pathname))) ||
        ((item || note) && method==='PATCH') ||
        (!NOTES && method==='POST' && url.protocol==='https:');
      // A document served on loopback may read its own declared origin.
      // A public page never gains access to the user's loopback services.
      const sameLocal = url.origin===location.origin && url.hostname==='127.0.0.1';
      const localSource=OPENING && location.protocol==='http:' && location.hostname==='127.0.0.1' &&
        url.protocol==='http:' && url.hostname==='127.0.0.1';
      const local = sameLocal || localSource || readBoard || url.href === 'http://127.0.0.1:1/rows' || item ||
        (items && url.pathname==='/api/items');
      const diagnostics = IDENTITY && url.href === 'local:processIdentity';
      const readLocal = LOCAL_READS && url.protocol==='local:' && !url.host && url.pathname.startsWith('read/');
      const get = method === 'GET' && (NOTES ? note || url.href==='https://notes.example/notes' :
        local || diagnostics || readLocal || url.protocol === 'https:');
      if (url.username || url.password || !(get || operation))
        throw Error('Invalid source URL');
      bytes = new Uint8Array(RESPONSE_LIMIT);
      const headers = { Accept: 'application/json' };
      if (ex.ex_request_header) {
        for (let j=0;;++j) {
          const name = read(ex.ex_request_header(i,j,0));
          if (!name) break;
          headers[name] = read(ex.ex_request_header(i,j,1));
        }
      }
      const body = operation ? read(ex.ex_request_body(i)) || undefined : undefined;
      if (body) headers['Content-Type'] = 'application/json';
      // The Studio server installs a same-origin fetch wrapper in <head>.
      // Session authorization is entirely owned by that wrapper.
      const early=OPENING && opening.get(i);
      const adopted=early && early.token===token && early.url===url.href;
      const limit=SOURCE_LIMITS && ex.ex_request_timeout(i);
      if (limit) {
        const end=()=>controller.abort(new DOMException('the request took too long','TimeoutError'));
        const due=(adopted ? early.started : Date.now())+limit;
        // A late timer can mean suspension. Give a reply that was already
        // waiting one turn to finish before enforcing the delayed limit.
        timeout=setTimeout(()=>{
          if (Date.now()-due>100) timeout=setTimeout(end,1000);
          else end();
        },Math.max(0,due-Date.now()));
      }
      if (adopted) {
        opening.delete(i);
        controller.signal.addEventListener('abort',()=>early.controller.abort(),{once:true});
      }
      let response = readLocal ? await readPackage(url) : adopted ? await early.response :
        diagnostics ? Response.json(await (await identity).processIdentity()) : await window.fetch(url, {
        method, headers, body, signal: controller.signal, redirect: 'error', credentials: 'omit',
        cache: 'no-store', referrerPolicy: 'no-referrer',
      });
      if (adopted && response?.status===200 && !response.body)
        response=new Response(await response.text());
      if (!response?.body) throw Error('Source unavailable');
      const reader = response.body.getReader();
      for (;;) {
        const { done, value } = await reader.read();
        if (done) break;
        if (value.byteLength > bytes.length - length) throw Error('Source reply too large');
        bytes.set(value, length);
        length += value.byteLength;
      }
      status = response.status;
    } catch {
      length = 0;
      if (SOURCE_LIMITS && controller.signal.reason?.name==='TimeoutError') status=-1;
    } finally {
      clearTimeout(timeout);
      controller.abort();
    }
    if (pending.get(i) !== request) return;
    pending.delete(i);
    if (LIVE_READS && feeds.has(i)) {
      const feed=feeds.get(i),quiet=feed.token===token;
      const transient=status<=0 || status>=500 || status===408 || status===429;
      if (quiet && !feed.failures && transient && ex.ex_live_skip(i,token)) {
        follow(i,feed,true,false);
      } else if (complete(i,token,status,bytes,length) && ex.ex_live_state(i)) {
        const failed=ex.ex_live_state(i)<0;
        if (failed && !transient && !(status>=200 && status<300)) return;
        const changed=quiet && (feed.last?.length!==length || !feed.last?.every((v,k)=>bytes[k]===v));
        if (!failed) feed.last=bytes.slice(0,length);
        follow(i,feed,failed,changed);
      }
      return;
    }
    if (complete(i,token,status,bytes,length) && VISIT_READS && request.visit) {
      const {visit,url}=request;
      if (!answers.has(visit)) answers.set(visit,new Map());
      answers.get(visit).set(i,{url,status,bytes:bytes?.slice(0,length)});
    }
  }
  function complete(i,token,status,bytes,length) {
    const ptr = length ? ex.ex_response_buffer() : 0;
    if (length) {
      const buffer = new Uint8Array(ex.memory.buffer, ptr, length + 1);
      buffer.set(bytes.subarray(0, length));
      buffer[length] = 0;
    }
    // Record each completion immediately, but repaint a burst just once.
    if (!ex.ex_respond_status(i,token,status,ptr,length)) return false;
    if (SOURCE_LIMITS || LIVE_READS) {
      if (!frame) {frame=1;queueMicrotask(()=>{frame=0;refresh()});}
    } else if (!frame) frame=requestAnimationFrame(()=>{ frame=0; refresh(); });
    return true;
  }
  function update() {
    if (VISIT_READS) for (const key of answers.keys())
      if (!ex.ex_visit_alive(key)) answers.delete(key);
    for (let i = 0; i < ex.ex_request_count(); ++i) {
      const token = ex.ex_request_token(i);
      const previous = pending.get(i);
      if (previous?.token === token) continue;
      if (LIVE_READS) {
        const feed=feeds.get(i),active=ex.ex_live_state(i);
        if (!active || (token>0 && feed?.token!==token)) {
          clearTimeout(feed?.timer);
          if (active) feeds.set(i,{failures:0});
          else feeds.delete(i);
        }
      }
      // Closing an editor detaches it from the write. Explicitly
      // clearing or superseding the write still cancels the transport.
      if (token>=0) previous?.controller.abort();
      pending.delete(i);
      const visit=VISIT_READS && ex.ex_request_visit(i);
      const entering=VISIT_READS && owners[i]!==visit;
      if (VISIT_READS) owners[i]=visit;
      if (token <= 0) continue;
      const url=visit && read(ex.ex_request_url(i));
      const saved=visit && entering && answers.get(visit)?.get(i);
      if (saved && saved.url===url) {
        complete(i,token,saved.status,saved.bytes,saved.bytes?.length||0);
        continue;
      }
      const request = {token,controller:new AbortController(),visit,url};
      pending.set(i, request);
      run(i, request);
    }
    if (OPENING && opening.size) {
      for (const entry of opening.values()) entry.controller.abort();
      opening.clear();
    }
  }
  return update;
}
