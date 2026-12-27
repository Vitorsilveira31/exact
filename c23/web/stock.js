// Reuse the example's ZXing labels, scanner and clipboard module. The tally
// transaction uses the same storage key and lock as its original Web module.
import { roster as labels } from '../../apps/stocktake/modules/labels/web/index.mjs';
import { requestCamera, roster as camera } from '../../apps/stocktake/modules/camera/web/index.mjs';
import { copyLabel } from '../../apps/stocktake/modules/pasteboard/web/index.mjs';

const key = 'dev.exact.stocktake.v1';
const components = { ...labels, ...camera };
const encoder = new TextEncoder();
export function stock(ex,read,write,refresh) {
  const views = new Map(), active = new Map();
  function render(el,i,props) {
    const tag = read(ex.ex_tag(i));
    const View = components[tag]?.view;
    if (!View) return;
    const view = views.get(i);
    if (!ex.ex_visible(i)) {
      views.delete(i);
      view?.destroy();
    } else if (view) {
      view.setProps(props);
    } else {
      const events = {
        emit(name,value) {
          if (views.get(i)!==instance) return;
          const ptr = write(value);
          const scanned = name==='scanned' && ptr;
          if (ex.ex_event(i,scanned?65536:131072,ptr||write('Invalid code'))) refresh();
        },
      };
      const instance = new View({element:el,props,events});
      views.set(i,instance);
    }
  }
  function save(i,token) {
    if (ex.ex_service_token(i)!==token) return false;
    const prior = localStorage.getItem(key) ?? '[]';
    const bytes = encoder.encode(prior);
    if (bytes.length>=65536) return false;
    const ptr = ex.ex_response_buffer();
    const buffer = new Uint8Array(ex.memory.buffer,ptr,bytes.length+1);
    buffer.set(bytes);
    buffer[bytes.length] = 0;
    const next = read(ex.ex_stock_update(i,token,ptr,bytes.length));
    if (!next) return false;
    if (next!==prior) localStorage.setItem(key,next);
    return true;
  }
  async function call(i,token) {
    const name = read(ex.ex_service_name(i));
    let saved = false;
    try {
      if (name==='tally') {
        const update = () => save(i,token);
        saved = navigator.locks ? await navigator.locks.request(key,update) : update();
      } else if (name==='copyLabel') {
        saved = await copyLabel(JSON.parse(read(ex.ex_service_args(i))));
      } else if (name==='requestCamera') {
        saved = await requestCamera();
      }
    } catch {
      // Denied capabilities and quota errors take the contract failure path.
    }
    if (active.get(i)!==token) return;
    active.delete(i);
    const value = String(!!saved);
    const changed = name==='tally' ? ex.ex_stock_commit(i,token,+saved) :
      ex.ex_service_reply(i,token,write(value),value.length);
    if (changed) refresh();
  }
  function services() {
    for (let i=0; i<ex.ex_service_count(); ++i) {
      const token = ex.ex_service_token(i);
      if (token<=0 || active.get(i)===token) continue;
      active.set(i,token);
      call(i,token);
    }
  }
  return { render, services };
}
