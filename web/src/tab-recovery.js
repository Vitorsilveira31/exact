const doc=root.getRootNode();
const groups=Object.keys(rules).map(r=>'[role='+r+']').join(',');
const group=n=>n.closest?.(groups);
const mount=root.nodeType===1?root:null;
const automatic=p=>p?.role==='menu'&&p.popover==='auto';
const named=n=>n?.commandForElement?/^(show|toggle)-popover$/.test(n.command)&&n.commandForElement:n?.popoverTargetElement;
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
let focused=doc.activeElement,opened,last;
function update(p){
    if(!rules[p?.role]||!p.isConnected||!root.contains(p)||p.hasAttribute('data-exact-key')||
        p.closest('[data-exact-tabs]')!==mount)return;
    const all=members(p),live=all.filter(eligible),active=doc.activeElement;
    const prev=state.get(p),old=prev?.stop;
    const lost=old&&old===focused&&!live.includes(old);
    const take=lost&&(!active||active===doc.body||active===old);
    const chosen=live.find(n=>n.ariaSelected==='true'||n.ariaChecked==='true');
    let stop=live.includes(active)?active:p.role==='toolbar'?live.find(n=>n.tabIndex===0):take?null:chosen;
    if(!stop&&old){
        const i=prev.all.indexOf(old);
        stop=[...prev.all.slice(i),...prev.all.slice(0,i).reverse()].find(n=>live.includes(n));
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
function enter(){
    const item=state.get(opened)?.all.filter(eligible).at(opened===last?-1:0),from=doc.activeElement;
    if(!item)return;
    if(!opened.contains(from)&&(document.activeElement===document.body||named(from)===opened))item.focus();
    opened=last=0;
}
root.addEventListener('focusin',e=>update(group(focused=e.target)));
root.addEventListener('focusout',({target,relatedTarget})=>{
    if(relatedTarget)focused=null;
    queueMicrotask(()=>{
        if(focused===target&&eligible(target))focused=null;
        update(group(target));
    });
});
const scan=(node,each)=>[node,...(node.querySelectorAll?.(groups)??[])].forEach(each);
new MutationObserver(records=>{
    const dirty=new Set(),add=p=>dirty.add(p);
    for(const {target,addedNodes,attributeName} of records){
        const p=group(target);
        add(p);
        for(const n of addedNodes)scan(n,add);
        if(attributeName&&!p&&target.childElementCount)scan(target,add);
    }
    dirty.forEach(update);
    enter();
}).observe(root,{subtree:true,childList:true,attributeFilter:['role','disabled','aria-disabled','aria-selected','aria-checked','inert','open','hidden','tabindex','style','class']});
root.addEventListener('click',e=>{if(e.isTrusted)last=0},true);
root.addEventListener('toggle',({target:p,newState})=>{
    scan(p,update);
    if(p===opened)opened=0;
    if(newState==='open'&&automatic(p))p.addEventListener('toggle',()=>{
        opened=p;
        enter();
    },{once:true});
    else if(p===last)last=0;
},true);
scan(root,update);
