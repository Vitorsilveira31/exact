import { symbolMask, symbolPlaceholder, symbolFit } from '../../host/web/symbol-geometry.js';
import { listItem } from '../../host/web/navigation/lists.js';
import { placeTabBar } from '../../host/web/navigation/tab-bar.js';

const app = document.getElementById('exact-root');
try {
  const response = await fetch(EXACT_WASM_SRC);
  if (!response.ok) throw Error(response.statusText);
  const { instance } = await WebAssembly.instantiate(await response.arrayBuffer());
  mount(instance.exports);
} catch (error) {
  app.textContent = String(error);
  throw error;
}

function mount(ex) {
  const memory = new Uint8Array(ex.memory.buffer);
  const decoder = new TextDecoder();
  const encoder = new TextEncoder();
  const read = ptr => decoder.decode(memory.subarray(ptr, memory.indexOf(0, ptr)));
  const [column, row, text, button, input, toggle] = [0, 1, 2, 3, 4, 5];
  const items = [];
  ex.ex_init();

  function write(value) {
    const bytes = encoder.encode(value);
    if (bytes.length >= 1024 || bytes.includes(0)) return 0;
    const dst = ex.ex_buffer();
    memory.set(bytes, dst);
    memory[dst + bytes.length] = 0;
    return dst;
  }
  function edit(i, value) {
    const dst = write(value);
    if (dst) ex.ex_input(i, dst);
    refresh();
  }

  const wide = EXACT_TABS && matchMedia('(min-width: 840px)');
  const router = EXACT_ROUTED && navigation(ex, read, write, refresh);

  // Match the browser elements and their appearance markers in
  // host/web/src/element.rs. Keep controls mounted during text edits.
  for (let i = 0; i < ex.ex_count(); ++i) {
    const kind = ex.ex_kind(i);
    const tag = read(ex.ex_tag(i));
    const base = ex.ex_heading(i) ? 'h' + ex.ex_heading(i)
      : ['div', 'div', 'div', 'button', 'input', 'input'][kind];
    const el = document.createElement(tag && tag !== 'list' ? tag : base);
    const role = read(ex.ex_role(i));
    if (role) el.setAttribute('role', role);
    let content = el;
    if (tag === 'header') {
      el.dataset.exactBar = '';
    } else if (tag === 'list') {
      el.dataset.exactList = '';
      el.dataset.exactSaid = 'appearance';
      el.dataset.scroll = 'true';
      el.setAttribute('role', 'list');
      el.style.appearance = 'none';
      el.style.position = 'relative';
    } else if (tag === 'select') {
      el.style.maxWidth = '100%';
    } else if (tag === 'option') {
      el.value = read(ex.ex_option(i));
    } else if (kind === column || kind === row) {
      el.style.display = 'flex';
      if (kind === column) el.style.flexDirection = 'column';
      if (ex.ex_start(i)) el.style.alignItems = 'flex-start';
      if (ex.ex_gap(i)) el.style.gap = ex.ex_gap(i) + 'px';
      if (ex.ex_padding(i)) el.style.padding = ex.ex_padding(i) + 'px';
    } else if (kind === text) {
      el.dataset.exactText = '';
      if (ex.ex_heading(i)) {
        el.dataset.fontshorthand = 'true';
        el.setAttribute('role', 'heading');
        el.setAttribute('aria-level', ex.ex_heading(i));
      }
    } else {
      if (kind === toggle) el.dataset.exactControl = '';
      else el.dataset.native = '';
      if (kind === button) {
        el.type = 'button';
        el.dataset.buttonStyle = ex.ex_explicit_style(i) ? read(ex.ex_button_style(i)) : 'bordered';
        el.style.display = 'grid';
        el.style.boxSizing = 'border-box';
        el.style.appearance = 'auto';
        const icon = read(ex.ex_icon(i));
        if (EXACT_ICONS && icon) {
          const image = new Image();
          image.alt = '';
          image.dataset.symbolSource = icon;
          image.dataset.symbolPath = EXACT_ICONS[icon];
          el.append(image);
        }
        content = document.createElement('span');
        content.style.display = 'block';
        content.dataset.exactText = '';
        const labelId = read(ex.ex_label_id(i));
        if (labelId) content.dataset.testid = labelId;
        if (!icon || read(ex.ex_text(i))) el.append(content);
        el.addEventListener('pointerdown', () => el.dataset.pressed = '');
        for (const event of ['pointerup', 'pointercancel', 'pointerleave', 'blur'])
          el.addEventListener(event, () => delete el.dataset.pressed);
      } else if (kind === toggle) {
        el.type = ex.ex_radio(i) ? 'radio' : 'checkbox';
        const name = read(ex.ex_name(i));
        if (name) el.name = name;
        if (ex.ex_switch(i)) el.setAttribute('switch', '');
      } else {
        if (tag === 'textarea') {
          el.style.whiteSpace = 'pre-wrap';
          el.style.overflowWrap = 'break-word';
        }
        if (ex.ex_width(i)) el.style.boxSizing = 'border-box';
        if (ex.ex_commit_only(i)) {
          el.addEventListener('change', () => edit(i, el.value));
        } else {
          el.addEventListener('input', e => { if (!e.isComposing) edit(i, el.value); });
          el.addEventListener('compositionend', () => edit(i, el.value));
        }
      }
      if (kind !== input) el.addEventListener(kind === toggle ? 'change' : 'click', () => {
        ex.ex_press(i);
        refresh();
      });
    }
    if (ex.ex_relative(i)) el.style.position = 'relative';
    if (ex.ex_absolute(i)) {
      el.style.position = 'absolute';
      el.style.inset = '0';
    }
    if (ex.ex_width(i)) el.style.width = ex.ex_width(i) + 'px';
    if (ex.ex_height(i)) {
      el.style.height = ex.ex_height(i) + 'px';
      if (kind === button || tag === 'select') el.dataset.exactSaid = 'height';
    }
    if (ex.ex_full_height(i)) el.style.height = '100%';
    if (ex.ex_min_zero(i) & 1) el.style.minWidth = '0';
    if (ex.ex_min_zero(i) & 2) el.style.minHeight = '0';
    if (ex.ex_font_size(i)) el.style.fontSize = ex.ex_font_size(i) + 'px';
    if (ex.ex_margin_top(i)) el.style.marginTop = ex.ex_margin_top(i) + 'px';
    if (ex.ex_full_width(i)) {
      el.style.width = '100%';
      el.style.boxSizing = 'border-box';
    }
    if (ex.ex_padding_top(i) !== ex.ex_padding(i)) el.style.paddingTop = ex.ex_padding_top(i) + 'px';
    const weight = ex.ex_flex(i);
    if (weight) el.style.flex = String(weight);
    const parent = ex.ex_parent(i);
    if (parent < 0) {
      if (!el.style.position) el.style.position = 'relative';
      if (kind === text) el.style.display = 'flow-root';
      if (EXACT_ROUTED) {
        el.style.isolation = 'isolate';
        el.setAttribute('navigationBack', read(ex.ex_nav_back(i)));
      }
    }
    const owner = parent < 0 ? app : items[parent].el;
    owner.append(EXACT_LIST && owner.hasAttribute('data-exact-list') ? listItem(el, owner) : el);
    items.push({ el, content, kind, role, display: el.style.display });
  }

  function refresh(returning = false) {
    let header;
    items.forEach(({ el, content, kind, role, display }, i) => {
      const visible = !!ex.ex_visible(i);
      if (EXACT_TABS && role === 'tabpanel') {
        el.inert = !visible;
        el.style.visibility = visible ? '' : 'hidden';
      } else {
        el.style.display = visible ? display : 'none';
      }
      if (EXACT_TABS && role === 'tab') {
        el.setAttribute('aria-controls', read(ex.ex_controls(i)));
        el.setAttribute('aria-selected', String(!!ex.ex_selected(i)));
      }
      if (EXACT_ROUTED) {
        // Inactive conditional branches do not count for :first-child.
        // Keep the mounted control and its events when the branch returns.
        if (role !== 'tabpanel') {
          const item = items[i];
          if (!visible && !item.anchor) {
            item.anchor = document.createComment('');
            el.replaceWith(item.anchor);
          } else if (visible && item.anchor) {
            item.anchor.replaceWith(el);
            item.anchor = null;
          }
        }
        if (visible && el.localName === 'header' && el.parentElement?.hasAttribute('navigationkey')) header = el;
        const key = read(ex.ex_nav_key(i));
        if (key) {
          el.setAttribute('navigationKey', key);
          el.dataset.exactVisit = key;
        } else {
          el.removeAttribute('navigationKey');
          delete el.dataset.exactVisit;
        }
      }
      const id = read(ex.ex_id(i));
      const domId = read(ex.ex_dom_id(i));
      if (domId) el.id = domId;
      else el.removeAttribute('id');
      if (id) el.dataset.testid = id;
      else delete el.dataset.testid;
      const label = read(ex.ex_label(i));
      if (label) el.setAttribute('aria-label', label);
      else el.removeAttribute('aria-label');
      if ('disabled' in el) el.disabled = !!ex.ex_disabled(i);
      if (ex.ex_pressed(i) >= 0) el.setAttribute('aria-pressed', String(!!ex.ex_pressed(i)));
      if (el.getAttribute('role') === 'radio') el.setAttribute('aria-checked', String(!!ex.ex_checked(i)));
      const value = read(ex.ex_text(i));
      if (kind === text || kind === button) {
        if (content.textContent !== value) content.textContent = value;
      } else if (kind === input) {
        if (el.value !== value) el.value = value;
        el.placeholder = read(ex.ex_placeholder(i));
      } else if (kind === toggle) {
        el.checked = !!ex.ex_checked(i);
        el.setAttribute('aria-checked', String(el.checked));
      }
    });
    if (EXACT_ROUTED) router(header, returning);
    if (EXACT_TABS) placeTabBar(app.firstElementChild, app.querySelector('[role="tablist"]'), wide.matches);
  }
  refresh();
  if (EXACT_ICONS) icons();
  if (EXACT_TABS) wide.addEventListener('change', () => {
    refresh();
    if (EXACT_ICONS) icons();
  });
}

function icons() {
  for (const image of app.querySelectorAll('img[data-symbol-path]')) {
    const style = getComputedStyle(image);
    const side = parseFloat(style.fontSize) * (parseFloat(style.getPropertyValue('--exact-symbol-scale')) || 1);
    const mask = symbolMask(image.dataset.symbolPath, false, false, '0 0 24 24', side, side, Number(style.fontWeight), false);
    image.src = symbolPlaceholder(side, side);
    image.style.setProperty('--exact-symbol-mask', mask);
    image.style.setProperty('--exact-symbol-fit', symbolFit(image, side, side, style.objectFit));
    image.style.setProperty('--exact-symbol-position', style.objectPosition);
  }
}

// The C runtime owns the route stack and resolves every URL. The browser
// tracks visits inside this application and supplies Back/Forward events.
function navigation(ex, read, write, refresh) {
  const locationOf = () => read(ex.ex_location());
  const base = new URL(document.baseURI);
  const online = /^https?:$/.test(base.protocol);
  let current = locationOf();
  let title = '';
  const initialTitle = document.title;
  const go = path => {
    const ptr = write(path);
    return ptr && ex.ex_go(ptr);
  };
  if (online) {
    const path = '/' + location.pathname.slice(base.pathname.length) + location.search + location.hash;
    if (path !== current && path !== '/index.html' && go(path)) current = locationOf();
    history.replaceState({ path: current }, '');
    addEventListener('popstate', event => {
      const target = event.state?.path;
      if (!target || target === current || !go(target)) return;
      current = locationOf();
      refresh();
    });
  }

  return (header, returning) => {
    const path = locationOf();
    if (current !== path) {
      if (online) {
        if (returning && history.state?.previous === path) {
          history.back();
        } else if (returning) {
          history.replaceState({ path }, '', new URL('.' + path, base));
        } else {
          history.pushState({ path, previous: current }, '', new URL('.' + path, base));
        }
      }
      current = path;
    }
    if (!EXACT_BACK || !header) return;
    const heading = header.querySelector('[role="heading"]');
    let button = header.shadowRoot?.querySelector('button[part="back"]');
    const pushed = !!ex.ex_can_back();
    if (pushed && !button) {
      const root = header.attachShadow({ mode: 'open' });
      root.innerHTML = EXACT_BACK;
      button = root.querySelector('button[part="back"]');
      button.lastChild.textContent = 'Back';
      button.setAttribute('aria-label', title ? 'Back to ' + title : 'Back');
      button.addEventListener('click', () => {
        if (ex.ex_back()) refresh(true);
      });
    }
    if (button) button.hidden = !pushed;
    header.toggleAttribute('data-exact-back-word', pushed);
    title = heading?.textContent.trim() || initialTitle;
    document.title = title;
  };
}
