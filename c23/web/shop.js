import {roster} from '../../apps/shop/modules/item-entry/web/index.mjs';

// The original view owns its native input. C receives only a submitted
// code and applies the contract's normalization and debounce rules.
export function shop(ex,read,write,refresh) {
  function entry(i,el) {
    let view;
    // Mount the original module once its slot is on screen, as in the
    // published app. A route change can retire the slot before it appears.
    const props=()=>({prompt:read(ex.ex_placeholder(i))});
    const observer=new IntersectionObserver(entries=>{
      if (!entries.at(-1).isIntersecting || view || !ex.ex_visible(i)) return;
      observer.unobserve(el);
      view=new roster['item-entry'].view({element:el,props:props(),events});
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
  function gallery(i,el) {
    let page=0;
    el.addEventListener('scroll',()=>{
      if (!ex.ex_visible(i) || !el.clientWidth) return;
      const next=Math.round(el.scrollLeft/el.clientWidth);
      if (next===page) return;
      page=next;
      if (ex.ex_shop_scroll(i,el.scrollLeft,el.clientWidth)) refresh();
    },{passive:true});
    return ()=>{
      if (!ex.ex_visible(i) && page) {
        page=0;
        el.scrollLeft=0;
      }
    };
  }
  return {entry,gallery};
}
