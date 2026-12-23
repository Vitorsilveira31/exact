let open=[],tab;
const shown=p=>p.matches(':popover-open');
root.addEventListener('beforetoggle',({target,newState})=>{
    open=open.filter(p=>p!==target&&shown(p));
    if(newState==='open'&&target.popover==='auto')open.push(target);
},true);
root.addEventListener('keydown',e=>{tab=e.key==='Tab'&&!e.ctrlKey&&!e.metaKey&&e;});
root.addEventListener('focusout',e=>{
    const pressed=tab&&!tab.defaultPrevented,stack=open.filter(shown),layer=node=>stack.findLastIndex(p=>p.contains(node))+1;
    tab=null;
    if(pressed)stack.slice(layer(e.relatedTarget),layer(e.target)).find(p=>p.role==='menu'&&!p.hasAttribute('data-exact-key'))?.hidePopover();
});
