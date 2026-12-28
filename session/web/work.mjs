// Runs in the page of an authored test, before its other scripts. Counts the work that the browser
// does for the app without the test's clock: requests on their way, reads of a body, storage and
// cryptography, timers without a delay, and frames.
export function watchWork(){
  const {setTimeout:later,clearTimeout:cancel,requestAnimationFrame:draw,cancelAnimationFrame:drop}=self;
  const timers=new Set(),frames=new Set();
  let open=0;
  function track(work){
    const over=()=>{open--;};
    if(work instanceof Promise){
      open++;
      // The page gets the promise that follows, so an error that it does not catch is still reported.
      return work.finally(over);
    }
    for(const [kind,ends] of [[self.IDBRequest,['success','error']],[self.IDBTransaction,['complete','abort']]]){
      if(!kind||!(work instanceof kind))continue;
      const once=new AbortController();
      open++;
      for(const end of ends)work.addEventListener(end,()=>{once.abort();over();},{signal:once.signal});
    }
    return work;
  }
  function wrap(owner,names=Object.getOwnPropertyNames(owner)){
    for(const name of names){
      const own=Object.getOwnPropertyDescriptor(owner,name)?.value;
      if(typeof own==='function'&&name!=='constructor')owner[name]=function(...args){return track(own.apply(this,args));};
    }
  }
  wrap(self,['fetch','createImageBitmap']);
  for(const type of ['Response','Request','Blob','SubtleCrypto','Cache','CacheStorage','IDBFactory','IDBDatabase'])
    if(self[type])wrap(self[type].prototype);
  const once=(pending,start,run)=>{
    const id=start((...args)=>{pending.delete(id);run(...args);});
    pending.add(id);
    return id;
  };
  self.setTimeout=(run,delay,...args)=>once(timers,run=>later(run,delay),()=>run(...args));
  self.clearTimeout=id=>{timers.delete(id);cancel(id);};
  self.requestAnimationFrame=run=>once(frames,draw,run);
  self.cancelAnimationFrame=id=>{frames.delete(id);drop(id);};
  // How many frames in a row must show no work before the page is at rest. Work that is not counted,
  // such as an import, has this long to go on. An animation asks for a frame in every one of `still`.
  const quiet=10,still=60;
  // Says after each frame whether the page is at rest.
  self.exactWork=()=>{
    let calm=0,idle=0;
    return async()=>{
      await new Promise(done=>draw(done));
      idle=open||timers.size?0:idle+1;
      calm=idle&&!frames.size?calm+1:0;
      return calm>=quiet||idle>=still;
    };
  };
}
