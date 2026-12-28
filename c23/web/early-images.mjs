import {symbolParts} from './symbols.js';

// Keep ordinary button clicks until the inline Wasm module is ready. Resolve
// the nearest control at capture time, before SVG paths or images can change.
export function holdPresses(root) {
  const allowed=n=>n.isConnected && !n.closest('[inert]') && !n.matches(':disabled');
  const held=[];
  root.addEventListener('click',event=>{
    const node=event.target.closest('[data-exact-control]');
    if (!node || !allowed(node) || event.defaultPrevented || event.button) return;
    event.preventDefault();
    held.push(node);
  });
  root.takePresses=()=>held.filter(allowed).map(n=>Number(n.dataset.exactControl));
}

export function initialImage(node,name,symbols) {
  if (node.name==='img') {
    if (/^\/(?![\/\\])/.test(name)) node.attrs.src=name;
    return;
  }
  const [attrs,shape,paint]=symbolParts(name,symbols[name]);
  if (node.attrs['aria-label']) delete attrs['aria-hidden'];
  node.attrs={...attrs,...node.attrs};
  node.children.push({name:shape,attrs:paint,style:{},children:[],text:''});
}
