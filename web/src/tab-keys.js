/*fragment{*/r/*}else{*/document/*}fragment*/.addEventListener("keydown",e=>{
/*fragment{*/const document=r.getRootNode();/*}else{*//*}fragment*/
let i=["ArrowUp","ArrowLeft","ArrowDown","ArrowRight"].indexOf(e.key);
/*roving{*/const tab=e.key==="Tab";/*}else{*//*}roving*/
if(/*roving{*/!tab&&(i<0||e.shiftKey)/*}else{*/i<0/*}roving*/||e.defaultPrevented||e.exactTabs||/*roving{*//*}else{*/e.shiftKey||/*}roving*/e.altKey||e.metaKey||e.ctrlKey||e.isComposing||e.keyCode==229)return;
let n=e.target,p=/*roving{*/group(n)/*}else{*/n.closest?.("[role=tablist]")/*}roving*/;
/*roving{*/const menu=n.popoverTargetElement,opens=!(i%2)&&!(p&&takes(p,i))&&menu?.role==='menu'&&!n.closest('[data-exact-key]')&&n.popoverTargetAction!=='hide'&&!menu.matches(':popover-open');
if(opens)p=menu;/*}else{*//*}roving*/
if(!p||/*roving{*/(tab?p.role!=='menu'||p.popover!=='auto':!takes(p,i))/*}else{*/!(i%2)!=(p.ariaOrientation=="vertical")/*}roving*/||n!=document.activeElement||n.isContentEditable)return;
/*fragment{*/
if(!r.isConnected||!r.contains(p)||(n.closest('[data-exact-tabs]')??r.host)!==h)return;
e.exactTabs=1;
/*}else{*//*}fragment*/
/*guarded{*/if(p.hasAttribute('data-exact-key'))return;/*}else{*//*}guarded*/
/*roving{*/if(opens){e.preventDefault();n.click();}
let m=members(p);
if(opens&&n===document.activeElement)m.unshift(n);
if(tab)return requestAnimationFrame(()=>{
    if(!e.defaultPrevented&&m.includes(n)&&p.matches(':popover-open')&&!p.contains(document.activeElement))
        p.hidePopover();
});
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
