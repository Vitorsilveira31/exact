// Every gate closes once, so a resource ends its request, its pages and its stream as it always
// does then. It shows its first value, and asks again if its gate is open at the end of the turn.
const $first={/*first*/};
function $dropRows(){
  const rows=[...resources.entries()].filter(([index,row])=>(row.family??index)in $first),open=rows.map(([,row])=>row.gate);
  for(const [,row]of rows)row.gate=()=>false;
  /*gates*/
  for(const [i,[index,row]]of rows.entries()){
    row.gate=open[i];
    row.answered=null;
    if(!row.pageLimit&&!row.members)row.value=$first[row.family??index];
  }
  /*drops{*/$dropAnswers();/*}else{*//*}drops*/
}
// The answers that this page starts from can be from before a `reset` during its load.
let $reset=routeAfRead()?.g,$started=false;
if($reset>performance.timeOrigin)$reset=null;
function $hearReset(){
  const now=routeAfRead()?.g;
  if(!$started||!now||now===$reset)return;
  $reset=now;
  // The event of a saved state can come later, or never to a page from the back/forward cache.
  if(typeof persistChange==='function')for(const [,key]of PERSIST_SLOTS){
    const newValue=localStorage.getItem(key);
    // An imported value is saved under its own key until it changes.
    if(newValue!==null||!localStorage.getItem(key+':import'))persistChange({storageArea:localStorage,key,newValue});
  }
  turn($dropRows);
  if(typeof keptAsked==='object')for(const row of resources)keptAsked.delete(row.active?.request);
}
addEventListener('storage',({key})=>{if(key===routeAfKey)$hearReset();});
addEventListener('pageshow',({persisted})=>{if(persisted)$hearReset();});
