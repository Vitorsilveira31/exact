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

// A PanEvent identifies the winning clause, not the node. A layout pan
// has no gesture declaration and keeps using attachLayoutPan below.
function declaredPans(clauses) {
  const pans=[];
  for (const [index,s] of clauses.entries()) {
    if (!/^pan(?:\(|$)/.test(s)) continue;
    const axis=s.match(/^pan\((x|y|horizontal|vertical)\b/)?.[1];
    const slop=+(s.match(/[(,]slop=([.\d]+)/)?.[1]??4);
    const cross=number(s,'cross-slop',Infinity);
    const waits=clauses.some(rule=>{
      const pair=rule.match(/^sequence\((\d+),(\d+)\)$/);
      return pair && +pair[2]===index && clauses[+pair[1]]?.startsWith('long-press');
    });
    pans.push({index,axis,slop,cross,waits});
  }
  return pans;
}

// With cross-slop, compare where each boundary was reached along the
// segment. One sample can cross both boundaries.
function panThreshold(pan,prev,dx,dy) {
  const vertical=pan.axis==='y' || pan.axis==='vertical';
  const [along,across]=vertical ? [dy,dx] : [dx,dy];
  if (pan.cross===Infinity) {
    if (Math.hypot(dx,dy)<pan.slop) return;
    return !pan.axis || Math.abs(across)<=Math.abs(along)+1e-9;
  }
  function reached(from,to,limit) {
    if (Math.abs(to)<limit) return Infinity;
    from*=Math.sign(to);
    return from>=limit ? 0 : (limit-from)/(Math.abs(to)-from);
  }
  const a=reached(vertical?prev.y:prev.x,along,pan.slop);
  const b=reached(vertical?prev.x:prev.y,across,pan.cross);
  if (a!==Infinity || b!==Infinity) return a<=b;
}

// Declared pans use motion/src/velocity.rs. Its weighted fit uses absolute
// seconds. Changing the origin to release time (as layout pans do) can
// round a different way, and a Contract may display the raw velocity.
function panVelocity(samples,now) {
  now/=1000;
  const recent=samples.filter(([t])=>now-t<=0.1);
  if (recent.length<2) return 0;
  let sw=0,st=0,sx=0;
  for (const [t,x] of recent) {
    const w=1-(now-t)/0.1;
    sw+=w;
    st+=w*t;
    sx+=w*x;
  }
  const mt=st/sw,mx=sx/sw;
  let stt=0,stx=0;
  for (const [t,x] of recent) {
    const w=1-(now-t)/0.1,dt=t-mt;
    stt+=w*dt*dt;
    stx+=w*dt*(x-mx);
  }
  return stt>0 ? clamp(stx/stt,-12000,12000) : 0;
}

// A tap is recognized from pointer samples, not the browser's mouse-only
// dblclick. Slop stays in viewport coordinates. Only the last release is
// converted to the padding edge by the upstream Web host's tapPosition.
function tapTargets(ex,read) {
  const targets=new Map(), waiting=new Map();
  let live=true;
  window.addEventListener('pagehide',()=>{ live=false; waiting.clear(); });
  function key(i) {
    if (!ex.ex_visible(i) || ex.ex_disabled(i)) return null;
    const row=read(ex.ex_row_key(i));
    if (!row) return i;
    let root=i;
    while (ex.ex_parent(root)>=0 && read(ex.ex_row_key(ex.ex_parent(root)))===row)
      root=ex.ex_parent(root);
    return JSON.stringify([ex.ex_parent(root),row,i-root]);
  }
  function row(i) {
    const target=targets.get(i);
    if (!target) return;
    const before=target.key;
    target.key=key(i);
    if (target.key===before) return;
    target.down=null;
    // A keyed item can move to another compiled slot on this update.
    if (!waiting.has(before)) return;
    for (const j of targets.keys()) if (key(j)===before) return;
    waiting.delete(before);
  }
  function attach(el,i,spec,send) {
    const tap=spec.replace(/\s/g,'').split(/;|,(?=[a-z-]+\()/)
      .find(s=>s.startsWith('tap(') && number(s,'taps',1)>=2);
    if (!tap) return;
    const required=number(tap,'taps',1), slop=number(tap,'slop',4);
    const duration=number(tap,'max-duration',0.35)*1000, gap=number(tap,'gap',0.30)*1000;
    const target={key:key(i)};
    targets.set(i,target);
    if (!el.style.touchAction) el.style.touchAction=tap.includes('scroll=block') ? 'pinch-zoom' : 'manipulation';
    el.addEventListener('pointerdown',e=>{
      const id=target.key;
      if (!live || id===null || e.button || el.closest('[inert],[hidden]')) return;
      const prev=waiting.get(id);
      waiting.delete(id);
      const continuing=prev && e.timeStamp-prev.time<=gap;
      if (target.down || (continuing && distance(prev,point(e))>40)) {
        target.down=null;
        return;
      }
      const down=target.down={...point(e),time:e.timeStamp};
      const hooks=new AbortController();
      const sample=event=>{
        if (event.pointerId!==e.pointerId) return;
        if (event.type==='lostpointercapture' && event.target!==el) return;
        const valid=live && down===target.down && distance(down,point(event))<=slop &&
          event.timeStamp-down.time<=duration;
        if (valid && event.type==='pointermove') return;
        hooks.abort();
        if (down===target.down) target.down=null;
        if (!valid || event.type!=='pointerup') return;
        const count=continuing ? prev.count+1 : 1;
        if (count<required) waiting.set(id,{...point(event),count,time:event.timeStamp});
        else {
          const [x,y]=tapPosition(el,event);
          if (Number.isFinite(Math.fround(x)) && Number.isFinite(Math.fround(y))) send(4,x,y);
        }
      };
      for (const type of ['pointermove','pointerup','pointercancel','lostpointercapture'])
        window.addEventListener(type,sample,{capture:true,signal:hooks.signal});
      if (e.isTrusted && e.target===el) el.setPointerCapture(e.pointerId);
    });
  }
  return {attach,row};
}

function attachGesture(el, spec, send, owner=el) {
  const swipe = spec.startsWith('swipe('), photo = spec.startsWith('photo-transform(');
  const clauses=spec.replace(/\s/g,'').split(';');
  const pans=declaredPans(clauses);
  const hold=clauses.find(s=>/^long-press(?:\(|$)/.test(s)), height = spec.startsWith('height-drag(');
  const sheet = spec.startsWith('detents(');
  if (!(swipe || photo || hold || pans.length || height || sheet)) return;
  const stops = height ? spec.match(/detents=([-0-9. ]+)/)[1].split(/ +/).map(Number) :
    sheet ? spec.split(',').slice(1).map(Number).filter(Number.isFinite) : [];
  const knee = number(spec,'knee',64), resistance = number(spec,'resistance',0.2);
  const points = new Map();
  let active, timer;
  el.style.userSelect = 'none';
  el.style.touchAction = swipe ? 'pan-y' : 'none';
  el.addEventListener('pointerdown', e => {
    if (el.matches(':disabled') || el.closest('[inert],[hidden]')) return;
    if (e.button || points.size>=(photo?2:1)) return;
    if (photo || swipe) e.preventDefault();
    points.set(e.pointerId,point(e));
    if (e.isTrusted) el.setPointerCapture(e.pointerId);
    if (!active) {
      const { translate, scale, height: originalHeight } = owner.style;
      const [x,y] = translate.split(' ').map(parseFloat);
      const scroll = sheet && e.target.closest('[data-scroll]');
      active = {
        original:{ translate, scale, height:originalHeight },
        x:x||0, y:height ? parseFloat(originalHeight) : y||0, scale:parseFloat(scale)||1,
        scroll, held:false, moved:false, samples:[[],[],[]],
      };
      if (owner!==el) {
        const rect=owner.getBoundingClientRect();
        active.cx=rect.x+rect.width/2-active.x;
        active.cy=rect.y+rect.height/2-active.y;
      }
      if (pans.length) {
        active.start=point(e);
        active.previous={x:0,y:0};
        active.candidates=pans.slice();
      }
      if (hold) timer = setTimeout(() => {
        active.held = true;
        send(5);
      },number(hold,'duration',0.4)*1000);
    }
    active.last = frame(points);
    sample(e);
  });
  function sample(e) {
    if (pans.length) {
      const origin=active.anchor || active.start;
      dragSample(active.samples[0],e.timeStamp/1000,e.clientX-origin.x);
      dragSample(active.samples[1],e.timeStamp/1000,e.clientY-origin.y);
      return;
    }
    [active.x,active.y,active.scale].forEach((n,i)=>dragSample(active.samples[i],e.timeStamp,n));
  }
  function move(e) {
    if (!points.has(e.pointerId)) return;
    points.set(e.pointerId,point(e));
    const a = active, p = frame(points);
    const dx = p.x - a.last.x, dy = p.y - a.last.y;
    if (hold && !a.held && distance(p,a.start || a.last)>number(hold,'slop',10)) clearTimeout(timer);
    if (pans.length) {
      sample(e);
      if (!a.anchor) {
        // A lift may carry the last movement but cannot begin a pan.
        if (e.type==='pointerup') return;
        const x=p.x-a.start.x,y=p.y-a.start.y;
        for (const pan of a.candidates) {
          const accepted=panThreshold(pan,a.previous,x,y);
          if (accepted===false) a.candidates=a.candidates.filter(c=>c!==pan);
          if (!accepted || (pan.waits && !a.held)) continue;
          a.anchor=p;
          a.clause=pan.index;
          // The crossing sample absorbs the slop. Earlier velocity
          // samples must stay in the same coordinate system.
          for (const row of a.samples[0]) row[1]-=x;
          for (const row of a.samples[1]) row[1]-=y;
          break;
        }
        a.previous={x,y};
        if (!a.anchor) return;
      }
      a.x=p.x-a.anchor.x;
      a.y=p.y-a.anchor.y;
      a.moved=true;
      owner.style.translate=a.x+'px '+a.y+'px';
      return;
    }
    if (hold) return;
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
        const prev=a.scale;
        a.scale = clamp(a.scale*p.span/a.last.span,number(spec,'min-scale',0.1),number(spec,'max-scale',10));
        if (owner!==el) {
          // Preserve the local point under the pinch midpoint.
          a.x+=(p.x-a.cx-a.x)*(1-a.scale/prev);
          a.y+=(p.y-a.cy-a.y)*(1-a.scale/prev);
        }
        owner.style.scale = String(a.scale);
      }
      owner.style.translate = a.x+'px '+a.y+'px';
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
    if (a.moved) Object.assign(owner.style,a.original);
    if (!cancelled && a.moved) {
      const velocity = a.anchor ? panVelocity : dragVelocity;
      const [vx,vy,vs] = a.samples.map(s=>velocity(s,e.timeStamp));
      if (swipe) {
        const direction = a.x < 0 ? 1 : 2;
        const allowed = !spec.startsWith(direction === 1 ? 'swipe(right' : 'swipe(left');
        const commit = allowed && Math.abs(a.x) >= knee;
        const distance = commit ? number(spec,'commit',0) : 0;
        el.style.translate = Math.sign(a.x)*distance+'px';
        if (commit) send(direction);
      }
      if (photo) send(3,a.x,a.y,a.scale,vx,vy,vs);
      if (a.anchor) send(6,a.x,a.y,1,vx,vy,a.clause);
      if (height || sheet) send(height?7:8,0,near(stops,a.y+vy*0.15),1,0,vy);
    }
    if (owner===el && a.moved && !matchMedia('(prefers-reduced-motion:reduce)').matches) {
      const settled = Object.fromEntries(Object.keys(preview).map(k=>[k,el.style[k]]));
      el.animate([preview,settled],{duration:250,easing:'cubic-bezier(.2,.85,.3,1.1)'});
    }
  }
  el.addEventListener('pointermove',move);
  for (const type of ['pointerup','pointercancel','lostpointercapture']) el.addEventListener(type,finish);
  return () => finish({type:'pointercancel',pointerId:points.keys().next().value});
}

// Grip-only reorder. A fixed preview leaves the measured list slots in place,
// including a completely empty destination. Commit through the destination.
function attachReorder(lists, drop) {
  let held;
  function releaseGrip() {
    if (!held) return;
    held.grip.setAttribute('aria-pressed','false');
    held=null;
  }
  document.addEventListener('focusout',e=>{ if (held?.grip===e.target) releaseGrip(); });
  document.addEventListener('keydown',e=>{
    const grip=e.target.closest('[data-reorderfor]');
    if (!grip || grip.matches(':disabled') || grip.closest('[inert]')) return;
    const row=grip.closest('[data-row-key]'), from=row?.parentElement;
    if (!lists.has(from) || from.id!==grip.dataset.reorderfor) return;
    const rows=[...from.children].filter(n=>n.dataset.rowKey && n.offsetHeight);
    if (!held) {
      if (e.key!==' ' && e.key!=='Enter') return;
      held={grip,index:rows.indexOf(row)};
      grip.setAttribute('aria-pressed','true');
    } else if (held.grip!==grip) return;
    else if (/^Arrow(Left|Up|Right|Down)$/.test(e.key)) {
      held.index=clamp(held.index+(/Left|Up/.test(e.key)?-1:1),0,rows.length-1);
    } else if ([' ','Enter','Escape'].includes(e.key)) {
      const before=rows.filter(n=>n!==row)[held.index];
      releaseGrip();
      if (e.key!=='Escape') drop(lists.get(from),row.dataset.rowKey,before?.dataset.rowKey||'',from.id);
    } else return;
    e.preventDefault();
  });
  document.addEventListener('pointerdown',e=>{
    const grip = e.target.closest('[data-reorderfor]');
    if (!grip || grip.matches(':disabled') || grip.closest('[inert]') || !e.isPrimary || e.button) return;
    const row = grip.closest('[data-row-key]'), from = row?.parentElement;
    if (!lists.has(from) || from.id!==grip.dataset.reorderfor) return;
    releaseGrip();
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
        grip.setAttribute('aria-pressed','true');
        document.getSelection()?.removeAllRanges();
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
      grip.setAttribute('aria-pressed','false');
      row.style.opacity = marker;
      preview.remove(); mark.remove();
      if (target && !grip.matches(':disabled') && ev.type==='pointerup' && row.dataset.rowKey===key)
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
  const taps = TAPS && tapTargets(ex,read);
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
      const send=(kind,x=0,y=0,scale=1,vx=0,vy=0,vs=0)=>{
        if ((mask & (1<<kind)) && ex.ex_gesture(i,kind,x,y,scale,vx,vy,vs)) refresh();
      };
      if (spec && mask) attachGesture(el,spec,send);
      if (TAPS && spec && (mask&(1<<4))) taps.attach(el,i,spec,send);
      if (LAYOUT_PANS && (ex.ex_event_mask(i)&32)) {
        attachLayoutPan(el,'pan',({detail})=>{ if (ex.ex_pointer(i,32,...detail)) refresh(); });
        if (mask & (1<<10)) attachLayoutPan(el,'pancancel',()=>send(10));
        if (mask & (1<<6)) attachLayoutPan(el,'panrelease',({detail})=>send(6,0,0,1,...detail));
      }
      if (HEIGHT_HANDLES && attrs['data-exact-height-for']) queueMicrotask(()=>{
        const id=attrs['data-exact-height-for'];
        const target=el.parentElement?.closest('#'+CSS.escape(id));
        if (!target) return;
        target.dataset.exactHeightTarget=id;
        attachHeightDrag(el,({height,velocity})=>send(7,0,height,1,0,velocity));
      });
      if (PHOTO_HANDLES && attrs['data-transformdragfor']) queueMicrotask(()=>{
        const target=el.parentElement?.closest('#'+CSS.escape(attrs['data-transformdragfor']));
        const clip=target?.parentElement;
        if (!clip) return;
        el.$tgeometry=(w,h,pw,ph)=>send(9,w,h,1,pw,ph);
        el.$trelease=(...values)=>send(3,...values);
        const stop=attachGesture(el,'photo-transform()',(_, ...args)=>el.$trelease(...args),target);
        let disconnect;
        function mount() {
          stop();
          disconnect?.();
          if (el.isConnected) disconnect=observePhotoGeometry(el,target,clip,stop);
        }
        mount();
        new MutationObserver(mount).observe(target,{childList:true});
        const observer=new MutationObserver(stop);
        for (const owner of [el,target,clip]) observer.observe(owner,{attributeFilter:['data-k']});
      });
      if (attrs['data-reorderfor']) el.tabIndex=0;
    },
    row(el,i) {
      if (TAPS) taps.row(i);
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
