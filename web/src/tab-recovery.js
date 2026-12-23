const doc=root.getRootNode();
const groups=Object.keys(rules).map(r=>'[role='+r+']').join(',');
const group=n=>n?.closest?.(groups);
const mount=root.nodeType===1?root:null;
/*menus{*/const automatic=p=>p?.role==='menu'&&p.popover==='auto';
let opened,last;/*}else{*//*}menus*/
function takes(p,i){
    const {axis,orient}=rules[p.role];
    return axis&&(axis==='both'||!(i%2)===(axis==='vertical'||orient&&p.ariaOrientation==='vertical'));
}
function members(p){
    const {selector,direct}=rules[p.role];
    return [...p.querySelectorAll('button,a[href]')].filter(n=>
        (direct?n.parentNode:group(n))===p&&n.matches(selector));
}
const eligible=n=>!n.closest(':disabled,[inert],[aria-disabled=true],dialog:not([open])')&&
    n.checkVisibility({visibilityProperty:1})&&[...n.getClientRects()].some(r=>r.width*r.height);
const state=new WeakMap();
let focused=doc.activeElement;
function update(p){
    if(!p?.isConnected||!root.contains(p)||p.hasAttribute('data-exact-key')||
        p.closest('[data-exact-tabs]')!==mount)return;
    const all=members(p),live=all.filter(eligible),active=doc.activeElement;
    const prev=state.get(p),old=prev?.stop;
    const lost=old&&old===focused&&!live.includes(old);
    const take=lost&&(!active||active===doc.body||active===old);
    const {entry}=rules[p.role];
    let stop=live.includes(active)?active:null;
    if(!stop&&p.role==='toolbar')stop=live.find(n=>n.tabIndex===0);
    const chosen=!stop&&entry&&live.find(n=>n.getAttribute(entry)==='true');
    if(!take&&chosen)stop=chosen;
    if(!stop&&live.includes(old))stop=old;
    if(!stop&&old){
        const i=prev.all.indexOf(old);
        const remaining=new Set(live);
        stop=prev.all.slice(i+1).find(n=>remaining.has(n))||
            prev.all.slice(0,i).findLast(n=>remaining.has(n));
    }
    stop??=chosen||live[0];
    state.set(p,{all,stop});
    for(const n of all){
        const index=n===stop?0:-1;
        if(n.tabIndex!==index)n.tabIndex=index;
    }
    if(lost)focused=null;
    if(take)stop?.focus();
}
/*menus{*/function enter(){
    const item=state.get(opened)?.all.filter(eligible).at(opened===last?-1:0),from=doc.activeElement;
    if(!item)return;
    if(!opened.contains(from)&&(document.activeElement===document.body||from?.popoverTargetElement===opened))item.focus();
    opened=last=0;
}/*}else{*//*}menus*/
root.addEventListener('focusin',e=>update(group(focused=e.target)));
root.addEventListener('focusout',({target,relatedTarget})=>{
    if(relatedTarget)focused=null;
    queueMicrotask(()=>{
        if(focused===target&&eligible(target))focused=null;
        const p=group(target);
        if(p&&rules[p.role].entry&&group(relatedTarget)!==p)update(p);
    });
});
function scan(node,add){
    if(node.matches?.(groups))add(node);
    node.querySelectorAll?.(groups).forEach(add);
}
new MutationObserver(records=>{
    const dirty=new Set(),add=p=>dirty.add(p);
    for(const {target,addedNodes,attributeName} of records){
        const p=group(target);
        if(p)add(p);
        for(const n of addedNodes)scan(n,add);
        if(attributeName&&!p&&target.childElementCount)scan(target,add);
    }
    dirty.forEach(update);
    /*menus{*/enter();/*}else{*//*}menus*/
}).observe(root,{subtree:true,childList:true,attributeFilter:['role','disabled','aria-disabled','aria-selected','aria-checked','inert','open','hidden','tabindex','style','class']});
root.addEventListener('toggle',({target:p,newState})=>{
    scan(p,update);
    /*menus{*/if(newState==='open'&&automatic(p)){
        opened=p;
        p.addEventListener('toggle',enter,{once:true});
    }else{
        if(p===opened)opened=0;
        if(p===last)last=0;
    }/*}else{*//*}menus*/
},true);
root.querySelectorAll(groups).forEach(update);
