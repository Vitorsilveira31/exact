// Fetch-based SSE matches the Web request policy. A Contract owns the
// lifetime of each request, including cancellation during a batch.
export async function readEvents(ex,read,refresh,pending,i,request,idle,limit) {
  const {controller,token}=request;
  const {signal}=controller;
  const active=()=>pending.get(i)===request && ex.ex_request_token(i)===token;
  let timer,reader;
  const arm=()=>{
    clearTimeout(timer);
    timer=setTimeout(()=>controller.abort(),idle);
  };
  const encoder=new TextEncoder();
  function turn(kind,value) {
    if (!active()) return;
    let ptr=0,len=0;
    if (kind===1) {
      const bytes=encoder.encode(value);
      len=bytes.length;
      if (!len || len>limit) throw Error('Event exceeds response buffer');
      ptr=ex.ex_response_buffer();
      new Uint8Array(ex.memory.buffer,ptr,len).set(bytes);
    }
    if (!ex.ex_stream(i,token,kind,ptr,len)) throw Error('Stream turn refused');
    refresh();
  }
  let failed=false;
  try {
    const raw=read(ex.ex_request_url(i));
    const url=new URL(raw,location.href);
    const same=raw.startsWith('/') && !raw.startsWith('//') && url.origin===location.origin &&
      /^https?:$/.test(url.protocol);
    if (!same && (url.protocol!=='https:' || !raw.startsWith('https://'))) throw Error('Invalid stream URL');
    if (url.username || url.password) throw Error('Invalid stream credentials');
    arm();
    const response=await fetch(url,{headers:{Accept:'text/event-stream'},signal,credentials:'omit',
      redirect:'error',cache:'no-store',referrerPolicy:'no-referrer'});
    if (response.status!==200 || !response.body ||
        response.headers.get('content-type')?.split(';')[0].trim().toLowerCase()!=='text/event-stream')
      throw Error('Expected a text/event-stream reply');
    reader=response.body.getReader();
    turn(0);
    const buffer=new Uint8Array(65536);
    const decoder=new TextDecoder('utf-8',{fatal:true,ignoreBOM:true});
    let n=0,total=0,bytes=0,events=0,first=true,cr=false;
    const rows=[];
    while (active()) {
      arm();
      const chunk=await reader.read();
      clearTimeout(timer);
      if (!active()) return;
      signal.throwIfAborted();
      if (chunk.done) break;
      for (const byte of chunk.value) {
        if (events===32 || bytes===65536) {
          events=bytes=0;
          await new Promise(done=>setTimeout(done,0));
          if (!active()) return;
        }
        ++bytes;
        if (cr) {
          cr=false;
          if (byte===10) {
            if (total && ++total>buffer.length) throw Error('Oversized event');
            continue;
          }
        }
        if (++total>buffer.length) throw Error('Oversized event');
        if (byte!==10 && byte!==13) { buffer[n++]=byte; continue; }
        cr=byte===13;
        let line=decoder.decode(buffer.subarray(0,n));
        n=0;
        if (first) { line=line.replace(/^\uFEFF/,''); first=false; }
        if (line==='data') rows.push('');
        else if (line.startsWith('data:')) rows.push(line.slice(line[5]===' '?6:5));
        else if (!line) {
          total=0;
          if (!rows.length) continue;
          turn(1,rows.join('\n'));
          if (!active()) return;
          rows.length=0;
          ++events;
        }
      }
    }
  } catch {
    failed=true;
  } finally {
    clearTimeout(timer);
    controller.abort();
    reader?.releaseLock();
    if (active()) {
      ex.ex_stream(i,token,failed?3:2,0,0);
      pending.delete(i);
      refresh();
    }
  }
}
