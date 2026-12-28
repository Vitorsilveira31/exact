// The applied projection is also the revision boundary; unchanged turns publish nothing.
// A held page (the helper's EXACT_SESSION_HOLD_PRESENTATION) applies and never presents.
let hostApplied=0,hostPresented=0,hostStamp=null,hostInput={},hostReading=false;
let hostAdoptionAgrees=true;
function hostAdvance(){
  const revision=++hostApplied;
  if(typeof requestAnimationFrame==='function'&&!self.exactSessionHeld)requestAnimationFrame(()=>requestAnimationFrame(()=>{hostPresented=Math.max(hostPresented,revision);}));
}
// A styled editor cancels a trusted `beforeinput`, makes the edit itself and sends one `input` before
// that event ends. An event that has ended has no phase.
let hostEdit;
addEventListener('beforeinput',event=>{if(event.isTrusted)hostEdit=event;},true);
for(const kind of ['click','input','popstate'])addEventListener(kind,event=>{
  const own=kind==='input'&&!!hostEdit?.eventPhase&&event.target===hostEdit.target&&!!event.target._styled;
  if(own)hostEdit=undefined;
  hostInput[kind]={trusted:event.isTrusted||own,serial:(hostInput[kind]?.serial||0)+1};
},true);
const hostCommit=commitView;
commitView=()=>{
