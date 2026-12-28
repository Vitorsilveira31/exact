// Runs in the page of an authored test. A request stays here, in the order the app made it,
// until the test has its reply. Only then does the browser send it.
export function holdRequests(){
  const {fetch:load,Worker,XMLHttpRequest:Xhr}=self,rows=[],uploads=new Set();
  // Calls, and requests that the app has no record of, have no tickets of the app's.
  let next=0,calls=2**40;
  const requests=()=>document.body?.sessionHost?.frame().requests??[];
  const painted=()=>new Promise(resolve=>requestAnimationFrame(()=>requestAnimationFrame(resolve)));
  const login=({state,subject})=>state==='signed-in'?'exact-test-login-0000000'+
    [...new TextEncoder().encode(subject)].map(byte=>byte.toString(16).padStart(2,'0')).join(''):'none';
  // The app's own record of a request, which one row takes.
  const claim=(method,href)=>requests().find(w=>w.method===method&&new URL(w.url,location).href===href&&
    !rows.some(r=>r.record?.ticket===w.ticket));
  // The test answers the source `name`, or its own function runs. `caller` has the name of the
  // mutation and says whether the app still waits.
  const call=(name,run,caller)=>new Promise((resolve,reject)=>
    rows.push({caller,ticket:calls++,run,resolve,reject,method:'call',url:name,headers:[],body:''}));
  // The page asks who is signed in, or signs a person in or out.
  function account(name,method,href){
    let record;
    queueMicrotask(()=>record=claim(method,href));
    return call(name,()=>({state:'signed-out',subject:'',error:''}),
      {get target(){return record?.target??'';},get ticket(){return record?.ticket;},live:()=>!record||requests().some(w=>w.ticket===record.ticket)});
  }
  // Whether a step of the test answers this path of the page's origin. A folder of files that the
  // publisher made takes a prefix inside it, so that `"/"` leaves the texts and images alone.
  const answered=(method,path)=>exactRequests.local.some(rule=>path.startsWith(rule.prefix)&&(!rule.method||rule.method===method)&&
    rule.prefix.startsWith(/^\/(assets|exact-texts)\//.exec(path)?.[0]??'/'));
  function add(row){
    if(!row.upload)return rows.push(row);
    // The test reads a streamed body whole, so the request waits here until its last chunk.
    uploads.add(row);
    row.upload().then(bytes=>{
      if(!row.signal?.aborted)rows.push({...row,body:new Blob([bytes]),send:()=>row.send(bytes)});
    },row.reject).finally(()=>uploads.delete(row));
  }
  function hold(row){
    // The app has a record of each request it makes once the turn ends, except for a stream and for
    // a request that one of its functions makes. The page loads its own files, such as texts,
    // without one.
    queueMicrotask(()=>{
      const {method,href,stream,script,beacon}=row,{origin,protocol}=new URL(href);
      const record=stream||script?undefined:claim(method,href),own={ticket:calls++};
      if(record)return add({...row,record});
      if(stream)return add({...row,record:own,at:exactClock.now()});
      const local=origin===location.origin,url=local?href.slice(origin.length).split('#')[0]:row.url;
      if(!beacon&&(local?!answered(method,url):!protocol.startsWith('http')))return row.send();
      // Without a step, a request to the page's origin goes to the published files.
      add({...row,url,published:local&&!beacon,record:own,bare:{awaited:beacon||!local&&!!self.exactCase?.busy()}});
    });
  }
  async function collect(body,signal){
    const reader=body.getReader(),chunks=[];
    signal?.addEventListener('abort',()=>reader.cancel(signal.reason).catch(()=>{}));
    for(;;){
      const {done,value}=await reader.read();
      if(done)return new Uint8Array(await new Blob(chunks).arrayBuffer());
      if(!(value instanceof Uint8Array))throw new TypeError('A chunk of a request body must be a Uint8Array');
      chunks.push(value);
    }
  }
  // The requests without a record that will still get a reply.
  const open=()=>rows.filter(r=>r.bare&&!r.bare.done&&!r.bare.skipped&&!r.signal?.aborted);
  self.exactRequests={
    // The addresses that sign a person in and out, and the calls that wait: each one, or named sources.
    accounts:[],
    calls:[],
    // The paths of the page's origin that the test answers.
    local:[],
    // The oldest request the test has not read.
    async next(){
      const row=rows[next];
      if(!row)return null;
      next++;
      const {signal,stream,method,bare}=row;
      const body=typeof row.body==='string'?row.body:[...new Uint8Array(await row.body.arrayBuffer())];
      const {ticket=0,target='',forced=false,headers=row.headers}=
        row.caller?{ticket:row.ticket,target:row.caller.target}:row.record??{};
      // The test server's port is not the app's. A source of the page's origin declares a path.
      const {origin}=location,url=row.url.startsWith(origin+'/')?row.url.slice(origin.length):row.url;
      return {live:!signal?.aborted,stream:stream&&(stream()??null),imported:!!row.caller?.imported,awaited:bare?.awaited,work:{ticket,target,method,url,body,headers,forced:!!forced}};
    },
    waiting:()=>next<rows.length,
    open:()=>open().length>0,
    skip(ticket){
      const row=rows.find(r=>r.record?.ticket===ticket);
      row.bare.skipped=true;
      if(row.published)row.send();
    },
    unanswered:()=>[...rows.filter(r=>r.stream||r.bare?.skipped&&!r.published),...uploads].map(r=>r.method+' '+r.href),
    // Empty if the app cancelled the request.
    url(ticket){
      const {signal,href}=rows.find(r=>r.record?.ticket===ticket);
      return signal?.aborted?'':href.split('#')[0];
    },
    // The app has the reply once the request leaves its list, and a function once its `fetch` ends.
    async send(ticket,failure){
      const {bare,send,reject}=rows.find(r=>r.record?.ticket===ticket);
      if(bare){
        bare.done=true;
        if(!failure)await send();
        else reject(failure.kind==='Timeout'?new DOMException(failure.message,'TimeoutError'):new TypeError(failure.message));
      }else if(failure)document.body.sessionHost.reply(ticket,failure);
      else send();
      do await painted();while(requests().some(w=>w.ticket===ticket));
    },
    // Open a stream and give the app each event at its time after the app asked. Leaving the
    // stream drops the events that are left.
    async play({ticket,events}){
      const row=rows.find(r=>r.record?.ticket===ticket),{signal,at}=row,timers=[];
      if(signal.aborted)return;
      signal.addEventListener('abort',()=>timers.forEach(exactClock.clear));
      const source=row.open();
      for(const [offset,kind,text] of events){
        const run=()=>{if(!signal.aborted)source[kind](text);},wait=at+offset-exactClock.now();
        if(wait>0)timers.push(exactClock.set(run,wait));
        else run();
      }
      await painted();
    },
    // Run the call's own function, or give the app a result.
    async call({ticket,run,value,failure}){
      const row=rows.find(r=>r.ticket===ticket);
      if(run){
        row.own=new Promise(done=>done(exactCase.run(row.url,row.run)));
        row.own.catch(()=>{});
      }else if(failure)row.reject(Object.assign(Error(failure.message),{code:failure.code}));
      else row.resolve(value===undefined?row.own:value);
      await painted();
    },
    live:()=>[...requests(),...rows.filter(r=>r.caller?.live()),...open().map(r=>r.record)].map(w=>w.ticket),
    // The runner knows a call by the ticket of its row.
    failed:found=>found.map(({read,...f})=>({...f,ticket:rows.find(({caller})=>caller&&
      (f.ticket?caller.ticket===f.ticket:read&&caller.read===read))?.ticket??f.ticket})),
  };
  self.fetch=(url,options)=>new Promise((resolve,reject)=>{
    const whole=url instanceof Request,sent=new Request(url,options);
    const {method,url:href}=sent,given=[...sent.headers],signal=options?.signal??(whole?url.signal:undefined);
    signal?.throwIfAborted();
    signal?.addEventListener('abort',()=>reject(signal.reason));
    const asked=exactRequests.accounts.find(a=>a.method===method&&new URL(a.url,location).href===href);
    if(asked)return account(asked.name,method,href).then(value=>{
      const [,sent]=given.find(([name])=>name==='exact-login')??[];
      resolve(Response.json(value,{headers:{'Exact-Login':sent??login(value),'Cache-Control':'no-store'}}));
    },reject);
    // A stream can be read once, so the browser sends the bytes that the test has read.
    const once=whole||options?.body instanceof ReadableStream,{eventStream}=options??{};
    hold({url:whole?href:String(url),href,method,headers:given,signal,reject,
      body:typeof options?.body==='string'?options.body:sent.body?sent:'',
      upload:once&&sent.body?()=>collect(sent.body,signal):undefined,
      stream:eventStream===undefined?undefined:()=>eventStream,
      open(){
        const media=sent.headers.get('Accept'),encoder=new TextEncoder();
        let sink,broken=false;
        // An error drops what the page has not read, so it waits for the events before it.
        const fail=()=>sink.error(new TypeError('Stream interrupted'));
        const body=new ReadableStream({start(controller){sink=controller;},pull(){if(broken)fail();}});
        signal.addEventListener('abort',()=>sink.error(signal.reason));
        resolve(new Response(body,{headers:{'Content-Type':media}}));
        return {
          value:text=>sink.enqueue(encoder.encode(media==='text/event-stream'?'data: '+text+'\n\n':text+'\n')),
          close:()=>sink.close(),
          error(){broken=true;if(sink.desiredSize>0)fail();},
        };
      },
      send:bytes=>load(...once?[bytes?new Request(sent,{body:bytes}):sent]:[url,options]).then(resolve,reject)});
  });
  // The browser sends a held request once it has a reply, and then gives the app its events.
  self.XMLHttpRequest=class extends Xhr{
    #asked;#held;#state;#limit=0;
    get readyState(){return this.#state??super.readyState;}
    // The browser's own limit stays off, because time does not pass while the reply is on its way.
    get timeout(){return this.#limit;}
    set timeout(limit){
      this.#limit=limit>>>0;
      if(this.#held)this.#arm();
    }
    // The limit counts from the send, also when the app changes it later.
    #arm(){
      const held=this.#held;
      clearTimeout(held.timer);
      if(this.#limit)held.timer=setTimeout(()=>this.#finish('timeout'),held.at+this.#limit-exactClock.now());
    }
    open(method,url,wait=true,...login){
      if(this.#held)this.#leave();
      super.open(method,url,wait,...login);
      this.#state=undefined;
      this.#asked={method,url:String(url),href:new URL(url,document.baseURI).href,wait,headers:[]};
    }
    setRequestHeader(name,value){
      if(this.#held)throw new DOMException('The request is already sent','InvalidStateError');
      super.setRequestHeader(name,value);
      this.#asked.headers.push([name,value]);
    }
    send(body=null){
      if(this.#held)throw new DOMException('The request is already sent','InvalidStateError');
      if(this.readyState!==1)return super.send(body);
      const {method,url,href,wait,headers}=this.#asked;
      if(!wait)throw new DOMException('A browser test cannot answer a synchronous XMLHttpRequest','NetworkError');
      const sent=new Request(href,{method,headers,body:/^(get|head)$/i.test(method)?undefined:body}),cancel=new AbortController();
      const held=this.#held={cancel,at:exactClock.now()};
      this.#arm();
      hold({url,href,method:sent.method,headers:[...sent.headers],signal:cancel.signal,script:true,
        body:typeof body==='string'&&sent.body?body:sent.body?sent:'',
        reject:error=>{if(this.#held===held)this.#finish(error.name==='TimeoutError'?'timeout':'error');},
        send:()=>new Promise(resolve=>{
          if(this.#held!==held)return resolve();
          clearTimeout(held.timer);
          this.#held=undefined;
          this.addEventListener('loadend',resolve,{once:true});
          super.send(body);
        })});
    }
    abort(){
      if(!this.#held)return super.abort();
      this.#finish('abort');
      this.#state=0;
    }
    #leave(){
      clearTimeout(this.#held.timer);
      this.#held.cancel.abort();
      this.#held=undefined;
    }
    #finish(type){
      this.#leave();
      this.#state=4;
      this.dispatchEvent(new Event('readystatechange'));
      for(const name of [type,'loadend'])this.dispatchEvent(new ProgressEvent(name));
    }
  };
  // The page never reads the reply to a beacon, so none is sent. A browser refuses more than 64 KiB.
  Navigator.prototype.sendBeacon=function(url,data=null){
    const {protocol,href}=new URL(url,document.baseURI);
    if(!protocol.startsWith('http'))throw new TypeError('A beacon needs an HTTP or HTTPS address');
    const sent=new Request(href,{method:'POST',body:data});
    const size=value=>value instanceof Blob?value.size:value?.byteLength??new TextEncoder().encode(value??'').length;
    if((data instanceof FormData?[...data].flat():[data]).reduce((sum,part)=>sum+size(part),0)>65536)return false;
    hold({url:String(url),href,method:'POST',headers:[...sent.headers],script:true,beacon:true,
      body:typeof data==='string'?data:sent.body?sent:'',reject(){},send(){}});
    return true;
  };
  // A socket connects when the test gives its messages.
  self.WebSocket=class{
    static OPEN=1;
    readyState=0;
    #closed=new AbortController();
    constructor(url){
      const end=(wasClean,code)=>{this.close();this.onclose?.({wasClean,code});};
      hold({url,href:new URL(url,location).href,method:'GET',headers:[],body:'',signal:this.#closed.signal,
        stream:()=>this.eventStream,
        open:()=>{
          this.readyState=1;
          this.onopen?.();
          return {value:data=>this.onmessage?.({data}),close:()=>end(true,1000),error:()=>end(false,1006)};
        }});
    }
    send(){}
    close(){this.readyState=3;this.#closed.abort();}
  };
  // A public client keeps its tokens in this worker and sends the app's requests from there.
  self.Worker=function(url,options){
    if(url!=='/exact-oauth-worker.js')return new Worker(url,options);
    return {postMessage({check,change,login:sent,url,method,headers,body},[port]=[]){
      if(!port)return;
      const cancel=new AbortController(),name=check?'exactAccount':change;
      port.onmessage=()=>cancel.abort();
      const failed=()=>port.postMessage({failed:true});
      if(name)return account(name,method,new URL(url,location).href)
        .then(record=>port.postMessage({login:sent??login(record),record}),failed);
      self.fetch(url,{method,headers,body,signal:cancel.signal}).then(
        ({status,body})=>port.postMessage({login:sent,status,stream:body},body?[body]:[]),failed);
    }};
  };
  self.__exactSourceCall=(name,args,run,entry)=>{
    const {calls}=exactRequests;
    return calls===true||calls.includes(name)?call(name,run,entry):exactCase.run(name,run);
  };
}
