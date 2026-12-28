import {splitLayout} from './splits.js';
import {routeSession} from './route-session.js';

// The browser owns Back. The C stack stays authoritative for the selected
// route, tab visits and explicit back() actions in the contract.
export function navigation(ex, items, read, write, refresh) {
  const online = /^https?:$/.test(location.protocol);
  const route = () => read(ex.ex_location());
  // A guarded main can share its parent with controls outside the outlet.
  const guardRoot=GUARD_PANES ? ex.ex_parent(GUARD_PANES[0][0]) : 0;
  const guardFocus=guardRoot && new Map();
  let sheet, current, visit, fragment, level;
  let resetId=ROUTE_RESET && ex.ex_reset_id(),received=false;
  let publishedTab;
  let deferredPath;
  const session=SESSION_KEY && online && routeSession(SESSION_KEY,(path,cleared,wait)=>{
    const ptr=write(path) || write('/');
    if (ptr && ex.ex_session_receive(ptr,+cleared)) {
      deferredPath=null;
      received=true;
      if (SESSION_READS && !wait) ex.ex_session_check();
      refresh();
    }
  },()=>{
    if (SESSION_READS && ex.ex_session_check()) refresh();
  });
  function publishRouter() {
    if (!window.navigation?.updateCurrentEntry) return;
    const keys=new Set();
    for (let i=0; ;++i) {
      const pattern=read(ex.ex_history_pattern(i));
      if (!pattern) break;
      for (const part of pattern.split('/')) if (part.startsWith(':')) keys.add(part.slice(1));
    }
    function entries(tab) {
      const stack=[];
      for (let i=0; ;++i) {
        const id=ex.ex_history_id(tab,i);
        if (id<0) return stack;
        const field=n=>read(ex.ex_history_field(tab,i,n));
        const url=field(1), path=url.split('?')[0].split('/'), pattern=field(4).split('/');
        const params=Array.from(keys,key=>{
          const at=pattern.indexOf(':'+key);
          if (at<0) return '';
          try { return decodeURIComponent(path[at]); } catch { return path[at]; }
        });
        stack.push([id,field(0),url,field(2),params,field(3)]);
      }
    }
    const tabs=Array.from({length:ex.ex_history_tabs()},(_,i)=>[read(ex.ex_history_field(i,0,2)),entries(i)]);
    const selected=tabs[ex.ex_history_selected()];
    const router={next:ex.ex_history_next(),stack:selected ? selected[1] : entries(0)};
    if (selected) Object.assign(router,{tabs,tab:selected[0]});
    const state={router};
    if (session) state.authGen=session.generation();
    window.navigation.updateCurrentEntry({state});
  }
  // Save visit identity with the address. On Forward the departed child
  // no longer belongs to the C stack. Reuse it only in this document and
  // only if its live ancestors are still the ones recorded on arrival.
  function entry(state) {
    if (ROUTE_RESET) state={...state,resetId:ex.ex_reset_id()};
    if (!QUERY_ROUTES && !guardRoot) return state;
    const tab=ex.ex_history_selected(),stack=[];
    for (let i=0;;++i) {
      const id=ex.ex_history_id(tab,i);
      if (id<0) break;
      stack.push([id,read(ex.ex_history_field(tab,i,1))]);
    }
    return {...state,tab,stack,scope:performance.timeOrigin};
  }
  function restore(state) {
    const {scope,tab,stack,path}=state;
    if (scope!==performance.timeOrigin || !Number.isInteger(tab) || !Array.isArray(stack) || !stack.length)
      return false;
    for (let i=0;i<stack.length-1;++i)
      if (stack[i]?.[0]!==ex.ex_history_id(tab,i) || stack[i]?.[1]!==read(ex.ex_history_field(tab,i,1))) return false;
    const top=stack.at(-1);
    if (!Number.isInteger(top?.[0]) || top[1]!==path.split('#')[0]) return false;
    const ptr=write(path);
    return ptr && ex.ex_query_arrive(ptr,tab,stack.length,top[0]);
  }
  // A keyed page can reuse a scroll node across visits. Preserve the
  // position of independent panes and sheets when switching the root.
  const scrollers = [];
  for (let i=0; i<ex.ex_count(); ++i) {
    const tag=read(ex.ex_tag(i));
    if (tag!=='scroll' && !(QUERY_ROUTES && tag==='list')) continue;
    let parent=ex.ex_parent(i);
    while (parent>0 && !read(ex.ex_nav_key(parent))) parent=ex.ex_parent(parent);
    if (parent===0) scrollers.push(i);
  }
  // Save the outgoing view before the new list can shrink its scroll
  // range. A query edit with unchanged identity keeps the live scroll ports.
  const readings=QUERY_ROUTES && (scrollers.length || read(ex.ex_nav_key(0))) && new Map();
  function sample() {
    return [scrollX,scrollY,...scrollers.flatMap(i=>{
      const el=items[i].el;
      return [el.scrollLeft,el.scrollTop];
    })];
  }
  function before() {
    if (visit && visit!==read(ex.ex_nav_key(0))) {
      readings.set(visit,sample());
      if (readings.size>128) readings.delete(readings.keys().next().value);
    }
  }
  function place(key) {
    const saved=readings.get(key);
    window.scrollTo({left:saved?.[0]??0,top:saved?.[1]??0,behavior:'instant'});
    scrollers.forEach((i,j)=>{
      const {el,old}=items[i];
      el.scrollTo({left:saved?.[2*j+2] ?? old?.scrollLeft ?? 0,
        top:saved?.[2*j+3] ?? old?.scrollTop ?? 0,behavior:'instant'});
    });
  }
  // An unkeyed outlet keeps previous visits painted under the active
  // visit. Only the front page participates in focus and hit testing.
  const frames = [];
  let front;
  function attach(i, el) {
    const parent = ex.ex_parent(i);
    if (parent < 0 || !read(ex.ex_nav_key(i)) || !read(ex.ex_nav_back(parent)) || read(ex.ex_nav_key(parent))) return;
    frames.push({i,el});
    el.dataset.routeFrame = '';
    el.tabIndex = -1;
  }
  function updateFrames() {
    const next = frames.findLast(frame => ex.ex_visible(frame.i));
    if (next === front) return;
    const moved = !!front;
    for (const frame of frames) frame.el.inert = frame !== next;
    front = next;
    if (moved && front) front.el.focus({preventScroll:true,focusVisible:true});
  }
  function back() {
    if (ex.ex_back()) refresh();
  }
  if (online) {
    const path = (LIVE_PAGES ? location.pathname.replace(/\/(index\.html)?$/,'') || '/' :
      location.pathname.endsWith('/index.html') ? '/' : location.pathname) + location.search + location.hash;
    if (!OPENING && path !== '/') {
      const ptr = write(path);
      if (ptr) {
        if (SESSION_READS && ex.ex_session_pending(ptr)) deferredPath=path;
        else if (QUERY_ROUTES || ROUTE_RESET) ex.ex_query_arrive(ptr,0,0,0);
        else ex.ex_go(ptr);
      }
    }
    if (readings) history.scrollRestoration='manual';
    current = entry({ path:route() });
    if (ROUTE_RESET && !deferredPath && current.path!==path) history.replaceState(current,'',current.path);
    else history.replaceState(current,'');
    if (SAVED_ROUTES) publishRouter();
    // Keep navigations between published pages in this instance. A pushState
    // from update() is already same-document and must not dispatch twice.
    if (LIVE_PAGES) window.navigation?.addEventListener('navigate',event=>{
      if (!event.canIntercept || event.destination.sameDocument ||
          !['push','replace'].includes(event.navigationType) || event.downloadRequest!=null || event.formData) return;
      const url=new URL(event.destination.url);
      if (url.origin!==location.origin) return;
      const path=url.pathname+url.search+url.hash;
      event.intercept({handler() {
        if (!ex.ex_go(write(path))) return location.reload();
        current={path:route(),previous:current.path};
        window.navigation.updateCurrentEntry({state:current});
        refresh();
      }});
    });
    addEventListener('popstate', ({ state }) => {
      if (LIVE_PAGES && !state) state=window.navigation?.currentEntry?.getState();
      if (typeof state?.path!=='string' || !state.path) return;
      if ((QUERY_ROUTES || guardRoot) && (!ROUTE_RESET || resetId===state.resetId) && restore(state)) {
        current=state;
        refresh();
        publishRouter();
        return;
      }
      if (current.previous === state.path && route().split('#')[0] !== state.path.split('#')[0]) {
        ex.ex_back();
        if (ex.ex_dialog()>=0) {
          // A dirty form intercepted Back. Restore the current URL without
          // discarding the original entry or overwriting the C draft.
          history.pushState(current,'',current.path);
          refresh();
          return;
        }
      }
      current = state;
      if (route() !== state.path) ex.ex_go(write(state.path));
      refresh();
    });
  }
  let splitPath, splitFrame;
  function splitView(key) {
    const list=items[ROUTE_SPLIT].el;
    const top=ex.ex_visible(ROUTE_SPLIT) && read(ex.ex_nav_key(ROUTE_SPLIT))===key;
    const shown=window.innerWidth>=900;
    list.dataset.routeList=String(SPLIT_WIDTH);
    for (let i=1;i<items.length;++i) {
      if (ex.ex_parent(i)===0 && read(ex.ex_nav_key(i)))
        items[i].el.dataset.routeTop=String(!!ex.ex_visible(i) && read(ex.ex_nav_key(i))===key);
    }
    list.inert=!top && !shown;
    const changed=key!==visit && !!visit;
    const path=read(ex.ex_split_path());
    const replaced=top && splitPath && splitPath!==path;
    splitPath=path;
    if (!changed) return;
    cancelAnimationFrame(splitFrame);
    const reset=()=>{
      window.scrollTo({top:0,left:0,behavior:'instant'});
      for (const i of scrollers) items[i]?.el.scrollTo({left:0,top:0,behavior:'instant'});
      if (top && (!shown || replaced)) for (const pane of list.querySelectorAll('*'))
        if (pane.scrollTop || pane.scrollLeft) pane.scrollTo({left:0,top:0,behavior:'instant'});
    };
    if (shown && top && !replaced) splitFrame=requestAnimationFrame(reset);
    else reset();
  }
  const layout=SPLIT_PANES && splitLayout(ex,items,read,refresh,SPLIT_PANES);
  if (ROUTE_SPLIT && !layout) {
    addEventListener('wheel',()=>cancelAnimationFrame(splitFrame),{passive:true});
    addEventListener('resize',()=>splitView(visit));
  }
  let preparing=false,guardDepth,focusGuard,restoreFocus;
  function checkSession() {
    if (!session) return;
    if (deferredPath) {
      const ptr=write(deferredPath);
      if (resetId!==ex.ex_reset_id() || route()!==current.path) deferredPath=null;
      else if (ptr && !ex.ex_session_pending(ptr)) {
        deferredPath=null;
        ex.ex_query_arrive(ptr,0,0,0);
        // Settling the initial address is still startup. It must not
        // move keyboard focus as a later navigation would.
        visit=null;
        current=entry({path:route()});
        history.replaceState(current,'',current.path);
        publishRouter();
      }
    }
    if (!ex.ex_session_writing() && session.finish()) ex.ex_session_check();
  }
  function prepare() {
    if (ROUTE_RESET) {
      // The browser may reject a reset. Resolve history before showing
      // the new view, starting a POST or informing the other windows.
      if (SESSION_READS) checkSession();
      if (online && (received || resetId!==ex.ex_reset_id())) {
        const local=!received;
        received=false;
        const next=entry({path:route()});
        try {
          if (publishedTab!==ex.ex_history_selected()) history.pushState(next,'',next.path);
          else history.replaceState(next,'',next.path);
        }
        catch {
          ex.ex_guard_commit(0);
          return false;
        }
        current=next;
        resetId=ex.ex_reset_id();
        if (local && session) {
          const busy=SESSION_READS && ex.ex_session_writing();
          session.publish(current.path,busy);
          if (SESSION_READS && !busy) ex.ex_session_check();
        }
        publishRouter();
      }
      ex.ex_guard_commit(1);
      return true;
    }
    // Blur is synchronous. A nested blur action must amend the same
    // history transaction, before a new pane or request is published.
    if (preparing) return false;
    preparing=true;
    try {
      const root=items[guardRoot].el;
      const active=document.activeElement;
      const key=read(ex.ex_nav_key(guardRoot));
      const moved=visit && visit!==key;
      focusGuard=moved && root.contains(active);
      const traversal=online && current.path===route();
      if (focusGuard || (moved && !traversal && ex.ex_guard_depth()<guardDepth)) active.blur();
      const depth=ex.ex_guard_depth();
      const reset=ex.ex_guard_reset();
      if (online && (reset || current.path!==route())) {
        const next=entry({path:route(),previous:reset?undefined:current.path});
        try {
          if (reset || depth<=guardDepth) history.replaceState(next,'',next.path);
          else history.pushState(next,'',next.path);
        } catch {
          ex.ex_guard_commit(0);
          return false;
        }
        current=next;
      }
      ex.ex_guard_commit(1);
      if (online) publishRouter();
      // Only record focus after history accepts the visit. The outer
      // controls stay mounted across Back and Forward in a nested outlet.
      restoreFocus=null;
      if (guardFocus && moved) {
        guardFocus.set(visit,active);
        if (guardFocus.size>128) guardFocus.delete(guardFocus.keys().next().value);
        if (traversal) restoreFocus=guardFocus.get(key);
      }
      guardDepth=depth;
      return true;
    } finally {
      preparing=false;
    }
  }
  function update(link) {
    const tabChanged=ROUTE_RESET && publishedTab!==ex.ex_history_selected();
    if (ROUTE_RESET) publishedTab=ex.ex_history_selected();
    if (GUARD_PANES) {
      const active=read(ex.ex_history_field(0,guardDepth-1,0));
      for (const [index,name] of GUARD_PANES) {
        const pane=items[index].el;
        pane.inert=name!==active;
        pane.hidden=pane.inert;
      }
    }
    if (STACK_FRAMES) updateFrames();
    const key = read(ex.ex_nav_key(guardRoot));
    if (layout) layout(key);
    else if (ROUTE_SPLIT) splitView(key);
    if (!ROUTE_SPLIT && key && key !== visit && visit) {
      if (readings) place(key);
      else {
        if (QUERY_ROUTES || SAVED_ROUTES) window.scrollTo({left:0,top:0,behavior:'instant'});
        for (const i of scrollers) items[i]?.el.scrollTo({left:0,top:0,behavior:'instant'});
      }
      if (GUARD_PANES) {
        if (restoreFocus?.isConnected && restoreFocus!==document.body) restoreFocus.focus({preventScroll:true});
        else if (focusGuard) {
          const root=items[guardRoot].el;
          if (!root.hasAttribute('tabindex')) root.tabIndex=-1;
          root.focus({preventScroll:true});
        }
      } else if (LIVE_PAGES && ex.ex_route_level()<level) {
        if (document.activeElement===items[0].el) document.activeElement.blur();
      } else if (LIVE_PAGES || (ROUTE_RESET && !tabChanged)) requestAnimationFrame(()=>{
        const active=document.activeElement;
        if (key!==visit || (active && !active.matches('body,[inert],[inert] *'))) return;
        const pane=items[0].el;
        const heading=pane.querySelector(':scope>header :is(h1,h2,h3,h4,h5,h6,[role=heading])');
        const node=heading?.getClientRects().length?heading:pane;
        if (!node.hasAttribute('tabindex')) node.tabIndex=-1;
        node.focus({preventScroll:true});
      });
    }
    if (QUERY_ROUTES && ROUTE_FRAGMENT) {
      const path = route();
      const hash = path.indexOf('#');
      const next = hash<0 ? '' : path.slice(hash+1);
      if (next && (next!==fragment || key!==visit)) {
        let id=next;
        try { id=decodeURIComponent(next); } catch {}
        const target=document.getElementById(id);
        target?.focus({preventScroll:true});
        target?.scrollIntoView({block:'start',behavior:'instant'});
      }
      fragment=next;
    }
    visit = key;
    const closing = sheet?.open;
    if (SHEETS) {
      const next = items[ex.ex_modal()]?.el;
      if (sheet !== next) {
        sheet?.close();
        sheet = next;
        if (sheet) {
          const stops = read(ex.ex_detents()).split(' ');
          if (stops[0]) sheet.setAttribute('navigationdetent',stops[0]);
          const title = sheet.querySelector('h1,h2,h3,h4,h5,h6,[role=heading]');
          if (title) {
            title.id ||= 'sheet-title-'+sheet.dataset.routeSheet;
            sheet.setAttribute('aria-labelledby',title.id);
          }
          sheet.showModal();
        }
      }
      const mode = items[0].old?.viewport;
      if (mode) document.querySelector('meta[name=viewport]').content =
        'width=device-width,initial-scale=1,viewport-fit='+mode;
    }
    const previousLevel = level;
    if (QUERY_ROUTES || LIVE_PAGES) level = ex.ex_route_level();
    if (!online || current.path === route()) return;
    if ((QUERY_ROUTES && !link && level===previousLevel) ||
        (ROUTE_SPLIT && !link && items[ROUTE_SPLIT].el.dataset.routeTop==='true')) {
      current=entry({...current,path:route()});
      history.replaceState(current,'',current.path);
    } else if (closing && current.previous === route()) {
      history.back();
    } else {
      current = entry({ path:route(), previous:current.path });
      history.pushState(current,'',current.path);
    }
    if (SAVED_ROUTES) publishRouter();
  }
  return { update, back, before:readings && before, prepare:(GUARD_PANES || ROUTE_RESET) && prepare,
    attach:STACK_FRAMES && attach };
}

export function setupSheet(node, i, detents, back) {
  node.dataset.routeModal = node.dataset.routeSheet = String(i);
  node.setAttribute('aria-modal','true');
  node.addEventListener('cancel', e => { e.preventDefault(); back(); });
  node.addEventListener('click', e => {
    if (e.target !== node || e.defaultPrevented) return;
    const box = node.getBoundingClientRect();
    if (e.clientY<box.top || e.clientY>=box.bottom || e.clientX<box.left || e.clientX>=box.right) back();
  });
  const stops = detents?.split(' ') || [];
  if (stops.length < 2) return;
  const handle = document.createElement('button');
  handle.type = 'button';
  handle.setAttribute('aria-label','Resize');
  handle.dataset.sheetResize = '';
  node.append(handle);
  // Supplied from the original web/src/route-sheet.js at build time.
  routeResize(node,stops);
}
