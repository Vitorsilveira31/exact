let routeResult=null,routeReceivers=[];
function routeDraft(slot,key){
  routeLocal(slot,key);
  const draft=JSON.stringify([slot,JSON.parse(key).slice(0,routeDepth[slot])]);
  return routeLocals.has(draft)?draft:null;
}
function routeResultMove({stack}){
  const [from,name]=stack.at(-1),to=routeTop()[0];
  if(from===to)routeResult=null;
  else if(routeResult.items.some(item=>item?.[0]===from&&item[1]===name))Object.assign(routeResult,{from,to});
  else throw Error('only the top visit can use `result=`');
}
function routeResults(){
  const {from,to,draft,receive,value}=routeResult||{};
  routeReceivers=routeReceivers.filter(({draft})=>!draft||routeLocals.has(draft));
  if(receive)routeReceivers=[...routeReceivers,{from,to,draft,receive}];
  else if(to===routeTop()[0])routeReceivers.find(r=>r.from===to&&r.to===from)?.receive(value);
  routeResult=null;
  routeReceivers=routeReceivers.filter(({from,to})=>nav.tabs.some(([,visits])=>visits.some((visit,i)=>visit[0]===to&&visits[i-1]?.[0]===from)));
}
