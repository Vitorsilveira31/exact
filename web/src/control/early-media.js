/*control.sources{*/
const renew=list=>{for(const {target} of list)target._load={};};
const sources=new MutationObserver(list=>{renew(list);r./*control.log*/||sources.disconnect();});
sources.observe(r,{subtree:true,attributeFilter:['src']});
/*}else{*//*}control.sources*/
/*control.starts{*/r.addEventListener('seeking',e=>{e.target._sought=true;},true);/*}else{*//*}control.starts*/
for(const type of /*control.types*/)r.addEventListener(type,e=>{
  const log=r./*control.log*/;
  if(!log)return;
  /*control.sources{*/renew(sources.takeRecords());/*}else{*//*}control.sources*/
  const n=e.target/*control.sources{*/,load=n._load/*}else{*//*}control.sources*//*control.read*/;
  /*control.halted*/
  const send=refused=>{
    /*control.sources{*/renew(sources.takeRecords());/*}else{*//*}control.sources*/
    if(!refused/*control.sources{*/&&n._load===load/*}else{*//*}control.sources*/){
      /*control.values*/
      /*control.hold*/
      n.dispatchEvent(e);
    }
    /*control.free*/
  };
  /*control.sample*/
  /*control.push*/
},true);
