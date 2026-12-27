import {directoryAccess} from './file-access.js';
import {markdown} from './documents.js';

import {desktop} from './desktop.js';

export function files(ex,read,write,refresh,items) {
  const access=directoryAccess(ex,read,refresh);
  addEventListener('contextmenu',e=>{
    const button=e.target.closest('[data-context]');
    const menu=button && document.getElementById(button.dataset.context);
    if (!menu?.showPopover) return;
    e.preventDefault();
    menu.showPopover();
    menu.style.margin='0';
    const bounds=menu.getBoundingClientRect();
    menu.style.left=Math.max(0,Math.min(e.clientX,innerWidth-bounds.width))+'px';
    menu.style.top=Math.max(0,Math.min(e.clientY,innerHeight-bounds.height))+'px';
  });
  addEventListener('dragstart',e=>{
    const link=e.target.closest('[draggable=true]');
    if (!link) return;
    e.dataTransfer.clearData();
    const text=items.find(item=>item?.el===link)?.old.transfer;
    if (!text) return e.preventDefault();
    e.dataTransfer.setData('text/plain',text);
    e.dataTransfer.effectAllowed='copy';
  });
  return {image:access.image,markdown,...desktop(ex,read,write,refresh,items,access)};
}
