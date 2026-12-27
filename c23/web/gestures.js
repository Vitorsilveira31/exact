// The C model owns committed transforms and row order. CSS changes during a
// pointer sequence are previews and must also be reversible on pointercancel.
// dragSample and dragVelocity come from the official Web host at build time.
const point = e => ({x:e.clientX, y:e.clientY});
const number = (s,key,fallback) => +(s.match(new RegExp('\\b'+key+'=([-.0-9]+)'))?.[1] ?? fallback);
const near = (stops,y) => stops.reduce((a,b) => Math.abs(b-y)<Math.abs(a-y) ? b : a);
const resist = (n,min,max,factor) => n<min ? min+(n-min)*factor : n>max ? max+(n-max)*factor : n;
const clamp = (n,min,max) => Math.max(min,Math.min(max,n));
const distance = (a,b) => Math.hypot(a.x-b.x,a.y-b.y);
function frame(points) {
  const [a,b] = points.values();
  return b ? { x:(a.x+b.x)/2, y:(a.y+b.y)/2, span:distance(a,b) } : { ...a, span:0 };
}

function attachGesture(el, spec, send) {
  const swipe = spec.startsWith('swipe('), photo = spec.startsWith('photo-transform(');
  const hold = spec.startsWith('long-press('), height = spec.startsWith('height-drag(');
  const sheet = spec.startsWith('detents(');
  if (!(swipe || photo || hold || height || sheet)) return;
  const stops = height ? spec.match(/detents=([-0-9. ]+)/)[1].split(/ +/).map(Number) :
    sheet ? spec.split(',').slice(1).map(Number).filter(Number.isFinite) : [];
  const knee = number(spec,'knee',64), resistance = number(spec,'resistance',0.2);
  const points = new Map();
  let active, timer;
  el.style.userSelect = 'none';
  el.style.touchAction = swipe ? 'pan-y' : 'none';
  if (photo) el.addEventListener('dblclick', () => send(4));
  el.addEventListener('pointerdown', e => {
    if (e.button || points.size>=(photo?2:1)) return;
    points.set(e.pointerId,point(e));
    if (e.isTrusted) el.setPointerCapture(e.pointerId);
    if (!active) {
      const { translate, scale, height: originalHeight } = el.style;
      const [x,y] = translate.split(' ').map(parseFloat);
      const scroll = sheet && e.target.closest('[data-scroll]');
      active = {
        original:{ translate, scale, height:originalHeight },
        x:x||0, y:height ? parseFloat(originalHeight) : y||0, scale:parseFloat(scale)||1,
        scroll, held:false, moved:false, samples:[[],[],[]],
      };
      if (hold) timer = setTimeout(() => {
        active.held = true;
        send(5);
      },number(spec,'duration',0.5)*1000);
    }
    active.last = frame(points);
    sample(e);
  });
  function sample(e) {
    [active.x,active.y,active.scale].forEach((n,i)=>dragSample(active.samples[i],e.timeStamp,n));
  }
  function move(e) {
    if (!points.has(e.pointerId)) return;
    points.set(e.pointerId,point(e));
    const a = active, p = frame(points);
    const dx = p.x - a.last.x, dy = p.y - a.last.y;
    if (!(dx || dy || p.span !== a.last.span)) return;
    if (photo && !a.started && !p.span) {
      // A single finger can still tap. The first sample outside the
      // four-pixel slop becomes the anchor for the photo pan.
      if (distance(p,a.last) < 4) return;
      a.started = true;
      a.last = p;
      return;
    }
    if (p.span) a.started = true;
    if (hold && !a.held) {
      if (distance(p,a.last)>10) clearTimeout(timer);
      return;
    }
    if (swipe) {
      a.x += dx;
      const min = spec.startsWith('swipe(right') ? 0 : -knee;
      const max = spec.startsWith('swipe(left') ? 0 : knee;
      el.style.translate = resist(a.x,min,max,resistance)+'px';
    } else if (height || sheet) {
      let delta = height ? -dy : dy;
      // At the upper detent, let the inner scroller consume the drag first.
      // Only the remainder moves the sheet once it returns to the top.
      if (a.scroll) {
        const shift = delta>0 ? Math.min(a.scroll.scrollTop,delta) :
          Math.min(0,delta+Math.max(0,a.y-stops[0]));
        a.scroll.scrollTop -= shift;
        delta -= shift;
      }
      a.y += delta;
      const target = resist(a.y,stops[0],stops.at(-1),resistance);
      if (height) el.style.height = Math.max(0,target)+'px';
      else el.style.translate = '0px '+target+'px';
    } else {
      a.x += dx;
      a.y += dy;
      if (p.span && a.last.span) {
        a.scale = clamp(a.scale*p.span/a.last.span,number(spec,'min-scale',0.1),number(spec,'max-scale',10));
        el.style.scale = String(a.scale);
      }
      el.style.translate = a.x+'px '+a.y+'px';
    }
    a.moved = true;
    a.last = p;
    sample(e);
  }
  function finish(e) {
    if (!points.has(e.pointerId)) return;
    const cancelled = e.type !== 'pointerup';
    if (!cancelled) move(e);
    points.delete(e.pointerId);
    if (points.size && !cancelled) { active.last = frame(points); return; }
    clearTimeout(timer);
    points.clear();
    const a = active;
    active = null;
    const preview = {translate:el.style.translate,height:el.style.height,scale:el.style.scale};
    Object.assign(el.style,a.original);
    if (!cancelled && a.moved) {
      const [vx,vy,vs] = a.samples.map(s=>dragVelocity(s,e.timeStamp));
      if (swipe) {
        const direction = a.x < 0 ? 1 : 2;
        const allowed = !spec.startsWith(direction === 1 ? 'swipe(right' : 'swipe(left');
        const commit = allowed && Math.abs(a.x) >= knee;
        const distance = commit ? number(spec,'commit',0) : 0;
        el.style.translate = Math.sign(a.x)*distance+'px';
        if (commit) send(direction);
      }
      if (photo) send(3,a.x,a.y,a.scale,vx,vy,vs);
      if (hold && a.held) send(6,0,0,1,vx,vy);
      if (height || sheet) send(height?7:8,0,near(stops,a.y+vy*0.15),1,0,vy);
    }
    if (a.moved && !matchMedia('(prefers-reduced-motion:reduce)').matches) {
      const settled = Object.fromEntries(Object.keys(preview).map(k=>[k,el.style[k]]));
      el.animate([preview,settled],{duration:250,easing:'cubic-bezier(.2,.85,.3,1.1)'});
    }
  }
  el.addEventListener('pointermove',move);
  for (const type of ['pointerup','pointercancel','lostpointercapture']) el.addEventListener(type,finish);
}

// Grip-only reorder. A fixed preview leaves the measured list slots in place,
// including a completely empty destination. Commit through the destination.
function attachReorder(lists, drop) {
  document.addEventListener('pointerdown',e=>{
    const grip = e.target.closest('[data-reorderfor]');
    if (!grip || !e.isPrimary || e.button) return;
    const row = grip.closest('[data-row-key]'), from = row?.parentElement;
    if (!lists.has(from) || from.id!==grip.dataset.reorderfor) return;
    const key = row.dataset.rowKey, group = from.dataset.reordergroup;
    const candidates = [...lists.keys()].filter(n=>n===from || (group && group===n.dataset.reordergroup));
    const rect = row.getBoundingClientRect();
    const preview = row.cloneNode(true);
    preview.setAttribute('aria-hidden','true');
    for (const n of [preview,...preview.querySelectorAll('[data-testid]')]) n.removeAttribute('data-testid');
    Object.assign(preview.style,{
      pointerEvents:'none', position:'fixed', left:rect.left+'px', top:rect.top+'px',
      width:rect.width+'px', height:rect.height+'px', opacity:'.9', zIndex:'1', margin:'0',
    });
    let target, before, marker, next, cursor = e;
    const mark = document.createElement('div');
    Object.assign(mark.style,{position:'fixed',height:'2px',background:'Highlight',pointerEvents:'none',zIndex:'2'});
    function tick() {
      const {clientX:x, clientY:y} = cursor;
      const dx=x-e.clientX, dy=y-e.clientY;
      if (!preview.isConnected && Math.hypot(dx,dy)<4) return;
      if (!preview.isConnected) {
        marker = row.style.opacity;
        row.style.opacity = '.35';
        document.body.append(preview,mark);
      }
      preview.style.translate = dx+'px '+dy+'px';
      target = candidates.find(n=>{
        const b=n.getBoundingClientRect();
        return b.left<=x && x<=b.right && b.top<=y && y<=b.bottom;
      });
      mark.hidden = !target;
      if (!target) return;
      const box = target.getBoundingClientRect();
      target.scrollTop += y<box.top+20 ? -8 : y>box.bottom-20 ? 8 : 0;
      const rows = [...target.children].filter(r=>r!==row && r.dataset.rowKey && r.offsetHeight);
      before = rows.find(n=>{ const b=n.getBoundingClientRect(); return y<b.top+b.height/2; });
      const line = before?.getBoundingClientRect().top ?? rows.at(-1)?.getBoundingClientRect().bottom ?? box.top;
      Object.assign(mark.style,{ left:box.left+'px', top:line+'px', width:box.width+'px' });
      next = requestAnimationFrame(tick);
    }
    function move(ev) {
      if (ev.pointerId!==e.pointerId) return;
      cursor = ev;
      cancelAnimationFrame(next);
      tick();
    }
    function finish(ev) {
      if (ev.pointerId!==e.pointerId) return;
      if (ev.type==='pointerup') move(ev);
      cancelAnimationFrame(next);
      hooks.abort();
      if (!preview.isConnected) return;
      row.style.opacity = marker;
      preview.remove(); mark.remove();
      if (target && ev.type==='pointerup' && row.dataset.rowKey===key)
        drop(lists.get(target),key,before?.dataset.rowKey||'',from.id);
    }
    const hooks = new AbortController();
    grip.setPointerCapture(e.pointerId);
    grip.addEventListener('pointermove',move,{signal:hooks.signal});
    for (const type of ['pointerup','pointercancel','lostpointercapture'])
      grip.addEventListener(type,finish,{signal:hooks.signal});
    e.preventDefault();
  });
}

export function gestures(ex,read,write,refresh) {
  const lists = new Map();
  const swipes = new Map();
  attachReorder(lists,(to,key,before,from)=>{
    // All three NUL-terminated arguments share one C scratch buffer.
    const a = write(key,0,340), b = write(before,340,680), c = write(from,680);
    if (a && b && c && ex.ex_reorder(to,a,b,c)) refresh();
  });
  return {
    attach(el,i,tag,attrs) {
      const mask = ex.ex_gesture_mask(i);
      if (tag==='scroll') el.dataset.scroll = '';
      if (tag==='list') {
        lists.set(el,i);
        el.setAttribute('role','list');
      }
      const spec = attrs['data-exact-gesture'];
      if (spec?.startsWith('swipe(')) swipes.set(i,read(ex.ex_row_key(i)));
      if (spec && mask) attachGesture(el,spec,(kind,x=0,y=0,scale=1,vx=0,vy=0,vs=0)=>{
        if ((mask & (1<<kind)) && ex.ex_gesture(i,kind,x,y,scale,vx,vy,vs)) refresh();
      });
    },
    row(el,i) {
      if (swipes.has(i)) {
        const key = read(ex.ex_row_key(i));
        if (key !== swipes.get(i)) {
          el.style.removeProperty('translate');
          swipes.set(i,key);
        }
      }
      if (!lists.has(el.parentElement)) return;
      el.setAttribute('role','listitem');
      el.dataset.rowKey = read(ex.ex_row_key(i));
    },
  };
}
