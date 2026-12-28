r.onclick=e=>{
  if(!e.isTrusted||/*control.inert*/)return;
  /*control.point*/
  /*control.focused*/
  let n=e.target.closest('/*control.pressed*/');
  /*control.label*/
  if(n?.matches('button/*control.or-label*/'))q.push([n,e,/*control.key*//*control.batch*/]);
};
