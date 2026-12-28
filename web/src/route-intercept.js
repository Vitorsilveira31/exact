/*deferred{*/async handler(){
  /*early{*/traversing='link';/*}else{*//*}early*/
  try{
    /*literal-region{*/const factory=await regionLoad(name,event.signal);/*}else{*/await regionLoad(routeURL(destination).row.name);
    /*prepares{*/const draft=await regionPrepare(destination,owner,event.signal);/*}else{*//*}prepares*//*}literal-region*/
    event.signal.throwIfAborted();
    /*early{*//*}else{*/traversing='link';/*}early*/
    /*literal-region{*/regionPrepareView(name,factory,destination)();/*}else{*//*prepares{*/turn(draft.apply);/*}else{*/routeInput(destination,owner);/*}prepares*//*}literal-region*/
  }catch(error){regionFallback(event,error);}finally{traversing=false;}
}});/*}else{*//*tx-split{*/async handler(){
  const seq=++regionNavSeq;
  try{
    await regionLoad(routeURL(destination).row.name);
    event.signal.throwIfAborted();
    if(seq!==regionNavSeq)return;
    traversing='link';
    try{routeInput(destination,owner);}finally{traversing=false;}
  }catch(error){if(!event.signal.aborted)location.reload();}
}});/*}else{*/handler(){
  /*page-fade{*/routeSlide(()=>{/*}else{*//*}page-fade*/traversing='link';
  try{routeInput(destination,owner);}finally{traversing=false;}/*page-fade{*/},true);/*}else{*//*}page-fade*/
}});/*}tx-split*//*}deferred*/
