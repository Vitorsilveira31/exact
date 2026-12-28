let $textsChoice='';
function validLocale(tag){
  return typeof tag==='string'&&tag.length<=64&&(tag===''||/^[A-Za-z0-9]+(-[A-Za-z0-9]+)*$/.test(tag));
}
try{
  // The tab keeps its language. A new tab starts with the last one chosen in the browser.
  const tag=sessionStorage.getItem($textsKey)??localStorage.getItem($textsKey);
  if(validLocale(tag))$textsChoice=tag;
  sessionStorage.setItem($textsKey,$textsChoice);
}catch(e){console.warn('Cannot read the language preference',e);}
function setLocale(tag){
  if(!validLocale(tag))throw Error('setLocale expects a BCP 47 tag or the empty string');
  const choice=browserCommands.find(([apply])=>apply===$textsKeep);
  if(choice)choice[1]=tag;
  else browserCommands.push([$textsKeep,tag]);
}
function $textsKeep(tag){
  $textsChoice=tag;
  try{
    sessionStorage.setItem($textsKey,tag);
    if(tag)localStorage.setItem($textsKey,tag);
    else localStorage.removeItem($textsKey);
  }catch(e){console.warn('Cannot save the language preference',e);}
  $textsSelect();
}
