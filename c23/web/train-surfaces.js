// Caltrain's map geometry follows apps/caltrain/data/src/map.rs. The
// contract lays out the labels over a transparent, device-scaled bitmap.
export function map(el) {
  const canvas=document.createElement('canvas');
  canvas.setAttribute('aria-hidden','true');
  el.prepend(canvas);
  function draw() {
    const {station,progress,em}=el.dataset;
    const rows=Array.from(el.querySelectorAll('[data-testid^="map-"]')).filter(
      n=>!n.dataset.testid.startsWith('map-name-'));
    const w=el.clientWidth, h=el.clientHeight, ratio=devicePixelRatio;
    if (!w || !h || !rows.length) return;
    canvas.width=Math.round(w*ratio);
    canvas.height=Math.round(h*ratio);
    const ctx=canvas.getContext('2d');
    ctx.scale(ratio,ratio);
    const top=16+.625*em, extent=h-2*top, k=em/16;
    ctx.fillStyle='#bfbfbf';
    ctx.fillRect(w/2-1.5*k,top,3*k,extent);
    const i=rows.findIndex(row=>row.dataset.testid==='map-'+station);
    if (i<0 || !(progress>=0 && progress<=1)) return;
    const start=Math.min(i+1,rows.length-1);
    const y=top+extent*(start+(i-start)*progress)/Math.max(1,rows.length-1);
    ctx.fillStyle='#2980e6';
    ctx.fillRect(w/2-23*k,y-5*k,10*k,10*k);
  }
  new ResizeObserver(draw).observe(el);
  return draw;
}

// Artwork palette and moving lights from apps/caltrain/projector/src/lib.rs.
// Animate the light layers independently of scrolling and text layout.
export function artwork(el,reduced) {
  const background=document.createElement('div');
  background.setAttribute('aria-hidden','true');
  el.prepend(background);
  let previous='';
  return ()=>{
    const {material,station}=el.dataset;
    const key=[material,station,reduced.matches].join('/');
    if (previous===key) return;
    previous=key;
    let h=7;
    for (const b of new TextEncoder().encode(station)) h=(Math.imul(h,31)+b)>>>0;
    const x=(h%23)/22;
    background.replaceChildren();
    function light(color,cx,cy,rx,ry,dx=0,dy=0,period=0) {
      const layer=document.createElement('div');
      layer.style.background='radial-gradient('+rx*100+'% '+ry*100+'% at '+cx*100+'% '+cy*100+'%, '+color+', transparent)';
      background.append(layer);
      if (period && !reduced.matches) layer.animate(
        [-1,1,-1].map(d=>({transform:'translate('+d*dx*100+'%,'+d*dy*100+'%)'})),
        {duration:period*1000,iterations:Infinity,easing:'ease-in-out'});
    }
    if (material==='ink') {
      background.style.background='#f4e7ce';
      light('#fffbf1',x,.38,1.1,.76);
      light('#c7a56854',.7,.99,.8,.56);
    } else if (material==='crt') {
      background.style.background='#031816';
      light('#1cb7744a',.5,.4,.9,.04,0,.6,7);
    } else {
      background.style.background='#060e2a';
      light('#0b497acc',.26,.6,.93,.75,.08,.06,17);
      light('#3834b9bb',.95,.37,.77,.65,-.11,.12,12);
      light('#03b6b66e',.12+x*.6,.27,.55,.21,.24,.17,8);
      light('#9185ff73',.5,.96,.9,.29,-.22,.13,11);
      light('#4edab17a',.97,.74,.55,.21,-.11,.14,9);
    }
  };
}

// Project the real buttons so the transformed hit area and the card agree.
// As in projector/src/stack.rs the focal distance is 900 and each projected
// corner must have a four-point margin at any zoom.
function placement(view,size,[top,depth,tilt,scale]) {
  const [w,h]=size, [cx,cy]=view.map(a=>a/2);
  const dy=Math.cos(tilt)*scale, dz=Math.sin(tilt)*scale;
  const z=depth-dz*h/2;
  const m=[scale,-cx/900*dz,(1-scale)*w/2-cx/900*z,
    0,dy-cy/900*dz,top+(1-dy)*h/2-cy/900*z,
    0,-dz/900,1-z/900];
  const lo=[Infinity,Infinity],hi=[-Infinity,-Infinity];
  for (const x of [0,w]) for (const y of [0,h]) {
    const d=m[7]*y+m[8];
    for (let i=0;i<2;i++) {
      const p=(m[3*i]*x+m[3*i+1]*y+m[3*i+2])/d;
      lo[i]=Math.min(lo[i],p);
      hi[i]=Math.max(hi[i],p);
    }
  }
  const k=Math.min(1,...view.map((v,i)=>(v-8)/(hi[i]-lo[i])));
  for (let i=0;i<2;i++) {
    const shift=Math.max(4-lo[i]*k,Math.min(view[i]*(1-k)/2,view[i]-4-hi[i]*k));
    for (let j=0;j<3;j++) m[3*i+j]=m[3*i+j]*k+m[6+j]*shift;
  }
  return 'matrix3d('+[m[0],m[3],0,m[6],m[1],m[4],0,m[7],0,0,1,0,m[2],m[5],0,m[8]].join(',')+')';
}

export function stack(el,reduced) {
  const states=new Map();
  let frame=0, last=0;
  function layout() {
    if (frame) cancelAnimationFrame(frame);
    frame=0;
    const view=[el.clientWidth,el.clientHeight], focus=el.dataset.focus;
    if (view.some(n=>n<=8)) { states.clear(); return; }
    let index=0;
    const visible=new Set();
    for (const card of el.children) {
      const id=card.dataset.testid?.slice(5);
      if (!id || !card.offsetHeight) continue;
      const i=index++, h=card.offsetHeight, selected=focus===id;
      card.style.visibility=i<7?'':'hidden';
      if (i>=7) continue;
      const target=[8+(6-i)*h*.56,-34*i+(selected?120:0),selected?0:-.30,
        selected?1.04:1,focus && !selected ? .82 : 1];
      const current=states.get(id) || {p:[12*i,-46*i,0,1,1],v:[0,0,0,0,0]};
      if (reduced.matches) current.p=target.slice();
      Object.assign(current,{card,target,size:[card.offsetWidth,h]});
      states.set(id,current);
      visible.add(id);
    }
    for (const id of states.keys()) if (!visible.has(id)) states.delete(id);
    last=performance.now();
    function advance(now) {
      let moving=false;
      for (const {card,p,v,target,size} of states.values()) {
        let left=Math.min(2,(now-last)/1000);
        while (left>0) {
          const dt=Math.min(left,1/120);
          for (let i=0;i<5;i++) {
            v[i]+=(170*(target[i]-p[i])-2*Math.sqrt(170)*v[i])*dt;
            p[i]+=v[i]*dt;
          }
          left-=dt;
        }
        if (p.some((n,i)=>Math.abs(n-target[i])>.01 || Math.abs(v[i])>.5)) moving=true;
        else {p.splice(0,5,...target);v.fill(0);}
        card.style.transform=placement(view,size,p);
        card.style.opacity=p[4];
        card.style.zIndex=String(Math.round(500+p[1]));
      }
      last=now;
      frame=moving?requestAnimationFrame(advance):0;
    }
    advance(last);
  }
  new ResizeObserver(layout).observe(el);
  return layout;
}
