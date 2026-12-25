// Reads over live sources (LLP 1016.004). A quiet ask never becomes the row's active
// request, so the page does not show it as pending. This state is outside the turn's
// snapshot: a refused turn does not undo an ask.
const feeds=new Map();
/*writes{*/let feedWrites=[];/*}else{*//*}writes*/
function feedWait(f,ms){
  clearTimeout(f.timer);
  f.timer=setTimeout(()=>{if(feedStart(f))release();},ms);
}
// A set timer marks a feed that is due. On a hidden page it stays due until the page returns.
function feedStart(f){
  const row=resources[f.index];
  f.entry=null;
  f.timer||=-1;
  if(hidden||document.hidden||!r.isConnected)return false;
  clearTimeout(f.timer);
  f.timer=0;
  f.entry={resource:f.index,request:/*request*/,forced:true};
  /*writes{*/f.stale=false;/*}else{*//*}writes*/
  return true;
}
// The quiet asks that belong in the request book after a turn.
function feedAsks(){
  // Only a declared source, which a number names, can change what a server answers.
  /*writes{*/const declared=e=>e.source>=0,writes=mutations.flatMap(m=>m.active).filter(declared),
    sent=writes.some(e=>!feedWrites.includes(e)),
    settled=!sent&&feedWrites.some(e=>!writes.includes(e)),
    // The next queued write leaves in this task, and the read follows that one.
    queued=mutations.some(m=>!m.active.length&&m.stalled===null&&m.waiting.some(declared));
  feedWrites=writes;
  /*}else{*//*}writes*/resources.forEach((row,index)=>{
    const f=feeds.get(index);
    if(row.entries||!row.enabled||![/*live*/].includes(row.family??index)){
      clearTimeout(f?.timer);
      feeds.delete(index);
      return;
    }
    if(row.active){
      if(f?.open===row.active)return/*writes{*/ f.stale||=settled/*}else{*//*}writes*/;
      clearTimeout(f?.timer);
      feeds.set(index,{index,open:row.active,failures:0});
    }else if(!f){
      // The page was built with this answer.
      const built={index,failures:0};
      feeds.set(index,built);
      feedStart(built);
    }/*writes{*/else if(f.entry)f.stale||=settled;
    else if(f.timer&&!f.failures){
      // An ask made now would likely be out when the write settles.
      if(sent)feedWait(f,1000);
      else if(settled&&!queued)feedStart(f);
    }/*}else{*//*}writes*/
  });
  return [...feeds.values()].flatMap(f=>f.entry||[]);
}
function feedRetry(f){feedWait(f,Math.min(1000*2**f.failures++,30000));}
// The page could not show an answer. The next one may be no different, so back off.
function feedRefused(entry){
  const f=/*writes{*/entry.mutation===undefined&&/*}else{*//*}writes*/feeds.get(entry.resource);
  if(!f?.timer)return;
  f.failures=f.before;
  feedRetry(f);
}
// Decode a reply and schedule the next ask. Undefined when the page already shows the
// answer, when a write made it old, or when the failure is the first in a row and an answer
// is on screen.
function feedAnswer(entry,reply){
  const f=/*writes{*/entry.mutation===undefined&&/*}else{*//*}writes*/feeds.get(entry.resource),
    row=resources[entry.resource],quiet=f?.entry===entry,{kind,status}=reply,ok=!kind&&status>=200&&status<300,
    passing=kind?kind!=='Refused':ok||status>=500||status===408||status===429;
  // Reads that wait two seconds or more for this server ask now. An ask that follows an
  // answer comes every second and says nothing new about them.
  if(ok&&(!quiet||f.failures))for(const other of feeds.values()){
    if(!other.timer||other.failures<2||resources[other.index].origin!==row?.origin)continue;
    other.failures=0;
    feedWait(other,0);
  }
  if(!f)return decodeReply(entry,reply);
  f.entry=null;
  // An answer older than a settled write is dropped. A failure that may pass still counts.
  /*writes{*/const stale=f.stale;
  f.stale=false;
  if(stale&&(ok||!passing)){
    f.failures=0;
    if(quiet)feedStart(f);
    else f.open=row.active={...entry,capability:null,forced:true};
    return void release();
  }
  /*}else{*//*}writes*/f.before=f.failures;
  const answer=decodeReply(entry,reply);
  if(!answer.failure){
    const changed=JSON.stringify(answer.value)!==JSON.stringify(row.value);
    f.failures=0;
    feedWait(f,quiet&&changed?250:1000);
    return !quiet||changed||row.failed?answer:undefined;
  }
  if(passing){
    feedRetry(f);
    if(quiet&&f.failures===1)return;
  }
  return answer;
}
// The page or its connection is back, so earlier failures say nothing about the next ask.
function feedWake(){
  if(!document.hidden&&[...feeds.values()].filter(f=>(f.timer||f.entry)&&(f.failures=0,feedStart(f))).length)release();
}
document.addEventListener('visibilitychange',feedWake);
addEventListener('online',feedWake);
