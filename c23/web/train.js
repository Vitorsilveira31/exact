import {map, artwork, stack} from './train-surfaces.js';

export function railway(ex,write,refresh) {
  const reduced=matchMedia('(prefers-reduced-motion:reduce)');
  const surfaces=[], guests=[];
  let active;
  function viewport() {
    return ex.ex_viewport(innerWidth,innerHeight,+reduced.matches,
      matchMedia('(pointer:none)').matches?2:+matchMedia('(pointer:coarse)').matches);
  }
  viewport();
  addEventListener('resize',()=>{ if (viewport()) refresh(); });
  reduced.addEventListener('change',()=>{ if (viewport()) refresh(); });
  addEventListener('keydown',event=>{
    if (event.key==='Escape' && !event.isComposing && ex.ex_can_back() && ex.ex_back()) {
      event.preventDefault();
      refresh();
    }
  });
  addEventListener('message',event=>{
    if (!active || event.source!==active.frame.contentWindow || event.origin!=='null' ||
        !ex.ex_visible(active.i)) return;
    if (event.data !== (active.ready ? 'deck-tapped' : 'deck-ready')) return;
    const ptr = write(event.data);
    if (ptr && ex.ex_message(active.i,ptr)) {
      active.ready = true;
      refresh();
    }
  });
  function attach(i,el,tag,attrs) {
    if (tag==='canvas') {
      const setup={glass:artwork,map,stack}[attrs['data-surface']];
      if (setup) surfaces.push({i,draw:setup(el,reduced)});
    }
    if (tag==='iframe') guests.push({i,el,testId:attrs['data-testid']});
    if (ex.ex_kind(i)===1) el.addEventListener('focus',()=>{
      if (el.dataset.testid?.startsWith('dep-') && ex.ex_train_focus(i,1)) refresh();
    });
    if (attrs['data-testid']==='station-search') {
      for (const name of ['focus','blur']) el.addEventListener(name,()=>{
        if (ex.ex_visible(i) && ex.ex_train_focus(i,+(name==='focus'))) refresh();
      });
      el.addEventListener('keydown',event=>{
        const ptr=write(event.key);
        if (!event.isComposing && ptr && ex.ex_shortcut(i,ptr,0)) refresh();
      });
    }
  }
  function style({attrs,style},tag) {
    if (tag==='iframe') delete attrs['data-testid'];
    if (attrs['data-testid']?.startsWith('dep-')) attrs.tabindex='0';
    if (style['flex-direction'] && !style.display) style.display='flex';
    if (style['align-self']==='center' && style['max-width']) style['margin-inline']='auto';
    for (const key of ['background-color','color','border-color']) {
      const value=style[key];
      if (value==='AccentColor') style[key]='var(--exact-accent)';
      else if (value?.startsWith('-exact-')) style[key]='var(-'+value+')';
    }
    if (style['accent-color']) style['--exact-accent']=style['accent-color'];
  }
  function update() {
    const guest=guests.find(({i})=>ex.ex_visible(i));
    if (active && guest?.i!==active.i) { active.frame.remove(); active=null; }
    if (guest && !active) {
      const frame=document.createElement('iframe');
      frame.title='Exact deck fixture';
      if (guest.testId) frame.dataset.testid=guest.testId;
      frame.setAttribute('sandbox','allow-scripts');
      frame.srcdoc=DECK_HTML;
      active={i:guest.i,frame,ready:false};
      guest.el.append(frame);
    }
    for (const {i,draw} of surfaces) if (ex.ex_visible(i)) draw();
  }
  return {attach,style,update};
}
