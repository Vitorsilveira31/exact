  // `wait web --state`: each root state path's committed value in the persisted text form
  // (records positional, `none` as null); the session evaluates the expression.
  stateSchema:hostStateSchema,
  state:({paths,schema})=>{
    if(schema!==hostStateSchema)return {Err:'state schema mismatch. Close and open the app on the current source.'};
    const held=read(),out=[];
    for(const path of paths){
      const i=hostSlots.indexOf(path);
      if(i<0)return {Err:'state `'+path+'` is not held by this page; wait on the text it shows'};
      out.push(JSON.stringify(held[i],(k,v)=>v===undefined?null:typeof v==='number'&&!Number.isFinite(v)?String(v):v)??'null');
    }
    return {Ok:out};
  },
  // Scroll a windowed list to the row with this key. `true` once the row is mounted there.
  revealRow(node,key){
/*windows{*/    const list=windowLists.get(node);
    const index=list?.next.findIndex(row=>{
      const item=windowItemKey(row.key);
      return item&&String(JSON.parse(item.slice(0,item.lastIndexOf(':'))))===key;
    })??-1;
    if(index>=0){
      const slot=list.slots.get(index),{port,rail}=list;
      if(slot)slot.scrollIntoView({block:'nearest',behavior:'instant'});
      else /*across{*/if(list.across)port.scrollLeft+=rail.getBoundingClientRect().left-node.getBoundingClientRect().left+list.offsetAt(index);else /*}else{*//*}across*/port.scrollTop+=rail.getBoundingClientRect().top-(port===node?node.getBoundingClientRect().top:0)+list.offsetAt(index);
      return !!slot;
    }
/*}else{*//*}windows*/    return 'no virtualized list here has a row with the key '+JSON.stringify(key);
  },
  open:hostOpen,
  frame:()=>({at:{applied:hostApplied,presented:hostPresented},url:hostURL(),verdict,
    input:hostInput,requests:work.flatMap(w=>{const e=book.get(capabilities.find(c=>c.ticket===w.ticket));return e.status==='Pending'?[{...w,target:e.resource===undefined?hostTargets[1][/*instances{*/mutations[e.mutation].base??/*}else{*//*}instances*/e.mutation]:hostTargets[0][e.resource]}]:[];}),
    capabilities,cancelled:cancelled.slice()}),
  cancelled:()=>cancelled.splice(0),
  // A clock step waits for the app and module calls that a timer started, and stops at a new refusal.
  calling:()=>{
    const rows=typeof resources==='undefined'?[]:resources;
    return [...capabilities.filter(c=>{
      const {status,request,resource}=book.get(c)??{};
      return status==='Pending'&&(request?.appSource!==undefined||request?.share||request?.module&&(rows[resource]?.pending??true));
    }),...rows.filter(row=>row.pending||row.pendingMore).flatMap(row=>row.active?row.active.request?.pageArgs?[row.active]:[]:row.appEsm||row.appMember&&!row.members?[row.seq]:[])];
  },
  refusal:()=>turn.error,
  reply:/*reply.host*/
};
