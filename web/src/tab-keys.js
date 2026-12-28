/*roving{*/function takes(p,i){
    /*ends{*/if(i>3)return p.role==='menu'/*widgets{*/||/*pages{*/i<6&&/*}else{*//*}pages*/supplied(p)/*}else{*//*}widgets*/;/*}else{*//*}ends*/
    /*widgets{*/if(/^(toolbar|grid)$/.test(p.role)&&!supplied(p))return;/*}else{*//*}widgets*/
    const {axis,orient}=rules[p.role];
    return axis&&(axis==='both'||!(i%2)===(axis==='vertical'||orient&&p.ariaOrientation==='vertical'));
}/*}else{*//*}roving*/
/*local{*/function arrows(e){/*}else{*//*fragment{*/r/*}else{*/document/*}fragment*/.addEventListener("keydown",e=>{/*}local*/
/*fragment{*/const document=r.getRootNode();/*}else{*//*}fragment*/
let i=["ArrowUp","ArrowLeft","ArrowDown","ArrowRight"/*ends{*/,"Home","End"/*pages{*/,"PageUp","PageDown"/*}else{*//*}pages*//*}else{*//*}ends*/].indexOf(e.key);
if(i<0||e.defaultPrevented||/*local{*/e.cancelBubble||/*}else{*//*}local*/e.exactTabs||e.shiftKey||e.altKey||e.metaKey||e.ctrlKey/*grid{*/&&i<4/*}else{*//*}grid*/||e.isComposing||e.keyCode==229)return;
let n=e.target,p=/*roving{*/group(n)/*}else{*//*dialogs{*/[n.closest?.("[role=tablist],dialog:modal")].find(p=>p?.role==="tablist")/*}else{*/n.closest?.("[role=tablist]")/*}dialogs*//*}roving*/;
/*menus{*/const menu=opens(n);
const enters=/*ends{*/i<4&&/*}else{*//*}ends*/!(i%2)&&!(p&&takes(p,i))&&automatic(menu)&&!n.closest('[data-exact-key],[data-exact-keyup],[aria-disabled=true]');
if(enters)p=menu;/*}else{*//*}menus*/
if(!p||/*roving{*/!takes(p,i)/*}else{*/!(i%2)!=(p.ariaOrientation=="vertical")/*}roving*/||n!=document.activeElement||n.isContentEditable)return;
/*fragment{*/
if(!r.isConnected||!r.contains(p)||(n.closest('[data-exact-tabs]')??r.host)!==h)return;
/*}else{*//*}fragment*/
/*claim{*/e.exactTabs=1;/*}else{*//*}claim*/
/*guarded{*/if(p.hasAttribute('data-exact-key'))return;/*}else{*//*}guarded*/
/*menus{*/if(enters){
    e.preventDefault();
    const open=()=>automatic(p=opens(n))&&p.matches(':popover-open'),aim=()=>{last=i?null:p;};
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
/*ends{*/function focus(item){
    if(item===n)item.scrollIntoView({block:"nearest"});
    else item?.focus();
    if(item===document.activeElement)e.preventDefault();
}/*}else{*//*}ends*/
/*grid{*/if(p.role=="grid")return focus(reach(p,n,i,e.ctrlKey).find(l=>l&&eligible(l)));
if(e.ctrlKey)return;
/*}else{*//*}grid*/
/*roving{*/let m=members(p);/*}else{*/
let m=[...p.querySelectorAll("[role=tab]:is(button:enabled,a[href]):not(:scope [role=tablist] *,dialog:not([open]) *)")];
/*}roving*/
/*ends{*/if(i>3)return m.includes(n)&&focus(i%2?m.findLast(eligible):m.find(eligible));/*}else{*//*}ends*/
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
}/*local{*/root.addEventListener("keydown",e=>group(e.target)?.addEventListener("keydown",arrows),true);
root.addEventListener("keydown",arrows);/*}else{*/);/*}local*/
