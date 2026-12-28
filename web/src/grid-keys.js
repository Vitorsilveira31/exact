const line=row=>row.flatMap(cell=>cell.stops);
function rows(p){
    return [...p.querySelectorAll('[role=row],tr')].filter(r=>group(r)===p).map(r=>{
        let next=1;
        return [...r.querySelectorAll(rules.grid.selector)].filter(c=>c.closest('[role=row],tr')===r).map(c=>{
            const col=+c.ariaColIndex||next,held=inside(c,p);
            next=col+(c.colSpan||1);
            return {col,end:next,stops:c.matches(widgets)||!held.length?[c,...held]:held};
        });
    });
}
function around(all,n){
    const r=all.findIndex(row=>line(row).includes(n));
    if(r<0)return;
    const row=line(all[r]),c=row.indexOf(n);
    const {col,stops}=all[r].find(cell=>cell.stops.includes(n)),k=stops.indexOf(n);
    const column=rows=>rows.map(row=>{
        const found=row.find(cell=>cell.col<=col&&col<cell.end)?.stops;
        return found?.[k]??found?.[0];
    });
    return {row,left:row.slice(0,c).reverse(),right:row.slice(c+1),
        up:column(all.slice(0,r).reverse()),down:column(all.slice(r+1))};
}
function beside(all,n){
    const at=around(all,n);
    return at?[...at.right,...at.left,...at.down,...at.up]:[];
}
function reach(p,n,i,whole){
    const all=state.get(p)?.grid??rows(p),at=around(all,n);
    if(!at)return [];
    if(i>3){
        const stops=whole?all.flatMap(line):at.row;
        return i<5?stops:stops.toReversed();
    }
    if(i%2)return i<2===(getComputedStyle(p).direction==='rtl')?at.right:at.left;
    return i?at.down:at.up;
}
function moved(p,n){
    const at=p?.role==='grid'&&state.get(p);
    if(!at||!at.all.includes(n))return;
    if(at.stop)at.stop.tabIndex=-1;
    n.tabIndex=0;
    at.stop=n;
    return true;
}
const settled=(p,{target:n,attributeName:a,addedNodes,removedNodes})=>a==='tabindex'?
    n.tabIndex===(state.get(p)?.stop===n?0:-1):
    !a&&[...addedNodes,...removedNodes].every(n=>n.nodeType===3);
