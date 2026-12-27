const app = document.getElementById('exact-root');
try {
  const response = await fetch('./app.wasm');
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
    const el = document.createElement(['div', 'div', 'div', 'button', 'input', 'input'][kind]);
    let content = el;
    if (kind === column || kind === row) {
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
      el.dataset.native = '';
      if (kind === button) {
        el.type = 'button';
        el.dataset.buttonStyle = read(ex.ex_button_style(i));
        content = document.createElement('div');
        content.dataset.exactText = '';
        const labelId = read(ex.ex_label_id(i));
        if (labelId) content.dataset.testid = labelId;
        el.append(content);
        el.addEventListener('pointerdown', () => el.dataset.pressed = '');
        for (const event of ['pointerup', 'pointercancel', 'pointerleave', 'blur'])
          el.addEventListener(event, () => delete el.dataset.pressed);
      } else if (kind === toggle) {
        el.type = 'checkbox';
        if (ex.ex_switch(i)) el.setAttribute('switch', '');
      } else {
        if (ex.ex_width(i)) {
          el.style.width = ex.ex_width(i) + 'px';
          el.style.boxSizing = 'border-box';
        }
        el.addEventListener('input', e => { if (!e.isComposing) edit(i, el.value); });
        el.addEventListener('compositionend', () => edit(i, el.value));
      }
      if (kind !== input) el.addEventListener(kind === toggle ? 'change' : 'click', () => {
        ex.ex_press(i);
        refresh();
      });
    }
    const weight = ex.ex_flex(i);
    if (weight) el.style.flex = String(weight);
    const parent = ex.ex_parent(i);
    (parent < 0 ? app : items[parent].el).append(el);
    items.push({ el, content, kind, display: el.style.display });
  }

  function refresh() {
    items.forEach(({ el, content, kind, display }, i) => {
      el.style.display = ex.ex_visible(i) ? display : 'none';
      const id = read(ex.ex_id(i));
      if (id) el.dataset.testid = id;
      else delete el.dataset.testid;
      const label = read(ex.ex_label(i));
      if (label) el.setAttribute('aria-label', label);
      else el.removeAttribute('aria-label');
      if ('disabled' in el) el.disabled = !!ex.ex_disabled(i);
      const value = read(ex.ex_text(i));
      if (kind === text || kind === button) {
        if (content.textContent !== value) content.textContent = value;
      } else if (kind === input) {
        if (el.value !== value) el.value = value;
        el.placeholder = read(ex.ex_placeholder(i));
      } else if (kind === toggle) {
        el.checked = !!ex.ex_checked(i);
      }
    });
  }
  refresh();
}
