let regionScope;
function turn(...a){
  if(traversing==='link'&&turn.waits?.arrival)return 'Deferred';
  const v=regionTurn(...a),p=v==='CommitRefused'&&turn.error?.regionPending;/*login{*/turn.bare=false;/*}else{*//*}login*/
  /*field-retry{*/if(routeBlur.field&&(p||v==='Accepted'))routeBlur.steps.push(()=>turn(...a));/*}else{*//*}field-retry*/
  if(!p){regionSeen();return v;}
  /*field-retry{*/if(routeBlur.field){routeBlur.pending={regionPending:p,again:routeBlur.steps};return v;}/*}else{*//*}field-retry*/
  const slot=traversing?'arrival':'action',token=Symbol();
  turn.waits={...turn.waits,[slot]:{token,a,/*field-retry{*/again:turn.error.again??routeBlur.retry,/*}else{*//*}field-retry*/href:location.href,tr:traversing,to:turn.error.to}};
  /*field-retry{*/delete turn.error.again;/*}else{*//*}field-retry*/
  regionWait(p,slot,token);
  return 'Deferred';
}
function regionWait(p,slot,token){
  function resume(loaded,error){
    const wait=turn.waits?.[slot];
    if(wait?.token!==token)return;
    const {a,again,href,tr,to}=wait;
    delete turn.waits[slot];/*guards{*/
    if(!loaded&&!published&&routeTop()[2]!==location.pathname+location.search)return location.replace(routeTop()[2]);/*}else{*//*}guards*/
    if(!loaded&&!(tr&&again))return regionFailed(error,to,tr,()=>!turn.waits?.[slot]&&href===location.href);
    if(!loaded)console.error(error);
    if(tr===true&&href!==location.href)return;
    /*field-retry{*//*page-fade{*/routeSlide(()=>{/*}else{*//*}page-fade*/routeBlur.retry=loaded?again:[];/*}else{*/if(tr===true)return turn.receive({navigationType:'traverse'});/*page-fade{*/routeSlide(()=>{/*}else{*//*}page-fade*//*}field-retry*/
    if(tr)traversing=tr;
    try{if(turn(...a)==='Deferred')return}finally{/*field-retry{*/routeBlur.retry=null;/*}else{*//*}field-retry*/if(tr)traversing=false}
    /*field-retry{*/if(tr===true&&historyEntry().key===routeBlur.restore)routeRestore();/*}else{*//*}field-retry*//*page-fade{*/},!!tr);/*}else{*//*}page-fade*/
  }
  p.then(()=>resume(true),e=>resume(false,e));
}
/*asked{*/turn.listen=()=>{/*}else{*//*}asked*/if(globalThis.navigation)globalThis.navigation.addEventListener('currententrychange',e=>{
  if(/*guards{*/published&&/*}else{*//*}guards*/e.navigationType&&!(e.navigationType==='replace'&&e.from?.key===historyEntry().key&&(publishing||e.from.url===location.href)))turn.waits=null;
},true);
else addEventListener('popstate',()=>{/*guards{*/if(published)/*}else{*//*}guards*/turn.waits=null},true);
addEventListener('pagehide',({persisted})=>{
  /*guards{*/if(!published)return;/*}else{*//*}guards*/
  const resume=persisted&&!!turn.waits?.arrival;
  turn.waits=null;
  if(resume)addEventListener('pageshow',event=>{
    if(event.persisted)turn.receive({navigationType:'traverse'});
  },{once:true});
});/*asked{*/
};/*}else{*//*}asked*/
