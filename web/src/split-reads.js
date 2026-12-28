if(reads){
  const rows=new Map(),old=turn.reads/*writes{*/,sent=sequence/*}else{*//*}writes*/;
  for(const [at,entry] of reads){
    let row=old?.take(entry,at);
    if(!row){
      const {request,forced}=entry,controller=new AbortController();
      const reply=carry({early:new URL(error.to,location.origin).href,request,forced,controller});
      if(!reply)break;
      row={controller,reply};
    }
    rows.set(at,row);
  }
  old?.drop();
  turn.reads={
    take(entry,at=key(entry)){
      const row=rows.get(at);
      rows.delete(at);
      /*writes{*/if(row&&sent!==sequence){row.controller.abort();entry.forced=true;return;}/*}else{*//*}writes*/
      return row;
    },
    drop(){for(const row of rows.values())row.controller.abort();rows.clear();}
  };
}
