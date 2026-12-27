import { stackSheets } from '../../host/web/navigation/sheet-stack.js';
import { onPageOffer, offerPage, pageOffer, holdPage, projected, PAGE } from '../../host/web/navigation/page-scroll.js';

// The runtime intersects the active holders. Only the browser knows the
// physical orientation at capture time and when the page loses a lock.
function locks(ex) {
  const names = ['portrait-primary', 'portrait-secondary', 'landscape-primary', 'landscape-secondary'];
  let captured = 0, asked, ticket;
  function rotate(force) {
    const flags = ex.ex_orientation();
    const o = screen.orientation;
    if (!o?.lock) return;
    if (flags <= 0 || !(flags & 16)) captured = 0;
    else if (!captured) captured = (1 << names.indexOf(o.type)) & 15 || 15;
    const natural = (o.angle % 180 === 0) === o.type.startsWith('portrait') ? 1 : 4;
    const bits = flags <= 0 ? 0 : (flags & 15) & (captured || 15) & (flags & 32 ? natural : 15);
    const word = flags === 47 ? 'natural' : bits === 15 ? 'any' : bits === 3 ? 'portrait'
      : bits === 12 ? 'landscape' : names.find((_, i) => bits === 1 << i);
    if (!force && word === asked) return;
    asked = word;
    if (!word) {
      if (ticket) {
        try { o.unlock(); } catch { /* The browser can release it first. */ }
      }
      ticket = null;
    } else if (!document.hidden) {
      const current = ticket = {};
      // A platform may require fullscreen. Retry on fullscreen/visibility
      // change without losing the orientation captured by "current".
      o.lock(word).catch(() => { if (ticket === current) ticket = null; });
    }
  }
  let sentinel, pending = false;
  async function wake() {
    const want = !!ex.ex_wake() && !document.hidden;
    if (sentinel?.released) sentinel = null;
    if (!want && sentinel) {
      const previous = sentinel;
      sentinel = null;
      await previous.release().catch(() => {});
    }
    if (!want || pending || sentinel || !navigator.wakeLock?.request) return;
    pending = true;
    try {
      const lock = await navigator.wakeLock.request('screen');
      if (!ex.ex_wake() || document.hidden || lock.released) return await lock.release();
      sentinel = lock;
      lock.addEventListener('release', () => {
        if (sentinel === lock) {
          sentinel = null;
          wake();
        }
      }, { once: true });
    } catch {
      // Visibility, battery or permission can make the lock unavailable.
    } finally {
      pending = false;
    }
  }
  document.addEventListener('fullscreenchange', () => rotate(true));
  document.addEventListener('visibilitychange', () => { rotate(true); wake(); });
  return () => { rotate(false); wake(); };
}

export function presentation(ex, items, refresh) {
  const updateLocks = locks(ex);
  let dialog, modal, stack, page;
  onPageOffer(() => {
    const next = pageOffer(() => false);
    if (page === next) return;
    page?.route.removeAttribute('data-exact-frame');
    page?.scroller.removeAttribute(PAGE);
    const nav = items[0].el;
    nav.toggleAttribute('data-exact-frame', !!next);
    nav.toggleAttribute('data-exact-page-stack', !!next);
    if (next) {
      document.documentElement.dataset.scrolldocument = 'route';
      next.route.dataset.exactFrame = '';
      next.scroller.setAttribute(PAGE, '');
    } else delete document.documentElement.dataset.scrolldocument;
    holdPage(next);
    page = next;
  });
  const restore = new WeakMap();
  document.addEventListener('keydown', e => {
    if (!dialog && modal && e.key === 'Escape' && !e.defaultPrevented && ex.ex_back()) {
      e.preventDefault();
      refresh(true);
    }
  });
  return () => {
    const root = items[0].el;
    const base = root.querySelector(':scope > [navigationKey]:not([navigationPresentation])');
    if (base) {
      offerPage(root, base);
      projected();
    }
    const next = items[ex.ex_modal()]?.el;
    const open = items[ex.ex_dialog()]?.el;
    document.documentElement.toggleAttribute('data-exact-scroll-locked', !!(next || open));
    if (next) stack = next.parentElement;
    if (stack) {
      stack.dataset.exactScrim = next ? 'on' : 'off';
      const routes = [...stack.children].filter(el => el.hasAttribute('navigationKey'));
      const sheets = new Set();
      const shown = routes.map((route, index) => {
        const top = route === next;
        const covered = !!next && !top;
        route.inert = covered;
        route.toggleAttribute('data-exact-covered', covered);
        if (route.getAttribute('navigationPresentation') !== 'modal') return -1;
        route.dataset.exactDialog = '';
        route.setAttribute('role', 'dialog');
        route.setAttribute('aria-modal', 'true');
        if (top) route.tabIndex = -1;
        else route.removeAttribute('tabindex');
        if (!sheets.size) route.removeAttribute('data-exact-sheet-stacked');
        else if (!route.hasAttribute('data-exact-sheet-stacked')) route.dataset.exactSheetStacked = '';
        sheets.add(index);
        return index;
      });
      if (routes.length) stackSheets(routes, shown, sheets, routes.indexOf(next));
      if (modal !== next) {
        const previous = modal && restore.get(modal);
        if (previous?.isConnected && (!next || next.contains(previous))) previous.focus({ preventScroll: true });
        else if (next) {
          restore.set(next, document.activeElement);
          next.focus({ preventScroll: true });
        }
        modal = next;
      }
      if (!next) stack = null;
    }
    if (dialog !== open) {
      if (dialog?.open) dialog.close();
      dialog = open;
      if (dialog) {
        dialog.oncancel = event => {
          event.preventDefault();
          if (ex.ex_dismiss()) refresh();
        };
        dialog.showModal();
      }
    }
    updateLocks();
  };
}
