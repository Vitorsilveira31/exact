const renew=list=>{for(const {target} of list)target._load={};};
const sources=new MutationObserver(list=>{renew(list);r./*control.log*/||sources.disconnect();});
sources.observe(r,{subtree:true,attributeFilter:['src']});
for(const type of /*control.types*/)r.addEventListener(type,e=>{
  const log=r./*control.log*/;
  if(!log)return;
  renew(sources.takeRecords());
  const n=e.target,load=n._load/*control.read*/;
  /*control.halted*/
  const send=refused=>{
    renew(sources.takeRecords());
    if(!refused&&n._load===load){
      /*control.values*/
      /*control.hold*/
      n.dispatchEvent(e);
    }
    /*control.free*/
  };
  /*control.sample*/
  /*control.push*/
},true);
