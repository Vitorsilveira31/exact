import {roster} from '../../apps/duo-lab/modules/guide-list/web/index.mjs';

// Resolve the platform-only corner metrics against the browser's safe
// area. The contract's env(viewport-segment-...) still goes through CSS.
function styleValue(value) {
  if (typeof value!=='string') return value;
  if (value==='AccentColor') return 'var(--exact-accent)';
  if (value==='AccentColorText') return 'var(--exact-on-accent)';
  if (value.startsWith('-exact-')) return 'var(-'+value+')';
  if (Object.hasOwn(DUO_THEME,value)) return DUO_THEME[value];
  if (!value.includes('env(-exact-')) return value;
  return value.replace(/env\(-exact-(safe-area|layout-margins|readable-content)-corners-inset-(\w+)\)/g,
    (_,kind,side)=>{
      const safe='env(safe-area-inset-'+side+', 0px)';
      if (kind==='safe-area') return safe;
      return 'max('+safe+', '+(kind==='readable-content'?'calc(50% - 340px)':'16px')+')';
    });
}

function markdown(el,text) {
  el.replaceChildren();
  function append(parent,name,body) {
    const node=document.createElement(name);
    node.textContent=body;
    parent.append(node);
    return node;
  }
  if (text.startsWith('### ')) append(el,'h3',text.slice(4));
  else if (text.startsWith('## ')) append(el,'h2',text.slice(3));
  else if (text.startsWith('- ')) {
    const list=append(el,'ul','');
    for (const line of text.split('\n')) append(list,'li',line.slice(2));
  } else if (text.startsWith('```\n') && text.endsWith('\n```'))
    append(append(el,'pre',''),'code',text.slice(4,-4));
  else el.textContent=text;
}

function dragHandle(el,ex,i,refresh) {
  let drag;
  el.addEventListener('pointerdown',event=>{
    const sheet=document.getElementById(el.dataset.heightDragFor);
    if (drag || !sheet || event.button) return;
    const y=sheet.getBoundingClientRect().height;
    drag={sheet,y,start:event.clientY,id:event.pointerId,samples:[],old:sheet.style.height};
    dragSample(drag.samples,event.timeStamp,y);
    el.setPointerCapture(event.pointerId);
  });
  function move(event) {
    if (event.pointerId!==drag?.id) return;
    drag.height=Math.max(1,drag.y+drag.start-event.clientY);
    drag.sheet.style.height=drag.height+'px';
    dragSample(drag.samples,event.timeStamp,drag.height);
  }
  el.addEventListener('pointermove',move);
  for (const name of ['pointerup','lostpointercapture','pointercancel']) el.addEventListener(name,event=>{
    if (event.pointerId!==drag?.id) return;
    if (name==='pointerup') move(event);
    const d=drag;
    drag=null;
    d.sheet.style.height=d.old;
    if (name==='pointerup' && ex.ex_gesture(i,7,0,d.height,1,0,dragVelocity(d.samples,event.timeStamp),0)) refresh();
  });
}

export function duo(ex,read,write,refresh,items) {
  const h=watchViewportSegments('horizontal',viewport), v=watchViewportSegments('vertical',viewport);
  const reduced=matchMedia('(prefers-reduced-motion:reduce)');
  const guides=new Map();
  let focusing=false, requested;
  function report() {
    h.refresh(); v.refresh();
    const across=h.read()===2, down=!across && v.read()===2;
    ex.ex_duo_segments(across?2:1,down?2:1);
    ex.ex_viewport(innerWidth,innerHeight,+reduced.matches,
      matchMedia('(pointer:none)').matches?2:+matchMedia('(pointer:coarse)').matches);
  }
  function viewport() { report(); refresh(); }
  report();
  addEventListener('resize',viewport);
  reduced.addEventListener('change',viewport);
  addEventListener('keydown',event=>{
    if (event.key==='Escape' && !event.isComposing && ex.ex_dialog()<0 &&
        !document.querySelector(':popover-open') && ex.ex_can_back() && ex.ex_back()) {
      event.preventDefault();
      refresh();
    }
  });
  function attach(i,el,tag,attrs) {
    if (attrs['data-testid']==='sa-geometry-measure') el.addEventListener('click',()=>{
      const frames=[];
      for (const key of ['route','units','caption','scroll']) {
        const index=items.findIndex(item=>item?.el.id==='sa-geometry-'+key);
        if (index>=0 && ex.ex_visible(index)) frames.push([index,items[index].el.getBoundingClientRect()]);
      }
      for (const [index,{x,y,width,height}] of frames) ex.ex_duo_frame(index,x,y,width,height);
    },{capture:true});
    if (Object.hasOwn(roster,tag)) {
      const events={emit(name,value) {
        if (!ex.ex_visible(i) || !['picked','typed'].includes(name)) return;
        const ptr=write(String(value));
        if (ptr && ex.ex_input(i,ptr)) refresh();
      }};
      guides.set(i,{el,events,tag});
    }
    if (el.matches('input,textarea')) for (const name of ['focus','blur']) el.addEventListener(name,()=>{
      if (ex.ex_visible(i) && ex.ex_duo_focus(i,+(name==='focus'))) refresh();
    });
    if (attrs['data-testid']==='sheet-handle') dragHandle(el,ex,i,refresh);
  }
  function style(i,{name,attrs,style,text},item) {
    const visible=ex.ex_visible(i);
    const guide=guides.get(i);
    if (guide) {
      const props={};
      attrs['data-guide']=guide.tag;
      for (const key of ['prompt','page','text','reference','summary']) {
        if (!(key in style)) continue;
        props[key]=key==='summary'?['true','1'].includes(style[key]):style[key];
        delete style[key];
      }
      if (!visible) { guide.view?.destroy(); guide.view=null; }
      else if (guide.view) guide.view.setProps(props);
      else guide.view=new roster[guide.tag].view({element:guide.el,events:guide.events,props});
    }
    if (!visible) return;
    if ('heightDragFor' in style) {
      attrs['data-height-drag-for']=style.heightDragFor;
      delete style.heightDragFor;
    }
    if (style['flex-direction'] && !style.display) style.display='flex';
    if (read(ex.ex_font(i))==='-exact-title1') style['font-size']='1.6875rem';
    for (const key in style) style[key]=styleValue(style[key]);
    if (attrs.role==='tab') {
      delete style.color; delete style.font; delete style.padding;
      if (item.glyph && text && item.old?.text!==text) {
        if (!item.caption) item.el.append(item.caption=document.createElement('span'));
        item.caption.textContent=text;
      }
    }
    if ((name==='input' || name==='textarea') && 'autofocus' in attrs &&
        !item.old?.attrs['data-testid']) requested=item.el;
  }
  function update() {
    if (focusing) return;
    focusing=true;
    try {
      if (ex.ex_duo_take_blur()) document.activeElement?.blur();
      const id=read(ex.ex_take_focus_id());
      const target=id?items.find(item=>item?.el.id===id && item.el.getClientRects().length)?.el:requested;
      requested=null;
      if (target && target!==document.activeElement) target.focus();
      const root=items[0]?.old;
      if (root?.viewport) {
        const meta=document.querySelector('meta[name=viewport]');
        const keyboard=root.style['interactive-widget'];
        const content='width=device-width,initial-scale=1,viewport-fit='+root.viewport+
          (keyboard?',interactive-widget='+keyboard:'');
        if (meta.content!==content) meta.content=content;
      }
    } finally { focusing=false; }
  }
  return {attach,style,update,markdown};
}
