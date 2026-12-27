// Browser behavior for the standard menus and alert dialogs. Use the same
// popover positioning, dismissal and focus rules as the other Web host.
import { contextAt, placePopovers } from '../../host/web/navigation/popover.js';
import { stampOpenings } from '../../host/web/navigation/layers.js';
import '../../host/web/menu-rows.js';

export function surfaces(ex, read, write, refresh) {
  stampOpenings();
  placePopovers();
  globalThis.exact.menuRows();

  function prepare(items) {
    for (const [i, item] of items.entries()) {
      if (!item) continue;
      const { el } = item;
      if (el.matches('dialog[role="alertdialog"]')) {
        const message = document.createElement('div');
        const actions = document.createElement('div');
        message.dataset.alertpart = 'message';
        message.setAttribute('role', 'group');
        message.setAttribute('aria-label', read(ex.ex_label(i)));
        actions.dataset.alertpart = 'actions';
        actions.style.display = 'flex';
        for (const child of [...el.children]) {
          (child.localName === 'button' ? actions : message).append(child);
        }
        el.append(message, actions);
        el.setAttribute('closedby', 'closerequest');
      }
      if (ex.ex_event_mask(i) & 256) el.addEventListener('contextmenu', event => {
        event.preventDefault();
        if (ex.ex_event(i, 256, write(''))) refresh();
        const id = el.getAttribute('contextpopover');
        if (id) contextAt(event, () => [document.getElementById(id), el]);
      });
    }
  }

  // Keep these calls on the originating user activation. An unavailable
  // browser capability or a cancelled sheet does not undo the C action.
  function effects() {
    for (;;) {
      const kind = read(ex.ex_effect_kind());
      if (!kind) return;
      const args = JSON.parse(read(ex.ex_effect_args()));
      ex.ex_effect_pop();
      try {
        if (kind === 'haptic') navigator.vibrate?.(12);
        else if (kind === 'copyText') navigator.clipboard?.writeText(args.text).catch(() => {});
        else if (kind === 'share') navigator.share?.(args).catch(() => {});
        else if (kind === 'openURL' && /^(https?:|mailto:|tel:)/i.test(args.url))
          window.open(args.url, '_blank', 'noopener,noreferrer');
      } catch { /* API unavailable in this browsing context */ }
    }
  }
  return { prepare, effects };
}

const attrs = new Set(['popover', 'contextPopover', 'popovertarget', 'popovertargetaction',
  'type', 'autocomplete', 'maxlength', 'enterkeyhint', 'rows', 'min', 'max', 'value']);

export function property(item, key, value) {
  const { el } = item;
  if (attrs.has(key)) {
    el.setAttribute(key, value);
    if (key === 'popover') el.dataset.defaultsurface = 'true';
    if (key === 'type' && value === 'range') {
      delete el.dataset.native;
      el.dataset.exactControl = '';
      el.setAttribute('role', 'slider');
    }
    if (key === 'contextPopover') el.dataset.exactOn = 'press contextmenu';
  } else if (key === 'href' && el.localName === 'a') {
    if (/^(https?:|mailto:|tel:)/i.test(value)) {
      el.href = value;
      el.rel = 'external noopener';
      el.target = '_blank';
    }
  } else if (key === 'destructive') el.dataset.destructive = value;
  else if (key === '-exact-press-haptic') {
    el.style.setProperty('--exact-press-haptic', value);
    if (!el.hasAttribute('data-exact-on')) el.dataset.exactOn = 'press';
    el.onclick = () => navigator.vibrate?.(12);
  } else if (key === 'display') item.display = value;
  else return false;

  if ((key === 'contextPopover' || key === '-exact-press-haptic') && el.localName === 'button') {
    delete el.dataset.native;
    delete el.dataset.buttonStyle;
    el.style.appearance = 'none';
    item.display = 'block';
  }
  return true;
}
