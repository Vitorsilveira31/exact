import { updateVideo } from './video.js';
import { symbolParts } from './symbols.js';
import { ground } from './ground.js';
import { atomMarkdown } from './atoms.js';
import { controlEvents } from './control-events.js';
import { installAnchors } from './anchors.js';
import { binding, clickNode, describe } from './props.js';
import { bindDialog } from './bound-dialog.js';
import { segmentedViewport } from './segments.js';
import { deliverCommands, focusTarget } from './commands.js';
import { sources } from './requests.js';
import { attachMeter } from './meter.js';
import { attachList, timers } from './lists.js';
import { navigation, setupSheet } from './navigation.js';
import { gestures } from './gestures.js';
import { entry, gallery } from './shop.js';

const launch=OPENING && document.body.exactOpening;
if (OPENING) delete document.body.exactOpening;
const bytes = !OPENING && Uint8Array.from(atob(DATA), c => c.charCodeAt(0));
const ex = OPENING ? launch.ex : (await WebAssembly.instantiate(bytes,UTC_OFFSETS ? {
  exact:{utcOffsetAt:(ms,p)=>$utcOffsetAt(ms,read(p)) ?? NaN}
} : undefined)).instance.exports;
const { read, write } = binding(ex);
const ns = 'http://www.w3.org/2000/svg';
const items = [];
const roles=COLOR_ROLES;
if (LOCALIZED) {
  for (const tag of navigator.languages) if (ex.ex_language(write(tag))) break;
  document.documentElement.lang = read(ex.ex_language_tag());
}
if (!OPENING) ex.ex_init();
const firstPage=(BUNDLED_VIDEO || CONTRAST || ROOT_SNAPSHOT || EARLY_IMAGES) && document.querySelector('[data-exact-initial]');
const held=EARLY_IMAGES && firstPage?.takePresses?.();
if (firstPage && !BUNDLED_VIDEO) firstPage.remove();
let retired=EARLY_IMAGES && held?.length ? new Set() : null;
if (WATCH_VIEWPORT) {
  const reduced=matchMedia('(prefers-reduced-motion:reduce)');
  const coarse=matchMedia('(pointer:coarse)'), none=matchMedia('(pointer:none)');
  const transparency=ex.ex_media && matchMedia('(prefers-reduced-transparency:reduce)');
  const update=WATCH_SEGMENTS || WATCH_POSTURE || WATCH_DENSITY ? segmentedViewport(ex,changed) : ex.ex_media || ex.ex_viewport;
  const dark=COLOR_SCHEME && matchMedia('(prefers-color-scheme:dark)');
  const contrast=CONTRAST && ['custom','less','more'].map(v=>matchMedia('(prefers-contrast: '+v+')'));
  if (CONTRAST) {
    for (const q of contrast) q.addEventListener('change',changed);
    document.body.addEventListener('exact-retire',()=>{
      for (const q of contrast) q.removeEventListener('change',changed);
    },{once:true});
  }
  let paused=false,lastScheme;
  const sample=()=>{
    if (CONTRAST) ex.ex_viewport_contrast(contrast.findIndex(q=>q.matches)+1);
    if (COLOR_SCHEME) {
      if (paused) return false;
      lastScheme=dark.matches;
      ex.ex_viewport_dark(+lastScheme);
    }
    return update(innerWidth,innerHeight,+reduced.matches,
      none.matches ? 2 : +coarse.matches,+!!transparency?.matches);
  };
  if (COLOR_SCHEME) {
    dark.addEventListener('change',changed);
    // A preference can change between the first sample and first paint.
    requestAnimationFrame(()=>{if (dark.matches!==lastScheme) changed()});
    window.addEventListener('pagehide',()=>{paused=true;});
    window.addEventListener('pageshow',()=>{if (paused) {paused=false; changed();}});
  }
  sample();
  function changed() { if (sample()) refresh(); }
  transparency?.addEventListener('change',changed);
  window.addEventListener('resize',changed);
  for (const query of [reduced,coarse,none]) query.addEventListener('change',changed);
}
let sampleBoxes;
if (READ_BOXES) {
  sampleBoxes=({target})=>{
    const source=items.findLastIndex(item=>item?.el.contains(target));
    const mask=ex.ex_read_boxes(source);
    for (const [index,item] of items.entries()) {
      const el=item?.el;
      if (!el?.id || !el.getClientRects().length) continue;
      const {x,y,width,height}=el.getBoundingClientRect();
      let w=0,h=0;
      if (mask&2) {
        const style=el.style,old=style.height,priority=style.getPropertyPriority('height');
        try {
          style.setProperty('height','auto','important');
          w=el.offsetWidth;
          h=el.offsetHeight;
        } finally {
          if (old) style.setProperty('height',old,priority);
          else style.removeProperty('height');
        }
      }
      ex.ex_box(index,x,y,width,height,w,h);
    }
  };
  for (const event of ['click','input','change','keydown','focus','blur','pointerenter','pointerleave'])
    document.addEventListener(event,sampleBoxes,true);
}
if (PAGE_FOCUS) {
  ex.ex_page_focus(+document.hasFocus());
  const update=()=>{ if (ex.ex_page_focus(+document.hasFocus())) refresh(); };
  window.addEventListener('focus',update);
  window.addEventListener('blur',update);
}
if (PAGE_ONLINE) {
  ex.ex_page_online(+navigator.onLine);
  const update=()=>{ if (ex.ex_page_online(+navigator.onLine)) refresh(); };
  window.addEventListener('online',update);
  window.addEventListener('offline',update);
}
// performanceNow() is relative to this app's boot. Leave the committed
// values alone until an event actually reaches a handler.
const now=()=>globalThis.exactClock?.now?.() ?? performance.now();
const originMs=(READ_CLOCK || WALL_TIME) && now();
const elapsed=()=>now()-originMs;
const updateWall=WALL_TIME && (await import('./wall-time.js')).wallTime(ex,write,elapsed,refresh);
function sampleClock() {
  if (SENTRY || CALTRAIN) ex.ex_set_time(Math.floor(performance.now()));
  else if (READ_CLOCK) ex.ex_set_time(elapsed());
}
if (READ_CLOCK && !SENTRY && !CALTRAIN) {
  for (const event of ['click','input','change','keydown','pointerenter','pointerleave'])
    document.addEventListener(event, sampleClock, true);
}
const saveSettings = PERSIST && (await import('./persist.js')).persistence(ex,read,refresh);
const book = FIELDBOOK && (await import('./fieldbook.js')).fieldbook(ex,read,write,refresh);
const files = FILES && (await import('./files.js')).files(ex,read,write,refresh,items);
const workbook = SHEET && (await import('./sheet.js')).sheet(ex,read,write,refresh,items);
const ItemEntry = ITEM_ENTRY && (await import('local/item-entry')).roster['item-entry'].view;
const updateRequests = SOURCE && !LOCAL_CHAT && !CHAT_HISTORY && !PLAYER && !SDUI && !FIELDBOOK && !FILES && !SHEET && !SHOP && sources(ex, read, refresh, OPENING && launch.requests);
// Permission status only. This operation never requests a position.
const requests = PERMISSION_SITES && new Map();
async function checkPermission(i) {
  const token=ex.ex_service_token(i);
  if (!token || requests.get(i)===token) return;
  requests.set(i,token);
  let state='prompt';
  try { state=(await navigator.permissions.query({name:'geolocation'})).state; }
  catch { /* Browsers without a Permissions API use the module fallback. */ }
  if (token!==ex.ex_service_token(i)) return;
  requests.delete(i);
  const json=JSON.stringify({state});
  if (ex.ex_service_reply(i,token,write(json),json.length)) refresh();
}
const updateTimers = TIMERS && timers(ex, refresh, sampleClock);
let dialog;
const boundDialogs=BOUND_DIALOGS && new Map();
const routes = ROUTED && navigation(ex, items, read, write, refresh);
const rail = CALTRAIN && (await import('./train.js')).railway(ex,write,refresh);
const duo = DUO && (await import('./duo.js')).duo(ex,read,write,refresh,items);
const motion = GESTURES && gestures(ex, read, write, refresh);
const stock = STOCK && (await import('./stock.js')).stock(ex,read,write,refresh);
const badge = BADGE && (await import('./badge.js')).badges(ex,read,write,refresh);
const camera = FRAME && (await import('./frame.js')).frame(ex,read,write,refresh);
const capture = CAPTURE && (await import('./koma.js')).koma(ex,read,write,refresh);
const report = SENTRY && (await import('./sentry.js')).sentry(ex,read,write,refresh);
const panes = PANES && (await import('./panes.js')).panes(ex,read,write,refresh);
const viewer = VIEWER && (await import('./viewer.js')).attachVideo;
const terminal = TERMINAL && (await import('./terminal.js')).attachTerminal;
const content = METADATA && (await import('./fixture.js')).content(ex,read,HEAD_DEFAULT,items);
const chat = LOCAL_CHAT && (await import('./chat.js')).localChat(ex,read,write,refresh,items);
const conversation = CHAT_HISTORY && (await import('./documents.js')).conversation(ex,read,write,refresh,items);
const player = PLAYER && (await import('./player.js')).player(ex,read,write,refresh,items);

// The first, hidden option stands for a value with no matching row.
// Keep it distinct from an authored option whose value is the empty string.
function syncChoice({el,value}) {
  let next=0;
  if (value!==null || !el.matches(':disabled')) {
    for (let i=1;i<el.options.length;++i) {
      const option=el.options[i];
      if (value===null ? !option.matches(':disabled') : option.value===value) {
        next=i;
        break;
      }
    }
  }
  if (el.selectedIndex!==next) el.selectedIndex=next;
}

function icon(name) {
  const [attrs,shape,paint]=symbolParts(name,SYMBOLS[name],DUO);
  const svg=document.createElementNS(ns,'svg');
  const child=document.createElementNS(ns,shape);
  for (const key in attrs) svg.setAttribute(key,attrs[key]);
  for (const key in paint) child.setAttribute(key,paint[key]);
  svg.append(child);
  return svg;
}

function mount(i, previous) {
  if (RESIZE_EVENTS && items[i]?.observed) retireResize(items[i].observed);
  const kind = ex.ex_kind(i), tag = read(ex.ex_tag(i));
  if (METADATA && tag==='head') return i+1;
  const { name, attrs, stops } = describe(ex, read, i, roles);
  const parent = items[ex.ex_parent(i)]?.el || document.body;
  const glyph = tag !== 'image' && read(ex.ex_icon(i));
  const sheet = SHEETS && attrs.navigationpresentation === 'modal';
  const initial=BUNDLED_VIDEO && tag==='video' && !previous && firstPage?.querySelector('[data-exact-video="'+i+'"]');
  const el = initial || (CALTRAIN && tag==='canvas' ? document.createElement('div') :
    FIELDBOOK && attrs['data-testid']==='markdown-preview' ? document.createElement('div') :
    sheet ? document.createElement('dialog') :
    tag === 'image' && name === 'svg' ? icon(read(ex.ex_icon(i)) || read(ex.ex_text(i))) :
    ex.ex_svg(i) ? document.createElementNS(ns, name) : document.createElement(name));
  if (glyph) el.append(icon(glyph));
  if (tag === 'image' && attrs['aria-label']) el.removeAttribute('aria-hidden');
  if (STACK_FRAMES) routes.attach(i,el);
  if (sheet) setupSheet(el, i, stops, routes.back);
  if (WINDOW_LINKS && name==='a' && attrs['data-route-window']) el.addEventListener('click',e=>{
    if (e.defaultPrevented || e.metaKey || e.ctrlKey || e.shiftKey || e.altKey || e.button) return;
    const url=new URL(el.href,document.baseURI);
    if (!el.hasAttribute('href') || url.origin!==location.origin) return;
    e.preventDefault();
    e.stopImmediatePropagation();
    const mode=el.dataset.routeWindow;
    const ptr=write(url.pathname+url.search+url.hash);
    if (ptr && ex.ex_window_link(ptr,mode==='reuse'?1:mode==='new'?0:-1)) refresh();
  });
  if (kind === 3 || (name !== 'canvas' && ex.ex_pressable(i))) el.addEventListener('click', e => {
    if (name === 'a') {
      if (e.metaKey || e.ctrlKey || e.shiftKey || e.altKey || e.button) return;
      e.preventDefault();
    }
    e.stopPropagation();
    const command=BOUND_DIALOGS && ex.ex_bound_command(i);
    if (command) return boundDialogs.get(Math.abs(command)-1)?.press(i,command<0);
    if (clickNode(ex,i,e)) refresh(QUERY_ROUTES && name==='a');
  });
  // A preview can render before the browser commits the same edit.
  // Preserve what the user offered even if rendering rewrites the field.
  const dual=FIELD_EVENTS && (kind===5 || tag==='range') && (ex.ex_event_mask(i)&(1<<25));
  if (kind===5) el.addEventListener(ex.ex_commit_only(i) ? 'change' : 'input',()=>{
    const checked=String(el.checked);
    if (dual && !el.disabled) items[i].offered=checked;
    if (ex.ex_radio(i) ? ex.ex_press(i) : ex.ex_input(i,write(checked))) refresh();
    else el.checked=!!ex.ex_checked(i);
  });
  const editable=kind===4 && tag!=='item-entry' && !(DUO && tag.startsWith('guide-'));
  if (SELECTS && name==='select') {
    if (LINE_MENUS && LINE_MENUS.includes(i)) {
      const button=document.createElement('button');
      button.type='button';
      button.append(document.createElement('selectedcontent'));
      el.append(button);
    }
    const blank=document.createElement('option');
    blank.hidden=blank.disabled=true;
    blank.dataset.controlBlank='';
    blank.setAttribute('role','none');
    el.append(blank);
    el.addEventListener('change',()=>{
      const choice=el.selectedOptions[0];
      const ptr=choice && !choice.disabled && write(el.value);
      if (ptr && ex.ex_input(i,ptr)) refresh();
      else syncChoice(items[i]);
    });
  }
  if (editable) el.addEventListener(ex.ex_commit_only(i) ? 'change' : 'input', () => {
    if (FIELDBOOK) return book.input(i,el);
    if (dual && !el.disabled) items[i].offered=el.value;
    const ptr = write(el.value,0,SHEET ? 65537 : LOCAL_CHAT ? 65536 : 1024);
    if (ptr && ex.ex_input(i, ptr)) refresh();
  });
  if (editable) el.addEventListener('keydown',e=>{
    if (e.key==='Enter' && !e.isComposing && !e.repeat && ex.ex_submit(i)) {
      e.preventDefault();
      refresh();
    }
  });
  const subscriptions=CONTROL_EVENTS && ex.ex_control_mask(i);
  if (subscriptions) {
    controlEvents(el,subscriptions,(kind,data)=>{
      if (!el.isConnected || items[i]?.el!==el) return;
      const ptr=write(JSON.stringify(data));
      if (ptr && ex.ex_event(i,(1<<30)+kind,ptr)) refresh();
    });
  }
  if (SNAP_EVENTS) {
    snapKeys.set(el,()=>read(ex.ex_row_key(i))||null);
    if (ex.ex_event_mask(i)&(1<<29)) attachSnap(el,({snapped})=>{
      if (!el.isConnected || items[i]?.el!==el) return;
      const ptr=write(JSON.stringify(snapped));
      if (ptr && ex.ex_event(i,1<<29,ptr)) refresh();
    });
  }
  if (POINTER_EVENTS) {
    const dispatch=(mask,event)=>{
      const ptr=write(JSON.stringify(pointerPayload(event)));
      if (!ptr || !ex.ex_event(i,mask,ptr)) return;
      if (STOP_EVENTS && ex.ex_stopped()) event.stopPropagation();
      if (ex.ex_prevented()) event.preventDefault();
      refresh();
    };
    const types=['pointerdown','pointermove','pointerup','pointercancel'];
    for (let bit=0;bit<types.length;++bit)
      if (ex.ex_event_mask(i)&(1<<bit))
        attachPointer(el,types[bit],event=>dispatch(1<<bit,event));
    if (ex.ex_event_mask(i)&256)
      el.addEventListener('contextmenu',event=>dispatch(256,event));
  }
  if (ex.ex_web_keydown && (ex.ex_event_mask(i)&65536)) {
    el.addEventListener('keydown',event=>{
      if (event.key==null || event.isComposing) return;
      const key=write(event.key);
      const mods=event.shiftKey | event.ctrlKey<<1 | event.altKey<<2 | event.metaKey<<3 | event.repeat<<4;
      const modal=event.target.closest('dialog:modal');
      if (!key || !ex.ex_web_keydown(i,key,mods)) return;
      if (modal) event._keyModal=modal;
      if (STOP_EVENTS && ex.ex_stopped()) event.stopPropagation();
      if (ex.ex_prevented()) event.preventDefault();
      refresh();
    });
  }
  if (WHEEL_EVENTS && (ex.ex_event_mask(i)&(1<<27))) {
    el.addEventListener('wheel',event=>{
      const ptr=write(JSON.stringify(wheelPayload(event)));
      if (!ptr || !ex.ex_event(i,1<<27,ptr)) return;
      if (STOP_EVENTS && ex.ex_stopped()) event.stopPropagation();
      if (ex.ex_prevented()) event.preventDefault();
      refresh();
    },{passive:false});
  }
  if (FIELD_EVENTS) {
    const events=['focus','blur','focusin','focusout','keyup','keydown','change','keydown'];
    for (let j=0;j<events.length;++j) {
      const mask=524288<<j;
      if (!(ex.ex_event_mask(i)&mask)) continue;
      el.addEventListener(events[j],event=>{
        // currentTarget belongs to this listener, including each ancestor
        // in a bubbling focus move. Capture it before any DOM updates.
        let value=j===6 ? event.target.value??'' : event.key || '';
        if (j===6 && dual) {
          value=items[i].offered ?? (kind===5 ? String(el.checked) : el.value);
          items[i].offered=undefined;
        }
        const ptr=write(FOCUS_EVENTS && j<4 ? JSON.stringify({
          target:event.target.id??'',relatedTarget:event.relatedTarget?.id||null,
          within:event.relatedTarget!=null && event.currentTarget.contains(event.relatedTarget),
        }) : value);
        if (!ptr || !ex.ex_event(i,mask,ptr)) return;
        if (STOP_EVENTS && ex.ex_stopped()) event.stopPropagation();
        if (ex.ex_prevented()) event.preventDefault();
        // A blur handler can retire its own element mid-transition.
        // Detach it now so the browser cannot bubble a later focusout
        // through the old parents or count it inside the new listener.
        if (FOCUS_EVENTS && j===1 && !ex.ex_visible(i) && el.isConnected)
          el.replaceWith(items[i].focusAnchor=document.createComment(''));
        refresh();
      },j===5);
    }
  }
  if (WEB_SCROLL && tag==='scroll') {
    let queued=false;
    el.addEventListener('scroll',()=>{
      if (queued) return;
      queued=true;
      requestAnimationFrame(()=>{
        queued=false;
        if (el.isConnected && ex.ex_scroll(i,el.scrollLeft,el.scrollTop)) refresh();
      });
    },{passive:true});
  }
  if (!POINTER_EVENTS && !FILES && !SHEET && (ex.ex_event_mask(i)&256)) {
    el.addEventListener('contextmenu',event=>{
      event.preventDefault();
      event.stopPropagation();
      if (!ex.ex_event(i,256,write(''))) return;
      refresh();
      const menu=document.getElementById(el.dataset.context);
      if (menu?.hasAttribute('popover') && !menu.matches(':popover-open')) menu.showPopover();
    });
  }
  if (ex.ex_event_mask(i) & 4096) {
    for (const event of ['pointerenter','pointerleave']) el.addEventListener(event, () => {
      if (ex.ex_event(i,4096,write(String(event === 'pointerenter')))) refresh();
    });
  }
  if (BOUND_DIALOGS && name==='dialog' && ex.ex_dialog_bound(i))
    boundDialogs.set(i,bindDialog(el,ex,i,read,refresh));
  else if (DIALOGS && name === 'dialog') {
    el.addEventListener('cancel', e => {
      e.preventDefault();
      if (ex.ex_dialog() === i && ex.ex_dismiss()) refresh();
    });
    if (ex.ex_dialog_closed) el.addEventListener('close',e=>{
      if (e.target===el && ex.ex_dialog_closed(i)) refresh();
    });
  }
  // Browsers collect autofocus candidates when they enter the document.
  if ('autofocus' in attrs && ex.ex_visible(i)) el.setAttribute('autofocus','');
  if ((QUERY_ROUTES || ALTERNATE_IMAGES) && previous) previous.replaceWith(el);
  else if (initial && parent.moveBefore) parent.moveBefore(el,null);
  else parent.append(el);
  if (CALTRAIN) rail.attach(i,el,tag,attrs);
  if (DUO) duo.attach(i,el,tag,attrs);
  if (PANES) panes.attach(i,el,tag,attrs);
  if (GESTURES) motion.attach(el,i,tag,attrs);
  const draw = TERMINAL && name==='canvas' ? terminal(ex,i,el,read,refresh) :
    METER && name === 'canvas' && attachMeter(ex, i, el, write, refresh);
  const end = LISTS && ex.ex_list_end(i);
  const list = end && (PLAYER ? player.attach(i,el) : attachList(ex, i, el, read, write, refresh,files||workbook));
  const preview = VIEWER && tag==='live-video' ? viewer(ex,el,i,write,refresh) :
    FRAME && tag==='camera-preview' ? camera.attach(el,i) :
    BADGE && tag==='badge-preview' && badge.preview(el);
  const anchor=SDUI && (tag==='remote-surface' || tag==='widget-surface') && document.createComment(tag);
  const updateShop=ITEM_ENTRY && tag==='item-entry' ? entry(ItemEntry,ex,read,write,refresh,i,el) :
    SHOP && tag==='scroll' && (ex.ex_event_mask(i)&(1<<27)) && gallery(ex,refresh,i,el);
  items[i] = { el, glyph, draw, list, preview, anchor, updateShop };
  if (ALTERNATE_IMAGES && tag==='image') items[i].image=read(ex.ex_text(i));
  if (QUERY_ROUTES && i>0) items[i].routeKey=read(ex.ex_nav_key(i));
  return end || i+1;
}
for (let i=0; i<ex.ex_count();) i=mount(i);
if (BUNDLED_VIDEO && firstPage) firstPage.remove();

// A keyed stack reuses its compiled template. On a new visit replace the
// actual pane and its descendants, including their native control state.
function remountVisits() {
  for (let i=1; i<items.length; ++i) {
    const item=items[i];
    if (!item?.routeKey || !ex.ex_visible(i) || read(ex.ex_nav_key(i))===item.routeKey) continue;
    let j=mount(i,item.el);
    while (j<items.length && ex.ex_parent(j)>=i) j=mount(j);
    i=j-1;
  }
}

function updateImage(i, item, attrs) {
  const source = ex.ex_visible(i) && read(ex.ex_text(i));
  if (source === item.source) return;
  if (item.url) URL.revokeObjectURL(item.url);
  item.url = null;
  const img = ALTERNATE_IMAGES ? item.el : document.createElement('img');
  if (!ALTERNATE_IMAGES) item.el.replaceWith(img);
  item.el = img;
  item.old = null;
  item.source = source;
  if (!source) return;
  const done = (kind, reason) => {
    if (items[i]===item && item.el === img && ex.ex_event(i,kind,write(reason))) refresh();
  };
  img.onload = () => done(16384,'');
  img.onerror = () => done(32768,'error');
  img.referrerPolicy = 'no-referrer';
  img.decoding = 'async';
  img.loading = attrs.loading || 'eager';
  if (attrs.fetchpriority) img.fetchPriority = attrs.fetchpriority;
  if (ex.ex_width(i)) img.width = ex.ex_width(i);
  if (ex.ex_height(i)) img.height = ex.ex_height(i);
  const size = ex.ex_asset_size(i);
  if (size) {
    const data = new Uint8Array(ex.memory.buffer, ex.ex_asset_data(i), size);
    const type = source.endsWith('.svg') ? 'image/svg+xml' : 'image/png';
    item.url = URL.createObjectURL(new Blob([data],{type}));
    img.src = item.url;
  } else if (CHAT_HISTORY) {
    if (source.length<=1048608 && /^data:image\/(?:png|jpeg|webp);base64,[a-zA-Z0-9+/]+={0,2}$/.test(source))
      img.src=source;
    else queueMicrotask(img.onerror);
  } else if (source.startsWith('/') && /^https?:$/.test(location.protocol) &&
             URL.canParse(source,location.href) && new URL(source,location.href).origin===location.origin) {
    img.src = source;
  } else if (/^https:\/\//i.test(source) || /^http:\/\/127\.0\.0\.1:1\//.test(source)) {
    img.src = source;
  } else queueMicrotask(img.onerror);
}

function refresh(link=false) {
  if (ROUTED && QUERY_ROUTES && routes.before) routes.before();
  if ((GUARD_PANES || ROUTE_RESET) && !routes.prepare()) return;
  if (QUERY_ROUTES && !STACK_FRAMES) remountVisits();
  if (EXIT_ROWS) exactExits.begin(items,ex);
  let scrolls;
  const modal = SHEETS ? ex.ex_modal() : -1;
  const outlet = modal >= 0 ? ex.ex_parent(modal) : -1;
  for (let i=0; i<items.length; ++i) {
    let item = items[i];
    if (!item) continue;
    if (FIELD_EVENTS && item.offered!==undefined && (ex.ex_disabled(i) || !ex.ex_visible(i)))
      item.offered=undefined;
    if (ALTERNATE_IMAGES && item.image!==undefined && item.image!==read(ex.ex_text(i))) {
      // Recreate the element with its own click handlers when a source
      // changes type. A stale photo load must not update its replacement.
      const focused=item.el===document.activeElement;
      if (item.url) URL.revokeObjectURL(item.url);
      mount(i,item.el);
      item=items[i];
      if (focused) item.restoreFocus=true;
    }
    // Keep the last rendered visit under an open sheet. Apply accumulated
    // changes once the visit is exposed again, including when Back closes it.
    if (SHEETS && modal >= 0) {
      const parent = ex.ex_parent(i);
      item.covered = parent === outlet
        ? i !== modal && ex.ex_visible(i) && item.old && item.old.style.display !== 'none' && !!read(ex.ex_nav_key(i))
        : items[parent]?.covered;
      if (item.covered) continue;
    }
    // Inactive visits and inspectors keep their controls mounted.
    // Their attributes will be read again when the route becomes active.
    if ((DUO || STACK_FRAMES) && item.old?.style.display==='none' && !ex.ex_visible(i)) continue;
    const node = describe(ex, read, i, roles);
    const { name, style, attrs, text } = node;
    if (LIVE_GROUND && i===0) {
      const color=ground(node);
      document.body.style.setProperty('--exact-ground',color || 'unset');
      if ('color-scheme' in style)
        document.body.style.setProperty('--exact-scheme',style['color-scheme'] || 'unset');
    }
    if (WINDOW_UNLOAD && (ex.ex_event_mask(i)&131072)) {
      // An inactive editor must not keep the page ineligible for the back/forward cache.
      if (ex.ex_visible(i) && !item.leave) {
        item.leave=event=>{
          if (!ex.ex_event(i,131072,write(''))) return;
          if (ex.ex_prevented()) {
            event.preventDefault();
            event.returnValue=true;
          }
          refresh();
        };
        window.addEventListener('beforeunload',item.leave);
      } else if (!ex.ex_visible(i) && item.leave) {
        window.removeEventListener('beforeunload',item.leave);
        item.leave=null;
      }
    }
    if (CALTRAIN) rail.style(node,read(ex.ex_tag(i)));
    if (DUO) duo.style(i,node,item);
    if (FILES && name==='img') files.image(i,item);
    // The published Shop fixture has no photo bytes. Empty local data
    // retains the contract's alt text without contacting the demo host.
    else if (SHOP && name==='img') attrs.src='data:,';
    else if (PHOTOS && !SHOP && name==='img') updateImage(i,item,attrs);
    if (SHOP && name==='a') {
      // The only external link is the checkout on the example domain.
      delete attrs.href;
      attrs.role='link';
      attrs['aria-disabled']='true';
    }
    const { el, glyph, old } = item;
    if (RESIZE_EVENTS && (ex.ex_event_mask(i)&(1<<28))) {
      const target=ex.ex_visible(i) ? el : null;
      if (item.observed!==target) {
        if (item.observed) retireResize(item.observed);
        item.observed=target;
        if (target) observeElement(target,({width,height})=>{
          if (READ_BOXES) sampleBoxes({target});
          if (ex.ex_resize(i,width,height)) refresh();
        });
      }
    }
    if (POINTER_EVENTS && (ex.ex_event_mask(i)&15)) {
      if (!ex.ex_visible(i) && el.parentNode) {
        retirePointer(el);
        el.replaceWith(item.pointerSlot=document.createComment(''));
      } else if (ex.ex_visible(i) && item.pointerSlot) {
        item.pointerSlot.replaceWith(el);
        item.pointerSlot=null;
      }
    }
    if (FOCUS_EVENTS && item.focusAnchor && ex.ex_visible(i)) {
      item.focusAnchor.replaceWith(el);
      item.focusAnchor=null;
    }
    if (CALTRAIN) {
      const parent=items[ex.ex_parent(i)]?.el || document.body;
      if (el.parentNode!==parent) parent.append(el);
    }
    if (GESTURES) motion.row(el, i);
    // The original SurfaceHost observes connection changes. Keep a live
    // feed mounted between sections and detach it when leaving the route.
    if (SDUI && item.anchor) {
      if (!ex.ex_visible(i) && el.isConnected) el.replaceWith(item.anchor);
      else if (ex.ex_visible(i) && !el.isConnected) item.anchor.replaceWith(el);
    }
    if (OPTION_ROWS && (name==='option' || name==='optgroup')) {
      // A hidden option still appears in a select or datalist's options collection.
      if (!ex.ex_visible(i) && el.parentNode) el.replaceWith(item.slot=document.createComment(''));
      else if (ex.ex_visible(i) && item.slot) {
        item.slot.replaceWith(el);
        item.slot=null;
      }
    }
    if (!ex.ex_visible(i) && name !== 'dialog') {
      if (EARLY_IMAGES && retired) retired.add(i);
      style.display = 'none';
      // An unbound list slot may carry the first item's generated identifier.
      delete attrs['data-testid'];
    }
    if (old) {
      for (const key in old.style) if (!(key in style)) el.style.removeProperty(key);
      for (const key in old.attrs) if (!(key in attrs)) el.removeAttribute(key);
    }
    for (const key in style) if (style[key] !== old?.style[key]) el.style.setProperty(key, style[key]);
    for (const key in attrs) if (attrs[key] !== old?.attrs[key]) el.setAttribute(key, attrs[key]);
    if (name==='input' && (attrs.type==='checkbox' || attrs.type==='radio')) el.checked=!!ex.ex_checked(i);
    else if (FIELDBOOK && name==='textarea' && el.localName==='div') {
      const value=read(ex.ex_text(i));
      if (value!==item.value) book.preview(el,item.value=value);
    } else if (SELECTS && name==='select') {
      item.value=ex.ex_has_text(i) ? read(ex.ex_text(i)) : null;
    } else if (name === 'input' || name==='textarea') {
      const value = attrs.type==='range' ? attrs.value ?? read(ex.ex_text(i)) : read(ex.ex_text(i));
      if (value !== item.value) el.value = item.value = value;
    } else if (LINE_MENUS && name==='option' && text.includes('\t\n')) {
      if (text!==old?.text) {
        const split=text.indexOf('\t\n')+2;
        const title=document.createElement('span'), detail=document.createElement('small');
        title.textContent=text.slice(0,split);
        detail.textContent=text.slice(split);
        el.replaceChildren(title,detail);
        // Changing option children alone does not refresh selectedcontent.
        // Reselect the edited option once the rest of its group is ready.
        if (el.selected && el.isConnected) el.closest('select').selectedIndex=0;
      }
    } else if (!glyph && (text || old?.text) && text !== old?.text) {
      if (LINK_ATOMS && node.atoms) atomMarkdown(el,text,node.atoms,!!(ex.ex_control_mask?.(i)&256));
      else if (CHAT_HISTORY && node.markup==='markdown') conversation.markdown(el,text);
      else if (FILES && node.markup==='markdown') files.markdown(el,text);
      else if (LOCAL_CHAT && node.markup==='markdown') chat.markdown(el,text);
      else if (DUO && node.markup==='markdown') duo.markdown(el,text);
      else if (STREAM_MARKDOWN && node.markup==='markdown') atomMarkdown(el,text,null,false,true);
      else if (MARKUP && node.markup==='markdown') atomMarkdown(el,text);
      else el.textContent = text;
    }
    if (node.scrollTop!==old?.scrollTop || node.scrollLeft!==old?.scrollLeft)
      (scrolls??=[]).push([el,node.scrollTop,node.scrollLeft]);
    item.old = node;
    if (ALTERNATE_IMAGES && item.restoreFocus) {
      item.restoreFocus=false;
      el.focus({preventScroll:true});
    }
    if (BUNDLED_VIDEO && name==='video') updateVideo(ex,read,write,refresh,i,item);
    if (PLAYER && (name==='audio' || name==='video')) player.media(i,item);
    if ((SHOP || ITEM_ENTRY) && item.updateShop) item.updateShop();
    if (STOCK) stock.render(el,i,attrs);
    if ((BADGE || FRAME || VIEWER) && item.preview) item.preview(attrs);
    if ((METER || TERMINAL) && item.draw) item.draw();
    if (LISTS && item.list) item.list();
  }
  if (EXIT_ROWS) exactExits.end();
  // Wait for the children to provide scroll extents. Re-rendering
  // with an unchanged binding preserves the reader's manual scroll.
  if (scrolls) for (const [el,top,left] of scrolls) el.scrollTo({top,left});
  // Options acquire their values after the parent in document order.
  if (SELECTS) for (const item of items) if (item?.el.localName==='select') syncChoice(item);
  if (DIALOGS) {
    const next = items[ex.ex_dialog()]?.el;
    if (dialog !== next) {
      dialog?.close();
      dialog = next;
      dialog?.showModal();
    }
  }
  if (BOUND_DIALOGS) for (const binding of boundDialogs.values()) binding.update();
  if (ROUTED) routes.update(link);
  if (WALL_TIME && ex.ex_take_wall_refresh()) updateWall();
  if (PERSIST) saveSettings();
  if (METADATA) content.update();
  if (updateRequests) updateRequests();
  if (PERMISSION_SITES) for (const i of PERMISSION_SITES) checkPermission(i);
  if (SHEET) workbook.update();
  if (FILES) files.update();
  if (FIELDBOOK) book.update();
  if (LOCAL_CHAT) chat.update();
  if (CHAT_HISTORY) conversation.update();
  if (PLAYER) player.update();
  if (CALTRAIN) rail.update();
  if (DUO) duo.update();
  if (TIMERS) updateTimers();
  if (STOCK) stock.services();
  if (BADGE) badge.services();
  if (FRAME) camera.services();
  if (CAPTURE) capture();
  if (SENTRY) report();
  if (PANES) panes.commands();
  if (BUNDLED_VIDEO) mediaSyncAll();
  if (CONTROL_COMMANDS || BUNDLED_VIDEO) deliverCommands(ex,read,document,items);
  if (!CONTROL_COMMANDS) {
    if (WINDOW_FOCUS && ex.ex_take_focus()) window.focus();
    if (FOCUS_TARGET) {
      const id=read(ex.ex_take_focus_id());
      if (id) focusTarget(ex,read,document,items,id);
    }
  }
}
refresh();
if (EARLY_IMAGES && held?.length) {
  // A control removed by a previous press no longer owns its held click,
  // even if the same template was mounted again by the time we reach it.
  for (const i of held) {
    const target=items[i]?.el;
    if (retired.has(i) || !target || !ex.ex_visible(i) || target.matches(':disabled') || target.closest('[inert]')) continue;
    target.dispatchEvent(new MouseEvent('click',{bubbles:true,cancelable:true}));
  }
  retired=null;
}
if (ANCHORS) installAnchors();
if (CONTRAST) document.body.dispatchEvent(new Event('exact-viewport-ready'));
if (FIELDBOOK) book.workspace();
if (SDUI) (await import('./sdui.js')).showcase(ex,read);
if (GROUPED) {
  for (const list of document.querySelectorAll('[data-exact-list-style="inset-grouped"]')) {
    list.setAttribute('role','group');
    for (const section of list.querySelectorAll(':scope > section')) {
      const header = section.querySelector(':scope > header');
      const footer = section.querySelector(':scope > footer');
      const body = document.createElement('div');
      body.setAttribute('role','list');
      if (header) {
        if (!header.id) header.id = '_exact_group_'+items.findIndex(item=>item?.el===header);
        body.setAttribute('aria-labelledby',header.id);
      }
      for (const row of [...section.children]) {
        if (row === header || row === footer) continue;
        const item = document.createElement('div');
        item.setAttribute('role','listitem');
        if (row.localName==='a') {
          const accessory=icon('symbol:forward-chevron');
          accessory.setAttribute('data-accessory','');
          row.append(accessory);
        }
        item.append(row);
        body.append(item);
      }
      section.insertBefore(body,footer);
    }
  }
}
