/*fragment{*/r/*}else{*/document/*}fragment*/.addEventListener("keydown",e=>{
/*fragment{*/const document=r.getRootNode();/*}else{*//*}fragment*/
let i=["ArrowUp","ArrowLeft","ArrowDown","ArrowRight"].indexOf(e.key);
/*menus{*/const tab=e.key==="Tab";/*}else{*//*}menus*/
if(/*menus{*/!tab&&(i<0||e.shiftKey)/*}else{*/i<0/*}menus*/||e.defaultPrevented||e.exactTabs||/*menus{*//*}else{*/e.shiftKey||/*}menus*/e.altKey||e.metaKey||e.ctrlKey||e.isComposing||e.keyCode==229)return;
let n=e.target,p=/*roving{*/group(n)/*}else{*/n.closest?.("[role=tablist]")/*}roving*/;
/*menus{*/const menu=named(n);
const enters=!(i%2)&&!(p&&takes(p,i))&&automatic(menu)&&!n.closest('[data-exact-key],[data-exact-keyup],[aria-disabled=true]')&&
    n.popoverTargetAction!=='hide';
if(enters)p=menu;/*}else{*//*}menus*/
if(!p||/*roving{*/(/*menus{*/tab?!automatic(p):/*}else{*//*}menus*/!takes(p,i))/*}else{*/!(i%2)!=(p.ariaOrientation=="vertical")/*}roving*/||n!=document.activeElement||n.isContentEditable)return;
/*fragment{*/
if(!r.isConnected||!r.contains(p)||(n.closest('[data-exact-tabs]')??r.host)!==h)return;
e.exactTabs=1;
/*}else{*//*}fragment*/
/*guarded{*/if(p.hasAttribute('data-exact-key'))return;/*}else{*//*}guarded*/
/*menus{*/if(enters){
    e.preventDefault();
    const open=()=>p.matches(':popover-open'),aim=()=>{last=i?null:p;};
    function arrow(){
        if(open())return aim();
        let click;
        const remember=e=>click=e;
        root.addEventListener('click',remember,{capture:true,once:true});
        n.click();
        root.removeEventListener('click',remember,true);
        if(click&&open())aim();
        else if(click?.defaultPrevented)click._exactArrow=arrow;
    }
    if(!open())return arrow();
    aim();
    opened=p;
    return update(p);
}/*}else{*//*}menus*/
/*roving{*/let m=members(p);
/*menus{*/if(tab)return requestAnimationFrame(()=>{
    if(!e.defaultPrevented&&m.includes(n)&&p.matches(':popover-open')&&!p.contains(document.activeElement))
        p.hidePopover();
});/*}else{*//*}menus*/
/*}else{*/
let m=[...p.querySelectorAll("[role=tab]:is(button:enabled,a[href]):not(:scope [role=tablist] *,dialog:not([open]) *)")];
/*}roving*/
if(i<2!=(i%2&&getComputedStyle(p).direction=="rtl"))m.reverse();
for(let j=m.indexOf(n);j>=0;){
    let l=m[++j%m.length];
    if(l==n)return;
    if(/*roving{*/eligible(l)/*}else{*/!p.contains(l.closest("[aria-disabled=true],[inert]"))&&l.checkVisibility({visibilityProperty:1})&&[...l.getClientRects()].some(r=>r.width*r.height)/*}roving*/){
        l.focus();
        if(l==document.activeElement)/*roving{*/{
            e.preventDefault();
            if(rules[p.role].press)l.click();
        }/*}else{*/e.preventDefault();/*}roving*/
        return
    }
}
});
