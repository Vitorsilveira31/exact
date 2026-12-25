/*settles{*/var routeSettled=new Set(),routeAsk;
let routeHolding=false/*part{*/,routePart=[]/*}else{*//*}part*/;
function routeSetHold(v){routeHolding=!!v;/*part{*/if(!v)routePart=[];/*}else{*//*}part*//*hold.slot*/}/*}else{*//*}settles*/
const routeGuards=new Map([/*guard.rows*/]);
/*signals{*/let routeRefused=false;/*}else{*//*}signals*/
var routeAdmit=/*next{*/(d,top=[0,d.row.name,d.url,0,0,d.fragment])/*}else{*/d/*}next*/=>{
  let cur=d,hop=0,red=false;
  while(hop++<routeRows.length){
    const gs=routeGuards.get(cur.row.name);
    if(!gs)break;
    let moved=false;
    for(const g of gs){
      /*settles{*/if(!g[3].every(r=>/*fences{*/!routeFenceNext&&/*}else{*//*}fences*/routeSettled.has(r)/*reads{*/||resources[r].platform?.sequence/*}else{*//*}reads*/))return {...cur,held:true};/*}else{*//*}settles*/
      let ok=false;
      try{ok=g[0]()===true;}catch{ok=false;}
      if(!ok){
        let t=g[1];
        /*next{*/if(routeURL(t,true).row.name!==top[1]&&g[2]&&!t.includes('next='))t+=(t.includes('?')?'&':'?')+'next='+urlEncode(top[2]+(top[5]?'#'+top[5]:/*part{*/routePart[0]===top&&routePart[1]?'#'+routePart[1]:/*}else{*//*}part*/''));/*}else{*//*}next*/
        cur=routeURL(t,true);/*tabs{*/cur.tab=g[4];/*}else{*//*}tabs*/
        red=true;moved=true;break;
      }
    }
    if(!moved)break;
  }
  if(red){cur.redirected=true;cur.status=302;}
  return cur;
};
function routeGuardEnforce(hop=0,asked){
  const stack=nav.stack,top=stack.at(-1);
  if(!top)return;
  asked??=top;
  for(const e of stack){
    const d=routeURL(e[2]+(e[5]?'#'+e[5]:''),true),adm=routeAdmit(d/*next{*/,asked/*}else{*//*}next*/);
    if(adm.held){/*settles{*/routeSetHold(true);/*}else{*//*}settles*/return;}
    if(adm.redirected&&(stack.length!==2||adm.row.name!==top[1])){
      /*settles{*/routeSetHold(false);/*}else{*//*}settles*/
      const back=e===top&&stack.length>1/*expanded{*/&&(!adm.tab||adm.tab===nav.tab)/*}else{*//*}expanded*/;
      nav=routeMove(back?'go':'open',back?routeMove('back',nav,''):nav,adm.url+(adm.fragment?'#'+adm.fragment:''),adm);
      /*sheets{*/if(!(routeTop()[0]<published?.next))sheetShown.delete(e[0]);/*}else{*//*}sheets*/
      if(hop<routeRows.length)return routeGuardEnforce(hop+1,asked);
      break;
    }
  }
  if(nav.tabs){
    let tabs=nav.tabs,cloned=false;/*refusals{*/let refused=false;/*}else{*//*}refusals*/
    for(let ti=0;ti<tabs.length;ti++){
      const t=tabs[ti];
      if(t[0]===nav.tab)continue;
      for(let i=0;i<t[1].length;i++){
        const e=t[1][i],d=routeURL(e[2]+(e[5]?'#'+e[5]:''),true),adm=routeAdmit(d/*next{*/,asked/*}else{*//*}next*/);
        if(adm.held){/*settles{*/routeSetHold(true);/*}else{*//*}settles*/return;}
        if(adm.redirected){
          if(i>0){
            if(!cloned){tabs=tabs.map(x=>[...x]);cloned=true;}
            tabs[ti][1]=t[1].slice(0,i);
          }else{/*refusals{*/
            if(refused||=nav.stack.at(-1)[1]===adm.row.name&&tabs.every(t=>t[0]===nav.tab||t[1].length<2)){
              /*signals{*/routeRefused||routeFenceNext||routeFenceBump();/*}else{*//*}signals*/
              break;
            }
            /*signals{*/const told=routeRefused||routeFenceNext,sent=routeFenceNext;/*}else{*//*}signals*/
            /*settles{*/routeSetHold(false);/*}else{*//*}settles*/
            nav=routeMove('reset',nav,adm.url+(adm.fragment?'#'+adm.fragment:''),adm);
            /*signals{*/if(told)routeFenceNext=sent;/*}else{*//*}signals*/
            return;
          /*}else{*//*}refusals*/}
          break;
        }
      }
    }
    if(cloned)nav=routeShape({tabs,tab:nav.tab,next:nav.next});
    /*signals{*/routeRefused=refused;/*}else{*//*}signals*/
  }
  /*settles{*/routeSetHold(false);/*}else{*//*}settles*/
}
