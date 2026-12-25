// The browser queues close events in order. A replacement can itself close
// before the event for its predecessor arrives.
let pending=0;
n.addEventListener('beforetoggle',e=>{
  if(e.target===n&&e.newState==='closed')pending++;
});
n.addEventListener('close',e=>{
  if(e.target!==n)return;
  if(pending&&--pending)return;
  if(!n.open)run(e);
});
