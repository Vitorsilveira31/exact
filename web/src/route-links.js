function routeInput(to,owner){/*authored{*/if(owner){/*hover{*/if(!owner._retired)/*}else{*//*}hover*/owner._navigateRun({location:to,stopPropagation(){}});return;}/*}else{*//*}authored*/turn(()=>{nav=routeMove('go',nav,to)});}
/*deferred{*/const regionLink=event=>{if(regionState.native)return true;/*}else{*/navigation.addEventListener('navigate',event=>{/*}deferred*/
  if(/*startup{*/adoption||/*}else{*//*}startup*/publishing||!r.isConnected||!event.canIntercept||event.hashChange||event.formData||event.downloadRequest!==null||!['push','replace'].includes(event.navigationType))return;
  const a=event.sourceElement,u=new URL(event.destination.url);
  if(u.origin!==location.origin||a?.closest('[formmethod=post i],/*native-link*/'))return;/*external*//*sign-out{*/if(a?.closest('a')?.exactSignOut)return;/*}else{*//*}sign-out*/
/*fragment{*/  if(a?.closest('a')&&r.contains(a)&&event.cancelable&&windowRepeatFragment(event.destination.url)){event.preventDefault();return true;}
/*}else{*//*}fragment*/  /*owner*/
  let destination=u.pathname+u.search/*raw-hash{*/+u.hash/*}else{*//*}raw-hash*/;
  try{/*undrawn*/destination=routeURL(destination).url/*stack-hash{*/+u.hash/*}else{*//*}stack-hash*/;}catch{event.preventDefault();routeInput(destination,owner);return;}
/*literal-region{*/const name=routeURL(destination).row.name;/*}else{*//*}literal-region*//*deferred{*/routeCapture();/*}else{*//*}deferred*//*return{*/if(event.cancelable&&a?.closest('a')&&owner&&r.contains(a)&&nav.stack.slice(0,-1).some(e=>e[2]===destination)){event.preventDefault();queueMicrotask(()=>/*page-fade{*/routeSlide(()=>routeInput(destination,owner))/*}else{*/routeInput(destination,owner)/*}page-fade*/);return;}/*}else{*//*}return*/  event.intercept({focusReset:'manual',scroll:/*places{*//*}else{*/u.hash?undefined:/*}places*/'manual',
