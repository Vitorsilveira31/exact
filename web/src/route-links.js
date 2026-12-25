function routeInput(raw,owner){/*authored{*/if(owner){/*hover{*/if(!owner._retired)/*}else{*//*}hover*/owner._navigateRun({location:raw,stopPropagation(){}});return;}/*}else{*//*}authored*/turn(()=>{nav=routeMove('go',nav,raw)});}
/*deferred{*/const regionLink=event=>{if(regionState.native)return true;/*}else{*/navigation.addEventListener('navigate',event=>{/*}deferred*/
  if(/*startup{*/adoption||/*}else{*//*}startup*/publishing||!r.isConnected||!event.canIntercept||event.hashChange||event.downloadRequest!==null||!['push','replace'].includes(event.navigationType))return;
  const a=event.sourceElement?.closest('a');
  if(a?.matches('/*native-link*/'))return;/*external*//*sign-out{*/if(a?.exactSignOut)return;/*}else{*//*}sign-out*/
/*fragment{*/  if(a&&r.contains(a)&&event.cancelable&&windowRepeatFragment(event.destination.url)){event.preventDefault();return true;}
/*}else{*//*}fragment*/  /*owner*/
  const url=new URL(event.destination.url);if(url.origin!==location.origin)return;
  let destination=url.pathname+url.search/*raw-hash{*/+url.hash/*}else{*//*}raw-hash*/;
  try{/*undrawn*/destination=routeURL(destination).url/*stack-hash{*/+url.hash/*}else{*//*}stack-hash*/;}catch{event.preventDefault();routeInput(destination,owner);return;}
/*literal-region{*/const name=routeURL(destination).row.name;/*}else{*//*}literal-region*//*deferred{*/routeCapture();/*}else{*//*}deferred*//*return{*/if(event.cancelable&&a&&owner&&r.contains(a)&&nav.stack.slice(0,-1).some(e=>e[2]===destination)){event.preventDefault();queueMicrotask(()=>routeInput(destination,owner));return;}/*}else{*//*}return*/  event.intercept({focusReset:'manual',scroll:/*places{*//*}else{*/url.hash?undefined:/*}places*/'manual',
