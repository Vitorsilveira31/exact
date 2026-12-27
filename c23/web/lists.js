import { describe } from './props.js';

// Each visible text row is bound only while we copy its DOM attributes.
// Rows outside the viewport have no DOM, including after a page is appended.
export function attachList(ex, index, el, read, write, refresh) {
  const surface = document.createElement('div');
  surface.style.position = 'relative';
  el.setAttribute('role','list');
  el.append(surface);
  let queued, inside = false;
  function schedule() {
    if (!queued) queued = requestAnimationFrame(draw);
  }
  function draw() {
    queued = 0;
    const count = ex.ex_list_count(index);
    const offset = row => ex.ex_list_offset(index, row);
    const height = offset(count);
    surface.style.height = height+'px';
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
      if (LOCAL_CHAT) {
        const wrapper=document.createElement('div');
        wrapper.setAttribute('role','listitem');
        wrapper.setAttribute('aria-posinset',String(row+1));
        wrapper.setAttribute('aria-setsize',String(count));
        Object.assign(wrapper.style,{position:'absolute',left:'0',right:'0',top:offset(row)+'px'});
        const nodes=new Map([[index,wrapper]]);
        for (let i=index+1;i<ex.ex_list_end(index);i++) {
          if (!ex.ex_visible(i)) continue;
          const { name, attrs, style, text }=describe(ex, read, i);
          const el=document.createElement(name);
          for (const key in attrs) el.setAttribute(key,attrs[key]);
          for (const key in style) el.style.setProperty(key,style[key]);
          el.textContent=text;
          if (ex.ex_pressable(i)) el.addEventListener('click',()=>{
            if (ex.ex_list_bind(index,row) && ex.ex_press(i)) refresh();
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
    surface.replaceChildren(page);
    let margin = 0;
    for (let j=0; j<ex.ex_style_count(index); ++j) {
      if (read(ex.ex_style_key(index,j)) !== 'reach-margin') continue;
      const value = read(ex.ex_style_value(index,j)).trim().split(/\s+/).at(-1);
      margin = parseFloat(value) * (value.endsWith('%') ? el.clientHeight/100 : 1);
    }
    const now = count>0 && height-bottom <= margin;
    if (now === inside) return;
    inside = now;
    if (now && ex.ex_event(index,1024,write(''))) refresh();
  }
  el.addEventListener('scroll',schedule,{passive:true});
  new ResizeObserver(schedule).observe(el);
  return schedule;
}

export function timers(ex,refresh) {
  const pending = new Map();
  return () => {
    for (let i=0; i<ex.ex_timer_count(); ++i) {
      const token = ex.ex_timer_token(i), delay = ex.ex_timer_delay(i);
      const old = pending.get(i);
      if (old?.token === token && delay>=0) continue;
      if (old) {
        if (SENTRY) cancelAnimationFrame(old.handle);
        else clearTimeout(old.handle);
        pending.delete(i);
      }
      if (delay < 0) continue;
      const fire = () => {
        if (token !== ex.ex_timer_token(i)) return;
        pending.delete(i);
        if (SENTRY) ex.ex_set_time(Math.floor(performance.now()));
        if (ex.ex_timer_fire(i)) refresh();
      };
      const handle = SENTRY ? requestAnimationFrame(fire) : setTimeout(fire,delay);
      pending.set(i,{token,handle});
    }
  };
}
