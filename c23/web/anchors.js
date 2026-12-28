// A hidden anchor can be a descendant of the popover itself. In that
// case use the invoking button until the next opening, just as the Web
// publisher does. Repeated rows can use the same name independently.
export function installAnchors() {
  const scope=el=>el?.closest('[style*="anchor-scope:"]') ?? null;
  const saved=new WeakMap();
  document.addEventListener('beforetoggle',e=>{
    const pop=e.target;
    if (e.newState!=='open' || !pop.hasAttribute('popover')) return;
    const name=pop.style.positionAnchor==='auto'?saved.get(pop):pop.style.positionAnchor;
    if (!name?.startsWith('--')) return;
    saved.set(pop,name);
    const candidates=Array.from(document.querySelectorAll('[style*="anchor-name:"]'))
      .filter(el=>el.style.anchorName===name);
    let row=scope(pop),anchor;
    for (;;) {
      anchor=candidates.findLast(el=>scope(el)===row);
      if (anchor || !row) break;
      row=scope(row.parentElement);
    }
    const rect=anchor?.getBoundingClientRect();
    const visible=rect && rect.right>0 && rect.left<innerWidth && rect.bottom>0 && rect.top<innerHeight &&
      anchor.getClientRects().length && getComputedStyle(anchor).visibility==='visible';
    pop.style.positionAnchor=visible?name:'auto';
  },true);
}
