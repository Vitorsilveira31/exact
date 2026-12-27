import { symbolMask, symbolPlaceholder, symbolFit } from '../../host/web/symbol-geometry.js';
import { listItem } from '../../host/web/navigation/lists.js';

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

  function edit(i, value) {
    const dst = ex.ex_buffer();
    const bytes = encoder.encode(value);
    if (bytes.length < 1024 && !bytes.includes(0)) {
      memory.set(bytes, dst);
      memory[dst + bytes.length] = 0;
      ex.ex_input(i, dst);
    }
    refresh();
  }

  // Match the browser elements and their appearance markers in
  // host/web/src/element.rs. Keep controls mounted during text edits.
  for (let i = 0; i < ex.ex_count(); ++i) {
    const kind = ex.ex_kind(i);
    const tag = read(ex.ex_tag(i));
    const base = ['div', 'div', 'div', 'button', 'input', 'input'][kind];
    const el = document.createElement(tag && tag !== 'list' ? tag : base);
    const role = read(ex.ex_role(i));
    if (role) el.setAttribute('role', role);
    let content = el;
    if (tag === 'list') {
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
      el.style.position = 'relative';
      if (kind === text) el.style.display = 'flow-root';
    }
    const owner = parent < 0 ? app : items[parent].el;
    owner.append(EXACT_LIST && owner.hasAttribute('data-exact-list') ? listItem(el, owner) : el);
    items.push({ el, content, kind, display: el.style.display });
  }

  function refresh() {
    items.forEach(({ el, content, kind, display }, i) => {
      el.style.display = ex.ex_visible(i) ? display : 'none';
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
  }
  refresh();
  if (EXACT_ICONS) {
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
}
