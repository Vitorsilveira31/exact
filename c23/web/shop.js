// The local view owns its input. Send the submitted code to Contract.
export function entry(View,ex,read,write,refresh,i,el) {
  let view;
  const props=()=>({prompt:read(ex.ex_placeholder(i))});
  const observer=new IntersectionObserver(entries=>{
    if (!entries.at(-1).isIntersecting || view || !ex.ex_visible(i)) return;
    observer.unobserve(el);
    view=new View({element:el,props:props(),events});
  });
  const events={emit(name,value) {
    if (name!=='entered' || !ex.ex_visible(i)) return;
    const ptr=write(value);
    if (ptr && ex.ex_input(i,ptr)) refresh();
  }};
  return ()=>{
    if (!ex.ex_visible(i)) {
      observer.unobserve(el);
      view?.destroy();
      view=null;
      return;
    }
    if (view) view.setProps(props());
    else observer.observe(el);
  };
}

export function gallery(ex,refresh,i,el) {
  let scrolled=false;
  el.addEventListener('scroll',()=>{
    if (!ex.ex_visible(i) || !el.clientWidth) return;
    scrolled=!!el.scrollLeft;
    if (ex.ex_shop_scroll(i,el.scrollLeft,el.clientWidth)) refresh();
  },{passive:true});
  return ()=>{
    if (scrolled && !ex.ex_visible(i)) {
      scrolled=false;
      el.scrollLeft=0;
    }
  };
}
