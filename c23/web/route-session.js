// Local guard resets use the publisher's message format. A window may
// receive the same notice through storage, BroadcastChannel and pageshow.
export function routeSession(key,receive,ready) {
  const nonce=Math.random().toString(36).slice(2);
  function read() {
    let raw;
    try { raw=localStorage.getItem(key); } catch {}
    if (!raw) try { raw=sessionStorage.getItem(key); } catch {}
    if (!raw) return null;
    try {
      const item=JSON.parse(raw);
      if (typeof item==='number') return {g:item,u:'/'};
      return item;
    } catch { return null; }
  }
  function number(item) {
    const n=Number(item?.g);
    return Number.isSafeInteger(n) && n>=0 ? n : 0;
  }
  let generation=number(read()),channel,cleared=false;
  let writing,waiting,timer;
  function store(item) {
    const raw=JSON.stringify(item);
    try { localStorage.setItem(key,raw); }
    catch {
      try { localStorage.removeItem(key); } catch {}
      try { sessionStorage.setItem(key,raw); } catch {}
    }
  }
  function notify(item) {
    try { channel?.postMessage(item); } catch {}
  }
  function release() {
    clearTimeout(timer);
    waiting=null;
    ready();
  }
  function sync(item,removed=false) {
    if (removed && cleared) return;
    if (SESSION_READS && waiting && item?.n===waiting.n && !item.w &&
        (item.done===waiting.g || item.g===waiting.g)) {
      release();
      return;
    }
    const next=removed ? Math.max(Date.now(),generation+1) : number(item);
    if (item?.n===nonce || next<=generation) return;
    const path=item?.u;
    generation=next;
    cleared=removed;
    const valid=typeof path==='string' && /^\/(?![\/\\])/.test(path) && !/[\x00-\x1f\\]/.test(path);
    if (SESSION_READS) {
      clearTimeout(timer);
      writing=null;
      waiting=item?.w ? item : null;
      // If the issuing window disappears, recheck with the server.
      if (waiting) timer=setTimeout(release,5000);
    }
    receive(valid ? path : '/',removed,!!waiting);
  }
  function connect() {
    try {
      channel=new BroadcastChannel(key);
      channel.onmessage=event=>sync(event.data);
    } catch {}
  }
  connect();
  addEventListener('storage',e=>{
    if (e.key===null || (e.key===key && e.newValue===null)) sync(null,true);
    else if (e.key===key) {
      let item;
      try { item=JSON.parse(e.newValue); } catch { return; }
      sync(item);
    }
  });
  addEventListener('pagehide',()=>{
    if (SESSION_READS && writing) notify({n:nonce,done:writing.g,w:true});
    channel?.close();
    channel=null;
  });
  addEventListener('pageshow',e=>{
    if (!e.persisted) return;
    connect();
    const saved=read();
    sync(saved,!saved && generation>0);
  });
  return {
    generation:()=>String(generation),
    publish(url,busy) {
      const g=Math.max(generation+1,number(read())+1,Date.now());
      const item={g:String(g),n:nonce,u:url.split('#')[0]};
      generation=g;
      cleared=false;
      if (SESSION_READS) {
        clearTimeout(timer);
        waiting=null;
        writing=busy ? item : null;
        if (busy) item.w=true;
      }
      store(item);
      notify(item);
    },
    finish() {
      if (!writing) return false;
      const item=writing;
      writing=null;
      if (number(read())===generation) store({...item,w:false});
      notify({n:nonce,done:item.g,w:false});
      return true;
    }
  };
}
