((root,signal)=>{
    let selects,before;
    const capture={capture:true,signal};
    function press(e){
        if(e.defaultPrevented||e.ctrlKey||e.altKey||e.metaKey||e.isComposing||e.keyCode===229||
            e.key!=="Enter"&&e.key!==" ")return;
        const n=e.target,kind=n.getAttribute?.("data-exact-press");
        if(kind==null||n!==n.getRootNode().activeElement||e.key===" "&&kind==="link")return;
        e.preventDefault();
        if(!e.repeat)n.click();
    }
    root._exactPress=press;
    root.addEventListener("keydown",press,{signal});
    // A drag that selects text ends with a click. Quick clicks select a word too, and each is a press.
    // Shift moves the selection's focus. Firefox sends no selectstart, and the text can stay the same.
    root.addEventListener("pointerdown",e=>{
        selects=false;
        const s=e.shiftKey&&getSelection();
        before=s&&[s.focusNode,s.focusOffset];
    },capture);
    root.addEventListener("selectstart",()=>{selects=true},capture);
    root.addEventListener("click",e=>{
        const s=e.detail===1&&(selects||before)&&getSelection();
        if(s&&(selects||s.focusNode!==before[0]||s.focusOffset!==before[1])&&
            e.target.closest?.("[data-exact-press]")&&String(s))e.stopPropagation();
        before=null;
    },capture);
})
