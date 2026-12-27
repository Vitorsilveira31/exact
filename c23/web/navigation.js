// The browser owns Back. The C stack stays authoritative for the selected
// route, tab visits and explicit back() actions in the contract.
export function navigation(ex, items, read, write, refresh) {
  const online = /^https?:$/.test(location.protocol);
  const route = () => read(ex.ex_location());
  let sheet, current, visit, fragment, level;
  // A keyed page can reuse a scroll node across visits. Preserve the
  // position of independent panes and sheets when switching the root.
  const scrollers = [];
  for (let i=0; i<ex.ex_count(); ++i) {
    if (read(ex.ex_tag(i))!=='scroll') continue;
    let parent=ex.ex_parent(i);
    while (parent>0 && !read(ex.ex_nav_key(parent))) parent=ex.ex_parent(parent);
    if (parent===0) scrollers.push(i);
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
    if (path !== '/') {
      const ptr = write(path);
      if (ptr) ex.ex_go(ptr);
    }
    current = { path:route() };
    history.replaceState(current,'');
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
      if (!state?.path) return;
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
  function update(link) {
    if (STACK_FRAMES) updateFrames();
    const key = read(ex.ex_nav_key(0));
    if (key && key !== visit && visit) {
      if (QUERY_ROUTES) window.scrollTo({left:0,top:0,behavior:'instant'});
      for (const i of scrollers) items[i]?.el.scrollTo({left:0,top:0,behavior:'instant'});
      if (LIVE_PAGES && ex.ex_route_level()<level) {
        if (document.activeElement===items[0].el) document.activeElement.blur();
      } else if (LIVE_PAGES) requestAnimationFrame(()=>{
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
    if (QUERY_ROUTES && !link && level===previousLevel) {
      current={...current,path:route()};
      history.replaceState(current,'',current.path);
    } else if (closing && current.previous === route()) {
      history.back();
    } else {
      current = { path:route(), previous:current.path };
      history.pushState(current,'',current.path);
    }
  }
  return { update, back, attach:STACK_FRAMES && attach };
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
