let regionShown=globalThis.navigation?.currentEntry.key,regionTurns=0;
function regionSeen(){regionTurns++;if(routeTop()[2]===location.pathname+location.search)regionShown=historyEntry().key;}
function regionFailed(error,to,moved,current){
  console.error(error);const turns=++regionTurns;
  fetch('/'+error.path,{method:'HEAD',cache:'no-store'}).then(x=>x.status===404||x.status===410||x.ok&&!/javascript/i.test(x.headers.get('content-type')),()=>false).then(gone=>{
    if(!current())return;if(turns!==regionTurns)gone=false;
    if(gone&&!moved)return /*login{*/to?location.assign(to):location.reload()/*}else{*/location.assign(to)/*}login*/;
    if(!moved)return;
    if(!gone&&regionShown!==historyEntry().key&&globalThis.navigation?.entries().some(e=>e.key===regionShown))navigation.traverseTo(regionShown);
    else location.reload();
  });
}
