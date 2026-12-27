// The contract owns the draft, review, JSON body, stream parser and history.
// The browser connects only for the two explicit requests issued by the app.
export function localChat(ex,read,write,refresh,items) {
  const requests=new Map();
  const capacity=65535;
  function bytes(data) {
    const ptr=ex.ex_response_buffer();
    const target=new Uint8Array(ex.memory.buffer,ptr,data.length+1);
    target.set(data);
    target[data.length]=0;
    return ptr;
  }
  async function run(i,request) {
    const {token,controller}=request;
    const current=()=>requests.get(i)===request && ex.ex_request_token(i)===token;
    let timeout;
    function arm() {
      clearTimeout(timeout);
      timeout=setTimeout(()=>controller.abort(),60000);
    }
    try {
      const url=read(ex.ex_request_url(i)),method=read(ex.ex_request_method(i));
      const chat=i===0 && method==='POST' && url==='http://127.0.0.1:11434/api/chat';
      const tags=i===1 && method==='GET' && url==='http://127.0.0.1:11434/api/tags';
      if (!tags && !chat) throw Error('Unexpected local model endpoint');
      const body=chat ? read(ex.ex_request_body(i)) : undefined;
      const stream=chat && JSON.parse(body).stream===true;
      const headers={Accept:stream?'application/x-ndjson':'application/json'};
      if (chat) headers['Content-Type']='application/json';
      arm();
      const response=await fetch(url,{method,body,headers,signal:controller.signal,
        credentials:'omit',referrerPolicy:'no-referrer',cache:'no-store',redirect:'error'});
      if (!current()) return;
      if (!response.ok || !response.body) {
        ex.ex_respond_status(i,token,response.status,0,0);
        return;
      }
      const reader=response.body.getReader();
      const result=stream ? null : new Uint8Array(capacity);
      let used=0;
      if (stream && ex.ex_chat_feed(i,token,0,0,0)) refresh();
      while (current()) {
        arm();
        const {value,done}=await reader.read();
        if (!current()) return;
        if (done) {
          if (stream) ex.ex_chat_feed(i,token,0,0,1);
          else ex.ex_respond_status(i,token,response.status,bytes(result.subarray(0,used)),used);
          return;
        }
        if (stream) {
          for (let j=0;j<value.length && current();j+=capacity) {
            const part=value.subarray(j,j+capacity);
            if (!ex.ex_chat_feed(i,token,bytes(part),part.length,0)) throw Error('Invalid stream');
          }
          refresh();
        } else {
          if (used+value.length>capacity) throw Error('Oversized reply');
          result.set(value,used);
          used+=value.length;
        }
      }
    } catch {
      if (current()) ex.ex_respond_status(i,token,0,0,0);
    } finally {
      clearTimeout(timeout);
      controller.abort();
      if (requests.get(i)===request) {
        requests.delete(i);
        refresh();
      }
    }
  }
  let closing=false;
  function dispatch(event,kind,key) {
    if (closing || !ex.ex_event(0,kind,write(key))) return;
    refresh();
    if (ex.ex_prevented()) {
      event.preventDefault();
      if (kind===131072) event.returnValue=true;
    }
  }
  addEventListener('keydown',event=>{
    if (event.key==='Escape' && !event.isComposing) dispatch(event,65536,'Escape');
    if (event.ctrlKey && event.key.toLowerCase()==='h' && !event.altKey && !event.shiftKey) {
      const history=document.querySelector('[aria-keyshortcuts="Control+H"]');
      if (history?.getClientRects().length) { event.preventDefault(); history.click(); }
    }
  });
  addEventListener('beforeunload',event=>dispatch(event,131072,''));
  function save({text,suggestedName}) {
    const type=suggestedName.endsWith('.json')?'application/json':'text/markdown;charset=utf-8';
    const url=URL.createObjectURL(new Blob([text],{type}));
    const link=document.createElement('a');
    link.download=suggestedName;
    link.href=url;
    link.click();
    setTimeout(()=>URL.revokeObjectURL(url),60000);
  }
  function update() {
    for (let i=0;i<ex.ex_request_count();i++) {
      const token=ex.ex_request_token(i), previous=requests.get(i);
      if (previous?.token===token) continue;
      previous?.controller.abort();
      requests.delete(i);
      if (token>0) {
        const request={token,controller:new AbortController()};
        requests.set(i,request);
        run(i,request);
      }
    }
    for (let kind; (kind=read(ex.ex_effect_kind()));) {
      const args=JSON.parse(read(ex.ex_effect_args()) || '{}');
      ex.ex_effect_pop();
      if (kind==='copyText') navigator.clipboard?.writeText(args.text).catch(()=>{});
      if (kind==='saveFile') save(args);
      if (kind==='close') {
        closing=true;
        window.close();
        // A browser can decline window.close() for a manually opened tab.
        if (!window.closed) {
          closing=false;
          ex.ex_init();
          queueMicrotask(refresh);
        }
      }
    }
    items[ex.ex_take_focus_target()]?.el.focus();
    for (const el of document.querySelectorAll('[data-follow-end=true]')) {
      if (!el.dataset.tracking) {
        el.dataset.tracking='on';
        el.addEventListener('scroll',()=>{
          el.dataset.tracking=el.scrollTop+el.clientHeight>=el.scrollHeight-2 ? 'on' : 'off';
        },{passive:true});
      }
      if (el.dataset.tracking==='on') el.scrollTop=el.scrollHeight;
    }
  }
  return {update,markdown};
}

// Keep model output inert. Only text and the local styles for headings,
// emphasis and code are projected. Images and links stay literal.
function markdown(el,text) {
  const fragment=document.createDocumentFragment();
  let code=false;
  for (const line of text.split('\n')) {
    if (/^\s*```/.test(line)) { code=!code; continue; }
    if (fragment.lastChild) fragment.append('\n');
    const heading=!code && line.match(/^(#{1,6})\s+/);
    const span=document.createElement('span');
    if (heading) {
      span.style.fontWeight='700';
      span.style.fontSize=[1.68,1.31,1.19,1,1,1][heading[1].length-1]+'em';
    }
    if (code) {
      span.style.fontFamily='ui-monospace,monospace';
      span.textContent=line;
    } else {
      for (const part of line.slice(heading ? heading[0].length : 0).split(/(\*\*[^*]+\*\*|\*[^*]+\*|`[^`]+`)/)) {
        const tag=part.startsWith('**') && part.endsWith('**') ? 'strong' :
          part.startsWith('*') && part.endsWith('*') ? 'em' :
          part.startsWith('`') && part.endsWith('`') ? 'code' : '';
        if (!tag) { span.append(part); continue; }
        const node=document.createElement(tag),n=tag==='strong'?2:1;
        node.textContent=part.slice(n,-n);
        span.append(node);
      }
    }
    fragment.append(span);
  }
  el.replaceChildren(fragment);
}
