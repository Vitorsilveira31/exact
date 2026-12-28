function pagePlays(part){
  const page=r.querySelector('[data-exact-view-transition-new]:not([inert]),[data-exact-view-transition-old]:not([inert])');
  return page&&(page.getAttribute('data-exact-view-transition-'+part)||'none');
}
function pageMoves(trip,push,leaves){
  const plays=push?pagePlays('new'):leaves;
  if(plays&&plays!=='none'){
    document.documentElement.style.setProperty('--exact-page',plays);
    trip.types.add(push?'exact-enter':'exact-leave');
  }/*page-slide{*/else if(!plays)trip.types.add(push?'exact-push':'exact-pop');/*}else{*//*page-fade{*/else if(!plays)slideFade(trip);/*}else{*//*}page-fade*//*}page-slide*/
  else trip.skipTransition();
}
