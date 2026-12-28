import { clickNode, describe } from './props.js';
import { matchesRowKey } from './commands.js';

// A projected row owns its DOM. Bind its C template when reading properties
// or dispatching an event. An edit can synchronously reorder the result.
export function attachRows(ex,index,host,read,write,refresh,virtual,marker) {
  const parent=virtual ? document.createElement('div') : host;
  const grouped=GROUPED && virtual && Array.from({length:ex.ex_style_count(index)},(_,j)=>j)
    .some(j=>read(ex.ex_style_key(index,j))==='listStyle' && read(ex.ex_style_value(index,j))==='inset-grouped');
  let retained=new Map(), previousCount=0, scheduled=false, reached=false;
  let heights=[], prefix=[0];
  const buttons=virtual && ex.ex_kind(index+1)===3 && ex.ex_flex(index)>0;
  const inner=virtual && (buttons || ex.ex_height(index)>0);
  const port=inner ? host : document.scrollingElement;
  let report=false, startKey;
  if (LIST_SCROLL && virtual && (ex.ex_control_mask(index)&128))
    (inner ? host : document).addEventListener('scroll',()=>{report=true; schedule()}, {passive:true});
  if (virtual) {
    if (INTERSECTIONS) windowLists.set(host,{port});
    host.append(parent);
    parent.style.position='relative';
    parent.style.overflowAnchor='none';
    host.setAttribute('role',grouped ? 'group' : 'list');
    new ResizeObserver(schedule).observe(host);
    addEventListener('scroll',schedule,{capture:true,passive:true});
    addEventListener('resize',schedule);
  }
  function schedule() {
    if (scheduled) return;
    scheduled=true;
    requestAnimationFrame(()=>{scheduled=false;draw(true)});
  }
  function position(y) {
    let lo=0,hi=prefix.length-1;
    while (lo<hi) {
      const mid=(lo+hi)>>>1;
      if (prefix[mid+1]<=y) lo=mid+1;
      else hi=mid;
    }
    return lo;
  }
  function measure(count) {
    const estimate=ex.ex_list_offset(index,1);
    heights.length=count;
    prefix.length=count+1;
    for (let n=0;n<count;n++) prefix[n+1]=prefix[n]+(heights[n]||estimate);
    parent.style.height=prefix[count]+'px';
  }
  function invoke(row,i,action) {
    if (!ex.ex_list_bind(index,row.position)) return;
    const current=read(ex.ex_row_key(index+1))===row.key && ex.ex_visible(i);
    const accepted=current && action();
    ex.ex_list_bind(index,-1);
    if (accepted) refresh();
  }
  function create(row,i,name) {
    const el=document.createElement(name);
    if (SNAP_EVENTS) snapKeys.set(el,()=>row.key);
    const kind=ex.ex_kind(i);
    if (kind===3 || ex.ex_pressable(i)) el.addEventListener('click',event=>{
      if (event.metaKey || event.ctrlKey || event.shiftKey || event.altKey || event.button) return;
      event.stopPropagation();
      event.preventDefault();
      invoke(row,i,()=>clickNode(ex,i,event));
    });
    if (kind===4) el.addEventListener(ex.ex_commit_only(i)?'change':'input',()=>{
      invoke(row,i,()=>{
        const ptr=write(el.value);
        return ptr && ex.ex_input(i,ptr);
      });
    });
    if (kind===5) el.addEventListener('change',()=>invoke(row,i,()=>ex.ex_press(i)));
    const entry={el,attrs:{},style:{}};
    row.nodes.set(i,entry);
    return entry;
  }
  function update(row) {
    const siblings=new Map(), roots=row.roots;
    roots.length=0;
    for (let i=index+1;i<ex.ex_list_end(index);i++) {
      if (!ex.ex_visible(i)) {
        const previous=row.nodes.get(i);
        if (INTERSECTIONS && previous?.observing) {
          retireIntersection(previous.el);
          previous.observing=false;
        }
        (previous?.wrapper || previous?.el)?.remove();
        continue;
      }
      const {name,attrs,style,text}=describe(ex,read,i);
      const entry=row.nodes.get(i) || create(row,i,name);
      const el=entry.el;
      if (INTERSECTIONS && !entry.observing && (ex.ex_control_mask(i)&64)) {
        entry.observing=true;
        observeIntersection(el,e=>invoke(row,i,()=>{
          const ptr=write(JSON.stringify([e.isIntersecting,e.intersectionRatio]));
          return ptr && ex.ex_event(i,(1<<30)+6,ptr);
        }));
      }
      for (const key in entry.attrs) if (!(key in attrs)) el.removeAttribute(key);
      for (const key in entry.style) if (!(key in style)) el.style.removeProperty(key);
      for (const key in attrs) if (attrs[key]!==entry.attrs[key]) el.setAttribute(key,attrs[key]);
      for (const key in style) if (style[key]!==entry.style[key]) el.style.setProperty(key,style[key]);
      if (ex.ex_kind(i)===4) {
        const value=read(ex.ex_text(i));
        if (el.value!==value) el.value=value;
      } else if (ex.ex_kind(i)===5) el.checked=!!ex.ex_checked(i);
      else if (text!==entry.text && (text || entry.text)) el.textContent=text;
      Object.assign(entry,{attrs,style,text});
      const target=ex.ex_parent(i);
      if (target===index) {
        roots.push(el);
        continue;
      }
      let container=row.nodes.get(target).el;
      if (grouped && container.localName==='section') {
        // Keep a stable card and keyed row wrappers between scroll frames.
        // Headers and footers belong outside the rounded, clipped region.
        if (!row.card) {
          row.card=document.createElement('div');
          row.card.setAttribute('role','list');
          container.append(row.card);
        }
        if (name==='header') {
          if (!el.id) el.id='_exact_group_'+i+'_'+encodeURIComponent(row.key);
          row.card.setAttribute('aria-labelledby',el.id);
          if (el.nextSibling!==row.card) container.insertBefore(el,row.card);
          continue;
        }
        if (name==='footer') {
          if (el.parentNode!==container) container.append(el);
          continue;
        }
        container=row.card;
        if (!entry.wrapper) {
          entry.wrapper=document.createElement('div');
          entry.wrapper.setAttribute('role','listitem');
          entry.wrapper.append(el);
        }
      }
      const child=entry.wrapper || el;
      const before=siblings.has(target) ? siblings.get(target).nextSibling : container.firstChild;
      if (child!==before) container.insertBefore(child,before);
      siblings.set(target,child);
    }
    return roots;
  }
  function afterMargin(height) {
    for (let i=0;i<ex.ex_style_count(index);++i) {
      if (read(ex.ex_style_key(index,i))!=='reach-margin') continue;
      const parts=read(ex.ex_style_value(index,i)).trim().split(/\s+/);
      const after=parts[1] || parts[0];
      return parseFloat(after)*(after.endsWith('%') ? height/100 : 1) || 0;
    }
    return 0;
  }
  function draw(frame=false) {
    // A hidden keyed visit keeps its rows mounted until the visit returns.
    if (marker) {
      const owner=ex.ex_parent(index);
      if (!ex.ex_visible(owner) && read(ex.ex_nav_key(owner))) return;
    }
    const next=new Map(),count=ex.ex_list_count(index);
    // Visibility actions can redraw the same band without scrolling.
    // Only a layout frame or changed membership can re-arm a list edge.
    const sampleEdges=frame || count!==previousCount || !(LIST_START || LIST_SCROLL);
    let first=0,last=count,end=false,hold=-1;
    if (virtual) {
      const rect=host.getBoundingClientRect();
      let top=inner ? host.scrollTop : -rect.top;
      const anchor=position(top);
      const distance=top-prefix[anchor];
      if (!count) { heights=[]; startKey=undefined; }
      measure(count);
      // A prepended band moves existing positions. Keep the first visible
      // key and its intra-row offset if that key survived the update.
      const atStart=LIST_START && (ex.ex_event_mask(index)&512) && rect.top<innerHeight;
      if (count!==previousCount && previousCount && (top>0 || atStart) && anchor<previousCount) {
        const old=Array.from(retained.values()).find(r=>r.position===anchor);
        const at=anchor+count-previousCount;
        if (old && at>=0 && at<count && ex.ex_list_bind(index,at) && read(ex.ex_row_key(index+1))===old.key) {
          hold=at;
          const target=prefix[at]+distance;
          if (inner) host.scrollTop=target;
          else scrollBy(0,target-top);
          top=target;
        }
      }
      const height=inner ? host.clientHeight : innerHeight;
      const bottom=top+height;
      // Reach the final row on intersection, excluding exact edge contact.
      // If it sits outside the ordinary viewport band, mount it separately.
      if (count && height && (ex.ex_event_mask(index)&1024))
        end=prefix[count-1]<bottom+afterMargin(height) && top<prefix[count];
      if (count>previousCount) reached=false;
      previousCount=count;
      first=Math.max(0,position(top)-2);
      last=Math.min(count,position(bottom)+(end ? 2 : 3));
    }
    let before=marker ? retained.values().next().value?.roots[0] || marker : parent.firstChild;
    for (let n=first;n<last || (end && n<count);++n) {
      if (n>=last) n=count-1;
      if (!ex.ex_list_bind(index,n)) break;
      if (!ex.ex_visible(index+1)) continue;
      const key=read(ex.ex_row_key(index+1));
      const row=retained.get(key) || {key,nodes:new Map(),roots:[]};
      row.position=n;
      const roots=update(row);
      // A measured composite owns its natural layout inside a separate
      // virtual position. Its children and handlers stay keyed to the data.
      if (virtual) {
        // Position the slot across the port. A button inside it keeps
        // its own preferred width, including on fixed-height lists.
        row.composite ??= grouped || ex.ex_kind(index+1)===3 ||
          ex.ex_kind(index+1)<=1 && ex.ex_height(index+1)>0 && roots[0].childElementCount>1;
        next.set(key,row);
        continue;
      }
      for (const root of roots) {
        if (root!==before) parent.insertBefore(root,before);
        before=root.nextSibling;
      }
      next.set(key,row);
    }
    // Keep keyboard focus when scrolling past a button. A changed or
    // removed key must never inherit another row's focus or click target.
    if (buttons && parent.contains(document.activeElement)) {
      for (const [key,row] of retained) {
        if (next.has(key) || !row.slot?.contains(document.activeElement)) continue;
        if (row.position<count && ex.ex_list_bind(index,row.position) &&
            ex.ex_visible(index+1) && read(ex.ex_row_key(index+1))===key) {
          update(row);
          next.set(key,row);
        }
        break;
      }
    }
    ex.ex_list_bind(index,-1);
    const slots=[];
    for (const [key,row] of retained) {
      if (next.has(key)) continue;
      if (INTERSECTIONS) for (const entry of row.nodes.values())
        if (entry.observing) retireIntersection(entry.el);
      for (const el of row.roots) el.remove();
      if (row.slot) {
        row.slot.remove();
        slots.push(row.slot);
      }
    }
    retained=next;
    if (!virtual) return;
    // Reuse only emptied slots, never another key's DOM or event state.
    // Keep overlapping rows attached, including their focus and selection.
    before=parent.firstChild;
    for (const row of next.values()) {
      let root=row.roots[0];
      if (row.composite) {
        if (!row.slot) {
          row.slot=slots.pop() || document.createElement('div');
          row.slot.append(root);
        }
        root=row.slot;
      }
      Object.assign(root.style,{position:'absolute',left:'0',right:'0',top:prefix[row.position]+'px'});
      if (grouped) {
        root.style.display='flow-root';
        root.dataset.sectionPos=row.position+1;
        root.toggleAttribute('data-section-end',row.position+1===count);
      } else if (root.getAttribute('role')!=='listitem') root.setAttribute('role','listitem');
      if (root.getAttribute('aria-posinset')!==String(row.position+1))
        root.setAttribute('aria-posinset',String(row.position+1));
      if (root.getAttribute('aria-setsize')!==String(count))
        root.setAttribute('aria-setsize',String(count));
      if (root!==before) {
        if (buttons && root.parentElement===parent && parent.moveBefore) parent.moveBefore(root,before);
        else parent.insertBefore(root,before);
      }
      before=root.nextSibling;
    }
    let changed=false;
    for (const {position:n,nodes,slot} of next.values()) {
      const h=(grouped ? slot : nodes.get(index+1).el).getBoundingClientRect().height;
      if (h && heights[n]!==h) {
        heights[n]=h;
        if (prefix[n+1]-prefix[n]!==h) changed=true;
      }
    }
    if (changed) {
      // Position the mounted band with its measured heights before the
      // first paint. The next frame may need to change the band itself.
      const old=prefix[hold];
      measure(count);
      if (hold>=0) port.scrollTop+=prefix[hold]-old;
      for (const {roots,slot,position:n} of next.values()) (slot || roots[0]).style.top=prefix[n]+'px';
      schedule();
    }
    // An estimate chooses the band, but transforms and measured row heights
    // decide what is visible. Report only after updating the mounted rows.
    if ((LIST_START || LIST_SCROLL) && (end || report || (ex.ex_event_mask(index)&512))) {
      const top=inner ? host.getBoundingClientRect().top+host.clientTop : 0;
      const bottom=top+port.clientHeight;
      let key=null,within=0,start=false;
      for (const row of next.values()) {
        const rect=row.roots[0].getBoundingClientRect();
        if (end && row.position===count-1)
          end=rect.bottom>top && rect.top<bottom+afterMargin(port.clientHeight);
        if (!rect.height || rect.top>=bottom || rect.bottom<=top) continue;
        if (key===null) {
          key=row.key;
          within=top-rect.top;
        }
        if (LIST_START && row.position===0 && startKey!==row.key && (ex.ex_event_mask(index)&512)) {
          startKey=row.key;
          start=true;
        }
      }
      if (LIST_SCROLL && report) {
        report=false;
        const ptr=write(JSON.stringify([port.scrollLeft,port.scrollTop,port.scrollWidth,port.scrollHeight,
          port.clientWidth,port.clientHeight,key,within]));
        if (ptr && ex.ex_event(index,(1<<30)+7,ptr)) refresh();
      }
      if (start && ex.ex_event(index,512,write(''))) refresh();
    }
    if (sampleEdges && end!==reached) {
      reached=end;
      if (end && ex.ex_event(index,1024,write(''))) refresh();
    }
  }
  if (virtual && CONTROL_COMMANDS) draw.reveal=({key,block,behavior,offset})=>{
    // A projected key is an expression, not necessarily the row index.
    // Resolve it against the current data, even outside the mounted band.
    const count=ex.ex_list_count(index);
    let n=0;
    try {
      for (;n<count;n++) {
        if (!ex.ex_list_bind(index,n)) return;
        if (matchesRowKey(ex,read,index+1,key)) break;
      }
    } finally { ex.ex_list_bind(index,-1); }
    if (n===count) return;
    function place() {
      measure(count);
      const y=inner ? host.scrollTop : -parent.getBoundingClientRect().top;
      const start=prefix[n], end=prefix[n+1]-(inner ? host.clientHeight : innerHeight);
      const nearest=Math.max(Math.min(start,end),Math.min(y,Math.max(start,end)));
      const target=block==='end'?end:block==='center'?(start+end)/2:block==='nearest'?nearest:start;
      const top=target+(offset??0);
      (inner ? host : window).scrollTo({top:inner ? top : scrollY+top-y,behavior:behavior??'auto'});
      draw();
    }
    const before=heights[n];
    place();
    // Newly measured rows may differ from the estimate. Settle an
    // immediate placement before delivering the next host command.
    if (behavior!=='smooth' && !offset && before!==heights[n] && ex.ex_list_count(index)===count) place();
  };
  return draw;
}
