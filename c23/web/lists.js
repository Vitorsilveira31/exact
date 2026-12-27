import { clickNode, describe } from './props.js';
import { attachRows } from './rows.js';

// Each visible text row is bound only while we copy its DOM attributes.
// Rows outside the viewport have no DOM, including after a page is appended.
export function attachList(ex, index, el, read, write, refresh,desktop) {
  const localGrid = FILES || SHEET;
  const projected=PROJECTED && PROJECTED.includes(index);
  const eager=projected && !Array.from({length:ex.ex_style_count(index)},(_,i)=>i)
    .some(i=>read(ex.ex_style_key(index,i))==='virtualized' && read(ex.ex_style_value(index,i))==='true');
  if (projected && read(ex.ex_tag(index))==='range') {
    // The marker preserves the range's position without a layout wrapper.
    const marker=document.createComment('');
    el.replaceWith(marker);
    return attachRows(ex,index,marker.parentNode,read,write,refresh,false,marker);
  }
  if (projected) return attachRows(ex,index,el,read,write,refresh,!eager);
  const templated=CHAT_HISTORY || FIELDBOOK || localGrid || SHOP;
  const surface = document.createElement('div');
  surface.style.position = 'relative';
  el.setAttribute('role','list');
  el.append(surface);
  let queued, inside = false;
  function schedule() {
    if (!queued) queued = requestAnimationFrame(draw);
  }
  // The history lists have sorted numeric message or line keys. Keep a
  // pending destination until the virtual row can be measured and shown.
  let destination, geometry, sizes;
  if (CHAT_HISTORY || localGrid) schedule.reveal=args=>{ destination=args; schedule(); };
  function reveal(count,offset) {
    if (!destination) return;
    const {key,block,offset:shift=0}=destination;
    let lo=0,hi=count;
    if (localGrid) {
      // Files uses opaque entry IDs. The two auxiliary lists address
      // their rows by position, independent of any displayed filename.
      if (el.id==='entries') {
        while (lo<count && read(ex.ex_list_key(index,lo))!==String(key)) lo++;
      } else lo=Number(key);
      if (!(lo>=0 && lo<count)) return;
    } else while (lo<hi) {
      const mid=(lo+hi)>>>1;
      if (Number(read(ex.ex_list_key(index,mid)))<Number(key)) lo=mid+1;
      else hi=mid;
    }
    if (!localGrid && (lo===count || read(ex.ex_list_key(index,lo))!==String(key))) return;
    const top=offset(lo), end=offset(lo+1)-el.clientHeight;
    if (block==='start' || top<el.scrollTop) el.scrollTop=top+shift;
    else if (block==='end' || end>el.scrollTop) el.scrollTop=end+shift;
  }
  function draw() {
    queued = 0;
    if (templated && !el.clientHeight) return;
    const count = ex.ex_list_count(index);
    let offset = row => ex.ex_list_offset(index, row);
    if ((CHAT_HISTORY || FIELDBOOK || SHOP || (localGrid && el.id==='reader')) && count && el.id!=='timeline') {
      // A long message or a wrapped source line can exceed its estimate.
      // Only the visible rows are mounted. Prefixes use their last measured
      // heights and an estimate for rows not yet seen at this width.
      const identity=[ex.ex_list_version(index),el.clientWidth,el.getAttribute('aria-label'),count].join(':');
      const estimate=offset(1);
      if (geometry!==identity) {
        geometry=identity;
        sizes=new Float64Array(count).fill(estimate);
      }
      const prefix=new Float64Array(count+1);
      for (let row=0;row<count;row++) prefix[row+1]=prefix[row]+sizes[row];
      offset=row=>prefix[row];
    }
    const height = offset(count);
    surface.style.height = height+'px';
    if (CHAT_HISTORY || localGrid) reveal(count,offset);
    let left=0, right=count;
    const first = el.scrollTop, bottom = first + el.clientHeight;
    while (left < right) {
      const mid = (left + right) >>> 1;
      if (offset(mid+1) <= first) left = mid + 1;
      else right = mid;
    }
    const page = document.createDocumentFragment();
    for (let row=left; row<count && offset(row)<bottom; ++row) {
      if (!ex.ex_list_bind(index,row)) break;
      if (LOCAL_CHAT || templated) {
        const wrapper=document.createElement('div');
        wrapper.setAttribute('role','listitem');
        wrapper.setAttribute('aria-posinset',String(row+1));
        wrapper.setAttribute('aria-setsize',String(count));
        Object.assign(wrapper.style,{position:'absolute',left:'0',right:'0',top:offset(row)+'px',
          display:'flex',flexDirection:'column'});
        const nodes=new Map([[index,wrapper]]);
        const key=(FIELDBOOK || localGrid || SHOP) && read(ex.ex_list_key(index,row));
        for (let i=index+1;i<ex.ex_list_end(index);i++) {
          if (!ex.ex_visible(i)) continue;
          const { name, attrs, style, text }=describe(ex, read, i);
          if (SHOP && name==='img') attrs.src='data:,';
          const el=document.createElement(name);
          for (const key in attrs) el.setAttribute(key,attrs[key]);
          for (const key in style) el.style.setProperty(key,style[key]);
          el.textContent=text;
          if (localGrid && name==='button') desktop.row(el,index,row,key,i);
          else if (ex.ex_pressable(i)) el.addEventListener('click',event=>{
            if ((FIELDBOOK || SHOP) && read(ex.ex_list_key(index,row))!==key) return;
            if (ex.ex_list_bind(index,row) && clickNode(ex,i,event)) refresh();
            ex.ex_list_bind(index,-1);
          });
          nodes.get(ex.ex_parent(i)).append(el);
          nodes.set(i,el);
        }
        page.append(wrapper);
        continue;
      }
      const { name, attrs, style, text } = describe(ex, read, index+1);
      const node = document.createElement(name);
      node.setAttribute('role','listitem');
      node.setAttribute('aria-posinset',String(row+1));
      node.setAttribute('aria-setsize',String(count));
      for (const key in attrs) node.setAttribute(key,attrs[key]);
      for (const key in style) node.style.setProperty(key,style[key]);
      Object.assign(node.style,{position:'absolute',left:'0',right:'0',top:offset(row)+'px'});
      node.textContent = text;
      page.append(node);
    }
    ex.ex_list_bind(index,-1);
    if (!(FIELDBOOK || localGrid) || page.childNodes.length!==surface.childNodes.length ||
        [...page.childNodes].some((node,i)=>!node.isEqualNode(surface.childNodes[i]))) surface.replaceChildren(page);
    if (templated) {
      let changed=false;
      if (sizes) {
        const rows=Array.from(surface.children);
        for (const [i,row] of rows.entries()) {
          const h=row.getBoundingClientRect().height+(FIELDBOOK ? ex.ex_gap(index) : 0);
          if (h && sizes[left+i]!==h) { sizes[left+i]=h; changed=true; }
        }
        // Paint this frame with the measured positions. The next draw
        // recalculates the scroll extent and which rows fit in the viewport.
        if (changed) {
          let top=offset(left);
          for (const [i,row] of rows.entries()) {
            row.style.top=top+'px';
            top+=sizes[left+i];
          }
        }
      }
      if (changed) schedule();
      else destination=null;
      if (!SHOP) return;
    }
    let margin = 0;
    for (let j=0; j<ex.ex_style_count(index); ++j) {
      if (read(ex.ex_style_key(index,j)) !== 'reach-margin') continue;
      const value = read(ex.ex_style_value(index,j)).trim().split(/\s+/).at(-1);
      margin = parseFloat(value) * (value.endsWith('%') ? el.clientHeight/100 : 1);
    }
    const now = count>0 && height-bottom <= margin;
    if (now === inside) return;
    inside = now;
    if (now && (SHOP ? ex.ex_shop_more(index) : ex.ex_event(index,1024,write('')))) refresh();
  }
  el.addEventListener('scroll',schedule,{passive:true});
  new ResizeObserver(schedule).observe(el);
  return schedule;
}

export function timers(ex,refresh,sampleClock) {
  const pending = new Map();
  return () => {
    for (let i=0; i<ex.ex_timer_count(); ++i) {
      const token = ex.ex_timer_token(i), delay = ex.ex_timer_delay(i);
      const frame = FRAME_TASKS && FRAME_TASKS[i];
      const old = pending.get(i);
      if (old?.token === token && delay>=0) continue;
      if (old) {
        if (frame) cancelAnimationFrame(old.handle);
        else clearTimeout(old.handle);
        pending.delete(i);
      }
      if (delay < 0) continue;
      const fire = () => {
        if (token !== ex.ex_timer_token(i)) return;
        pending.delete(i);
        sampleClock();
        if (ex.ex_timer_fire(i)) refresh();
      };
      const handle = frame ? requestAnimationFrame(fire) : setTimeout(fire,delay);
      pending.set(i,{token,handle});
    }
  };
}
