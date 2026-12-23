for(const type of /*control.types*/)r.addEventListener(type,e=>{
  const log=r./*control.log*/;
  if(!log)return;
  const n=e.target,{/*control.read*/}=n;
  /*control.halted*/
  const send=refused=>{
    if(!refused&&n.src===src){
      Object.defineProperty(e,'target',{value:{/*control.read*/}});
      /*control.hold*/
      n.dispatchEvent(e);
    }
    /*control.free*/
  };
  /*control.sample*/
  /*control.push*/
},true);
