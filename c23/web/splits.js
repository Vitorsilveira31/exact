// Measure the outlet independently of exactViewport(). A document or an
// embedded host can be narrower than the window in which it is displayed.
export function splitLayout(ex,items,read,refresh,specs) {
  const fold=matchMedia('(horizontal-viewport-segments: 2)');
  for (const spec of specs) if (spec.key) {
    try {
      const value=Number(localStorage.getItem(spec.key));
      if (Number.isFinite(value) && value>0) spec.preferred=value;
    } catch {}
  }
  let host,room=document.documentElement.getBoundingClientRect().width,active;
  const sample=()=>ex.ex_split_view(Math.round(room),+fold.matches);
  sample();
  const changed=()=>{ if (sample()) refresh(); };
  const observer=new ResizeObserver(entries=>{
    room=entries.at(-1).contentRect.width;
    changed();
  });
  fold.addEventListener('change',changed);
  document.body.addEventListener('exact-retire',()=>{
    fold.removeEventListener('change',changed);
    observer.disconnect();
  },{once:true});

  function grip(spec) {
    const el=document.createElement('div');
    el.dataset.routeGrip='';
    el.dataset.routeSplitSep=spec.name;
    el.tabIndex=0;
    el.setAttribute('role','separator');
    el.setAttribute('aria-orientation','vertical');
    const direction=()=>getComputedStyle(host).direction==='rtl' ? -1 : 1;
    const resize=value=>{
      spec.preferred=Math.max(spec.min,Math.min(spec.limit,Math.round(value)));
      try { localStorage.setItem(spec.key,String(spec.preferred)); } catch {}
      update(active);
    };
    el.onpointerdown=e=>{
      if (e.button!==0) return;
      el.setPointerCapture(e.pointerId);
      const from=e.clientX, start=spec.size;
      el.onpointermove=event=>resize(start+direction()*(event.clientX-from));
      el.onlostpointercapture=()=>{ el.onpointermove=null; };
    };
    el.onkeydown=e=>{
      const step=(e.shiftKey?64:16)*direction();
      const value={ArrowLeft:spec.size-step,ArrowRight:spec.size+step,Home:spec.min,
        End:spec.max,Enter:spec.width}[e.key];
      if (typeof value==='number') { e.preventDefault(); resize(value); }
    };
    el.ondblclick=()=>resize(spec.width);
    return el;
  }

  function update(key) {
    active=key;
    if (!specs.length) return;
    if (!host) {
      host=items[ex.ex_parent(specs[0].node)].el;
      observer.observe(host);
    }
    const panes=[];
    const top=ROUTE_SPLIT ? key : String(ex.ex_split_visit());
    for (const spec of specs) {
      const el=items[spec.node].el;
      const id=read(ex.ex_nav_key(spec.node));
      const request=el.dataset.exactSplit;
      const visible=ex.ex_visible(spec.node);
      el.dataset.exactVisit=id;
      el.removeAttribute('data-route-column');
      el.removeAttribute('data-route-hidden');
      el.inert=false;
      if (!visible) continue;
      const current=top===id;
      el.dataset.routeTop=String(current);
      if (ROUTE_SPLIT && !current && (request==='collapsed' || (!fold.matches && room<spec.minWidth))) {
        el.dataset.routeHidden='';
        el.inert=true;
      } else panes.push({el,spec,request});
      if (spec.empty && ex.ex_visible(spec.empty)) {
        const blank=items[spec.empty].el;
        blank.dataset.routeSplitEmpty='';
        panes.push({el:blank});
      }
    }
    if (ROUTE_SPLIT) {
      for (let i=1;i<items.length;i++) {
        if (ex.ex_parent(i)!==0 || i===ROUTE_SPLIT || !ex.ex_visible(i)) continue;
        const el=items[i].el;
        el.removeAttribute('data-route-column');
        if (key && read(ex.ex_nav_key(i))===key) {
          el.dataset.routeTop='true';
          panes.push({el});
        }
      }
    }
    if (fold.matches && panes.length>2) {
      const {el}=panes.shift();
      el.inert=true;
      el.dataset.routeHidden='';
    }
    // web/src/route-split.js reserves every resizable column's minimum
    // before granting preferences, including those of earlier columns.
    const columns=panes.slice(0,-1);
    let total=0;
    for (const col of columns) {
      const {request,spec}=col;
      const asked=/[box]/i.test(request) ? 0 : Number(request);
      col.fixed=asked>0 && Number.isFinite(asked);
      col.size=col.fixed ? Math.max(1,Math.round(asked)) : spec.preferred || spec.width;
      total+=spec.min || col.size;
    }
    // Toggling hidden even briefly drops keyboard focus during resize.
    for (const spec of specs) {
      if (spec.grip && (fold.matches || !columns.some(c=>c.spec===spec && !c.fixed))) {
        spec.grip.remove();
        spec.grip=null;
      }
    }
    if (!columns.length) return;
    for (const col of columns) {
      const {min,max}=col.spec;
      if (!min) continue;
      const others=total-min;
      col.size=Math.max(min,Math.min(col.size,max,room-others-240));
      total=others+col.size;
    }
    // If even the minima cannot fit, leave a pixel for each remaining
    // column and the detail. Separator bounds use actual sibling widths.
    let free=room-columns.length;
    total=0;
    for (const col of columns) {
      col.size=fold.matches ? Math.floor(room/2) : Math.max(0,Math.min(col.size,free));
      free+=1-col.size;
      total+=col.size;
    }
    let left=0;
    for (const {el,spec,size,fixed} of panes) {
      el.dataset.routeColumn='';
      el.style.setProperty('--route-left',left+'px');
      if (el===panes.at(-1).el) {
        el.style.removeProperty('--route-width');
        break;
      }
      spec.size=size;
      left+=size;
      el.style.setProperty('--route-width',size+'px');
      if (spec.min && !fold.matches && !fixed) {
        spec.limit=Math.max(spec.min,Math.min(spec.max,room-(total-size)-240));
        if (!spec.grip) host.appendChild(spec.grip=grip(spec));
        const rail=spec.grip;
        rail.style.insetInlineStart=(left-4)+'px';
        rail.setAttribute('aria-valuenow',size);
        rail.setAttribute('aria-valuemin',spec.min);
        rail.setAttribute('aria-valuemax',spec.limit);
      }
    }
  }
  return update;
}
