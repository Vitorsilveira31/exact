import { symbolMask, symbolPlaceholder, symbolFit } from '../../host/web/symbol-geometry.js';
import { listItem } from '../../host/web/navigation/lists.js';
import { placeTabBar } from '../../host/web/navigation/tab-bar.js';

const app = document.getElementById('exact-root');
const presentation = EXACT_SCREENS && (await import('./screens.js')).presentation;
const video = EXACT_VIDEO && (await import('./media.js')).video;
const recordList = EXACT_RECORDS && (await import('./lists.js')).recordList;
const streams = EXACT_STREAMS && (await import('./streams.js')).streams;
const services = EXACT_SERVICES && (await import('./services.js')).services;
const maps = EXACT_MAPS && await import('../../packages/maps/web/index.js');
const overlay = EXACT_SURFACES && await import('./surfaces.js');
const transcript = EXACT_TRANSCRIPT && await import('./transcript.js');
const persistence = EXACT_LIVE && await import('./store.js');
const transitions = EXACT_SHARED && await import('./shared.js');
const graphics = EXACT_CANVAS && await import('./canvas.js');
const flow = EXACT_FLOW && await import('./flow.js');
try {
  const response = await fetch(EXACT_WASM_SRC);
  if (!response.ok) throw Error(response.statusText);
  const { instance } = await WebAssembly.instantiate(await response.arrayBuffer());
  await mount(instance.exports);
} catch (error) {
  app.textContent = String(error);
  throw error;
}

async function mount(ex) {
  const memory = new Uint8Array(ex.memory.buffer);
  const decoder = new TextDecoder();
  const encoder = new TextEncoder();
  const read = ptr => decoder.decode(memory.subarray(ptr, memory.indexOf(0, ptr)));
  const [column, row, text, button, input, toggle] = [0, 1, 2, 3, 4, 5];
  const items = [];
  ex.ex_init();
  const session = EXACT_LIVE && await persistence.open(ex, memory, read, write, refresh);
  if (EXACT_FACES) EXACT_FACES.forEach((descriptors, j) => {
    const ptr = ex.ex_face_data(j);
    const data = memory.subarray(ptr, ptr + ex.ex_face_size(j));
    document.fonts.add(new FontFace(read(ex.ex_face_name(j)), data, descriptors));
  });
  if (EXACT_REFLOW) await Promise.all(Array.from(document.fonts, face => face.load()));
  if (EXACT_VIEWPORT) viewport(ex, refresh);

  function write(value) {
    const bytes = encoder.encode(value);
    if (bytes.length >= (EXACT_TRANSCRIPT ? 4096 : 1024) || bytes.includes(0)) return 0;
    const dst = ex.ex_buffer();
    memory.set(bytes, dst);
    memory[dst + bytes.length] = 0;
    return dst;
  }
  function edit(i, value) {
    if (EXACT_VIDEO) ex.ex_set_time(performance.now());
    const dst = write(value);
    if (dst) ex.ex_input(i, dst);
    refresh();
  }

  const wide = EXACT_TABS && matchMedia('(min-width: 840px)');
  const router = EXACT_ROUTED && navigation(ex, read, write, refresh);
  const updateRequests = EXACT_SOURCES && sources(ex, read, refresh);
  const updateStreams = EXACT_STREAMS && streams(ex, memory, read, refresh);
  const updateServices = EXACT_SERVICES && services(ex, memory, read, refresh);
  const mapModule = EXACT_MAPS && maps.implementation({ config: JSON.parse(read(ex.ex_map_config())) });
  const layers = EXACT_SURFACES && overlay.surfaces(ex, read, write, refresh);
  const measured = EXACT_TRANSCRIPT && transcript.measure(ex, read, write, refresh);
  const locate = EXACT_GEO && geolocation(ex, write, refresh);
  const paint = EXACT_DESIGN && design(ex, read);
  const screens = EXACT_SCREENS && presentation(ex, items, refresh);
  const schedule = EXACT_TIMERS && timers(ex, refresh);
  const images = EXACT_IMAGES && new Map();
  const definitions = EXACT_SVG && new Map();
  const shared = EXACT_SHARED && transitions.shared(ex, read, items);
  const gallery = EXACT_CANVAS && await graphics.canvases(ex, memory, read);

  function picture(el, i) {
    const ptr = ex.ex_asset_data(i);
    if (!ptr) return;
    if (!images.has(ptr)) {
      const type = memory[ptr] === 71 ? 'image/gif' : memory[ptr] === 82 ? 'image/webp'
        : memory[ptr] === 255 ? 'image/jpeg' : 'image/png';
      const bytes = memory.subarray(ptr, ptr + ex.ex_asset_size(i));
      images.set(ptr, URL.createObjectURL(new Blob([bytes], { type })));
    }
    if (el.src !== images.get(ptr)) el.src = images.get(ptr);
  }

  // Match the browser elements and their appearance markers in
  // host/web/src/element.rs. Keep controls mounted during text edits.
  function create(i, ancestor, before = null, bind) {
    const kind = ex.ex_kind(i);
    const parent = ex.ex_parent(i);
    const owner = ancestor ? ancestor.el : app;
    const inline = EXACT_RICH && ancestor?.inline;
    const rich = EXACT_RICH && kind === button && ex.ex_rich_button(i);
    const tag = read(ex.ex_tag(i));
    const base = inline ? 'span' : ex.ex_heading(i) ? 'h' + ex.ex_heading(i)
      : ['div', 'div', 'div', 'button', 'input', 'input'][kind];
    const svg = EXACT_SVG && ex.ex_svg(i);
    const scope = svg && (ancestor?.scope || new Map());
    const meter = EXACT_SURFACES && tag === 'progress';
    const el = svg ? document.createElementNS('http://www.w3.org/2000/svg', tag)
      : EXACT_IMAGES && tag === 'image' ? new Image()
      : meter ? document.createElement('progress')
      : EXACT_SURFACES && tag === 'link' ? document.createElement('a')
      : document.createElement(!tag || ['list', 'search', 'range', 'progress', 'scroll', 'view', 'box'].includes(tag) ? base : tag);
    const role = read(ex.ex_role(i));
    if (role) el.setAttribute('role', role);
    let content = el;
    let player;
    if (tag === 'header') {
      el.dataset.exactBar = '';
    } else if (EXACT_IMAGES && tag === 'image') {
      el.decoding = 'async';
      if (!EXACT_SHARED && !EXACT_CANVAS) picture(el, i);
    } else if (EXACT_CANVAS && tag === 'canvas') {
      el.style.display = 'block';
    } else if (tag === 'box') {
      el.style.display = 'block';
    } else if (EXACT_VIDEO && tag === 'video') {
      player = video(ex, memory, read, write, refresh, el, i);
    } else if (EXACT_SCREENS && tag === 'dialog') {
      // The browser owns the dialog's display while it is in the top layer.
    } else if (tag === 'scroll') {
      el.dataset.scroll = 'true';
      if (EXACT_REFLOW) el.addEventListener('scroll', () => {
        if (ex.ex_scroll(i, el.scrollLeft, el.scrollTop)) refresh();
      }, { passive: true });
      if (parent < 0) el.style.display = 'flow-root';
      el.style.position = 'relative';
    } else if (svg || tag === 'view') {
      if (tag === 'svg') el.style.overflow = 'hidden';
      if (tag === 'view' && ex.ex_gap(i)) el.style.gap = ex.ex_gap(i) + 'px';
      if (svg) {
        const id = read(ex.ex_dom_id(i));
        if (id) {
          // Each instance of a component can define the same paint server.
          // Resolve local references first, then sprites from another SVG.
          el.id = 'exact-svg-' + i;
          el.dataset.exactId = id;
          scope.set(id, el.id);
          if (!definitions.has(id)) definitions.set(id, el.id);
        }
        if (tag === 'text' || tag === 'tspan') {
          content = document.createTextNode('');
          el.append(content);
        }
        if (ex.ex_pressable(i)) {
          el.dataset.exactOn = 'press';
          el.tabIndex = 0;
          el.addEventListener('keydown', e => {
            if (e.target !== el || (e.key !== 'Enter' && (e.key !== ' ' || role === 'link'))) return;
            e.preventDefault();
            el.dispatchEvent(new MouseEvent('click', { bubbles: true }));
          });
          el.addEventListener('click', e => {
            e.stopPropagation();
            if (ex.ex_press(i)) refresh();
          });
        }
      }
    } else if (EXACT_MAPS && tag === 'exact-map') {
      el.style.display = 'block';
      el.dataset.nativeviewmodulename = tag;
      el.dataset.exactOn = 'change moveend';
    } else if (EXACT_MODULES && tag === 'exact-swatch') {
      el.style.display = 'block';
      el.dataset.nativeviewmodulename = tag;
      el.dataset.nativeviewprops = '{}';
      el.dataset.exactOn = 'message';
      el.addEventListener('exact-native', event => {
        const detail = event.detail;
        if (detail?.kind !== 'message' || typeof detail.value !== 'string') return;
        const ptr = write(detail.value);
        if (ptr && ex.ex_message(i, ptr)) refresh();
      });
    } else if (EXACT_SURFACES && tag === 'link') {
      el.dataset.view = '';
      el.style.display = 'block';
      el.style.color = 'var(--exact-linktext, var(--exact-accent, AccentColor))';
    } else if (EXACT_SURFACES && tag === 'hr') {
      el.style.overflow = 'hidden';
      el.style.borderTop = 'var(--exact-hairline,1px) solid';
      el.style.color = 'var(--exact-separator, light-dark(#0000001f,#ffffff29))';
    } else if (meter) {
      // The browser renders a determinate progress bar.
    } else if (EXACT_PROGRESS && tag === 'progress') {
      el.dataset.exactProgress = '';
      el.setAttribute('role', 'progressbar');
      el.setAttribute('aria-busy', 'true');
      el.style.containerType = 'size';
      el.style.containIntrinsicSize = '20px 20px';
      el.style.display = 'grid';
      el.style.justifySelf = 'var(--exact-progress-aligned,var(--exact-progress-justify,start))';
      owner.style.setProperty('--exact-progress-justify', 'auto');
      owner.style.setProperty('--exact-progress-aligned', 'initial');
    } else if (tag === 'list') {
      el.dataset.exactList = '';
      if (ex.ex_list_rows(i)) {
        if (!EXACT_RECORDS || !ex.ex_list_end(i) || EXACT_SURFACES) el.dataset.listrows = 'true';
      }
      else {
        el.dataset.exactSaid = 'appearance';
        el.style.appearance = 'none';
      }
      el.dataset.scroll = 'true';
      el.setAttribute('role', 'list');
      el.style.position = 'relative';
    } else if (tag === 'select') {
      el.style.maxWidth = '100%';
      el.addEventListener('change', () => edit(i, el.value));
    } else if (tag === 'option') {
      // Its value is assigned when the select is attached.
    } else if (kind === column || kind === row) {
      el.style.display = 'flex';
      if (kind === column) el.style.flexDirection = 'column';
      if (ex.ex_start(i)) el.style.alignItems = 'flex-start';
      if (EXACT_SURFACES && ex.ex_pressable(i)) {
        const press = () => {
          bind?.();
          if (ex.ex_press(i)) refresh();
        };
        el.dataset.exactOn = 'press';
        el.addEventListener('click', press);
        el.addEventListener('keydown', event => {
          if (event.key === 'Enter' || event.key === ' ') { event.preventDefault(); press(); }
        });
      }
    } else if (kind === text) {
      el.dataset.exactText = '';
      if (inline) el.style.display = 'block';
      if (EXACT_FONTS && read(ex.ex_font(i))) {
        el.dataset.fontshorthand = 'true';
        el.dataset.exactFont = read(ex.ex_font(i));
      }
      if (EXACT_COLORS && read(ex.ex_color(i))) el.dataset.exactColor = read(ex.ex_color(i));
      if (EXACT_TABULAR && ex.ex_tabular(i)) el.style.fontVariantNumeric = 'tabular-nums';
      if (ex.ex_heading(i)) {
        el.dataset.fontshorthand = 'true';
        el.setAttribute('role', 'heading');
        el.setAttribute('aria-level', ex.ex_heading(i));
      }
    } else {
      if (kind === toggle) el.dataset.exactControl = '';
      else if (!rich) el.dataset.native = '';
      if (rich) {
        el.type = 'button';
        if (ex.ex_kind(i + 1) === text) {
          el.style.textAlign = 'center';
        } else {
          el.style.display = 'flex';
          el.style.textAlign = EXACT_SHARED && read(ex.ex_tag(i + 1)) === 'image' ? 'center' : 'start';
        }
        el.style.appearance = 'none';
        el.dataset.exactOn = 'press';
        content = null;
      } else if (kind === button) {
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
      } else if (kind === toggle) {
        el.type = ex.ex_radio(i) ? 'radio' : 'checkbox';
        const name = read(ex.ex_name(i));
        if (name) el.name = name;
        if (ex.ex_switch(i)) {
          el.setAttribute('switch', '');
          if (EXACT_CONTROLS) {
            delete el.dataset.exactControl;
            el.dataset.exactSwitch = '';
          }
        }
      } else {
        if (tag === 'search') el.type = 'search';
        if (tag === 'textarea') {
          el.style.whiteSpace = 'pre-wrap';
          el.style.overflowWrap = 'break-word';
        }
        if (ex.ex_width(i)) el.style.boxSizing = 'border-box';
        if (EXACT_VIDEO || EXACT_SURFACES || EXACT_TRANSCRIPT) el.addEventListener('keydown', event => {
          if (event.key !== 'Enter' || event.isComposing) return;
          if (EXACT_VIDEO) ex.ex_set_time(performance.now());
          if (ex.ex_submit(i)) { event.preventDefault(); refresh(); }
        });
        if (ex.ex_commit_only(i)) {
          el.addEventListener('change', () => edit(i, el.value));
        } else {
          el.addEventListener('input', e => { if (!e.isComposing) edit(i, el.value); });
          el.addEventListener('compositionend', () => edit(i, el.value));
        }
      }
      if (kind === button) {
        el.addEventListener('pointerdown', () => el.dataset.pressed = '');
        for (const event of ['pointerup', 'pointercancel', 'pointerleave', 'blur'])
          el.addEventListener(event, () => delete el.dataset.pressed);
      }
      if (kind !== input) el.addEventListener(kind === toggle ? 'change' : 'click', e => {
        if (EXACT_SCREENS && el.hasAttribute('command')) e.preventDefault();
        if (EXACT_VIDEO || EXACT_FLOW) ex.ex_set_time(performance.now());
        if (EXACT_TRANSCRIPT || EXACT_SHARED) bind?.();
        ex.ex_press(i);
        if (EXACT_SHARED) shared.transition(refresh);
        else refresh();
      });
    }
    if (ex.ex_relative(i)) el.style.position = 'relative';
    if (ex.ex_absolute(i)) {
      el.style.position = 'absolute';
      if (ex.ex_inset(i)) el.style.inset = '0';
    }
    if (EXACT_GESTURES && ex.ex_event_mask(i)) gestures(ex, write, refresh, el, i);
    if (EXACT_TRANSCRIPT && (ex.ex_event_mask(i) & 2048))
      transcript.swipe(el, () => {
        bind();
        if (ex.ex_event(i, 2048, write(''))) refresh();
      });
    if (ex.ex_width(i)) el.style.width = ex.ex_width(i) + 'px';
    if (ex.ex_gap(i)) el.style.gap = ex.ex_gap(i) + 'px';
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
      if (!EXACT_TYPE_TOUR && !EXACT_SHARED) el.style.boxSizing = 'border-box';
    }
    if (ex.ex_padding(i) || ex.ex_padding_x(i))
      el.style.padding = ex.ex_padding(i) + 'px ' + ex.ex_padding_x(i) + 'px';
    if (ex.ex_padding_top(i) !== ex.ex_padding(i)) el.style.paddingTop = ex.ex_padding_top(i) + 'px';
    const weight = ex.ex_flex(i);
    if (weight) el.style.flex = String(weight);
    if (parent < 0) {
      if (!el.style.position) el.style.position = 'relative';
      if (kind === text || (EXACT_SCREENS && tag === 'main')) el.style.display = 'flow-root';
      if (EXACT_ROUTED) {
        el.style.isolation = 'isolate';
        el.setAttribute('navigationBack', read(ex.ex_nav_back(i)));
      }
    }
    const branch = EXACT_LIST && owner.hasAttribute('data-exact-list') ? listItem(el, owner) : el;
    owner.insertBefore(branch, before);
    return { el, branch, content, kind, role, scope, player, inline: rich || inline, display: el.style.display };
  }

  let header;
  function update(item, i, ancestor) {
    const { el, branch, content, kind, role } = item;
    const visible = !!ex.ex_visible(i);
    // The seven Reflow scenes are compiled together. An animation tick
    // only needs to visit the visible scene and nodes changing visibility.
    if (EXACT_REFLOW && !visible && item.anchor) return;
    if (EXACT_DESIGN) paint(item, i, ancestor, definitions);
    if (EXACT_TABS && role === 'tabpanel') {
      el.inert = !visible;
      el.style.visibility = visible ? '' : 'hidden';
    } else {
      el.style.display = visible ? item.display : 'none';
    }
    if ((EXACT_TABS || EXACT_SHARED) && role === 'tab') {
      if (EXACT_TABS) el.setAttribute('aria-controls', read(ex.ex_controls(i)));
      el.setAttribute('aria-selected', String(!!ex.ex_selected(i)));
    }
    // Inactive branches and list wrappers do not count for :first-child
    // or :last-child. Preserve the controls and listeners across updates.
    if (((EXACT_ROUTED || EXACT_SOURCES || EXACT_SERVICES || EXACT_FLOW || EXACT_TRANSCRIPT) && role !== 'tabpanel' && el.localName !== 'dialog') || (EXACT_LIST && branch !== el)) {
      if (!visible && !item.anchor) {
        item.anchor = document.createComment('');
        branch.replaceWith(item.anchor);
      } else if (visible && item.anchor) {
        item.anchor.replaceWith(branch);
        item.anchor = null;
      }
    }
    if (EXACT_ROUTED) {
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
    if (!item.scope) {
      if (domId) el.id = domId;
      else el.removeAttribute('id');
    }
    if (id) el.dataset.testid = id;
    else delete el.dataset.testid;
    const label = read(ex.ex_label(i));
    if (EXACT_IMAGES && el.localName === 'img') el.alt = label;
    if (EXACT_SHARED && visible && el.localName === 'img') picture(el, i);
    if (label) el.setAttribute('aria-label', label);
    else el.removeAttribute('aria-label');
    if ('disabled' in el) el.disabled = !!ex.ex_disabled(i);
    if (ex.ex_pressed(i) >= 0) el.setAttribute('aria-pressed', String(!!ex.ex_pressed(i)));
    if (el.getAttribute('role') === 'radio') el.setAttribute('aria-checked', String(!!ex.ex_checked(i)));
    const value = read(ex.ex_text(i));
    if (EXACT_CANVAS && el.localName === 'img' && visible) gallery.preview(el, value);
    if (EXACT_VIDEO && item.player && !item.retired) {
      if (EXACT_SHARED && !visible) {
        item.player.dispose();
        item.retired = true;
      } else item.player.update();
    }
    if (EXACT_MAPS && el.localName === 'exact-map') {
      // Keep the original component alive so a selection or price change
      // preserves the user's pan, zoom and keyboard focus.
      const props = item.mapProps;
      el.dataset.nativeviewprops = JSON.stringify(props);
      if (item.map) item.map.setProps(props);
      else {
        const send = (event, value) => {
          const ptr = write(value);
          if (ptr && ex.ex_event(i, event, ptr)) refresh();
        };
        item.map = new maps.roster['exact-map'].view({
          implementation: mapModule, element: el, props, view: i,
          events: {
            load() {},
            change: id => send(64, id),
            emit(name, camera) {
              if (name === 'moveend') send(128, JSON.stringify(camera));
            },
          },
        });
      }
    }
    if (EXACT_FLOW && item.flow) item.flow.text = value;
    else if (kind === text || kind === button || (EXACT_SVG && content?.nodeType === Node.TEXT_NODE)) {
      if (content && content.textContent !== value) content.textContent = value;
    } else if (kind === input) {
      if (el.value !== value && el.type !== 'range') el.value = value;
      el.placeholder = read(ex.ex_placeholder(i));
    } else if (kind === toggle) {
      el.checked = !!ex.ex_checked(i);
      el.setAttribute('aria-checked', String(el.checked));
    }
    // Options on a new route are inserted after their select is updated.
    if (el.localName === 'option' && visible) {
      el.value = read(ex.ex_option(i));
      el.selected = el.value === read(ex.ex_text(ex.ex_parent(i)));
    }
  }

  for (let i = 0; i < ex.ex_count(); ++i) {
    items[i] = create(i, items[ex.ex_parent(i)]);
    if (EXACT_RECORDS && ex.ex_list_end(i)) i = ex.ex_list_end(i) - 1;
  }
  const layout = EXACT_FLOW && flow.textflow(ex, read, items);
  if (EXACT_SURFACES) layers.prepare(items);
  function refresh(returning = false) {
    header = null;
    if (EXACT_SHARED) shared.park();
    items.forEach((item, i) => {
      if (EXACT_SHARED && item.retired && ex.ex_visible(i)) {
        const anchor = item.anchor;
        item = items[i] = create(i, items[ex.ex_parent(i)], anchor);
        anchor.remove();
      }
      update(item, i, items[ex.ex_parent(i)]);
      if (EXACT_RECORDS && ex.ex_list_end(i)) {
        if (ex.ex_visible(i)) {
          item.records ??= recordList(ex, create, update, item, i, measured);
          item.records.update();
        } else if (item.records) {
          item.records.dispose();
          item.records = null;
        }
      }
    });
    if (EXACT_FLOW) layout();
    if (EXACT_ROUTED) router(header, returning);
    if (EXACT_SCREENS) screens();
    if (EXACT_ROUTED && EXACT_ICONS && app.querySelector('img[data-symbol-path]:not([src])')) icons();
    if (EXACT_SURFACES) layers.effects();
    if (EXACT_LIVE) session(items);
    if (EXACT_SHARED) shared.settle();
    if (EXACT_CANVAS && gallery.render(items)) return refresh();
    if (EXACT_TABS) placeTabBar(app.firstElementChild, app.querySelector('[role="tablist"]'), wide.matches);
    if (EXACT_SOURCES) updateRequests();
    if (EXACT_STREAMS) updateStreams();
    if (EXACT_SERVICES) updateServices();
    if (EXACT_GEO) locate();
    if (EXACT_TIMERS) schedule();
    if (EXACT_VIDEO) {
      items[ex.ex_take_focus_target()]?.el.focus();
      items[ex.ex_take_fullscreen()]?.player?.fullscreen();
    }
    if (ex.ex_take_focus()) window.focus();
  }
  refresh();
  if (EXACT_WINDOWED && !EXACT_RECORDS) windowLists();
  if (EXACT_ICONS) icons();
  if (EXACT_TABS) wide.addEventListener('change', () => {
    refresh();
    if (EXACT_ICONS) icons();
  });
}

function viewport(ex, refresh) {
  const reduced = matchMedia('(prefers-reduced-motion: reduce)');
  const fine = matchMedia('(pointer: fine)');
  const coarse = matchMedia('(pointer: coarse)');
  const measure = () => ex.ex_viewport(innerWidth, innerHeight, +reduced.matches,
    fine.matches ? 0 : coarse.matches ? 1 : 2);
  const update = () => { if (measure()) refresh(); };
  measure();
  for (const media of [reduced, fine, coarse]) media.addEventListener('change', update);
  window.addEventListener('resize', update);
}

function gestures(ex, write, refresh, el, i) {
  const mask = ex.ex_event_mask(i);
  if (EXACT_FLOW && (mask & 32)) flow.pan(el, (dx, dy) => {
    if (ex.ex_pointer(i, 32, dx, dy)) refresh();
  });
  if (mask & 16) el.addEventListener('keydown', event => {
    const ptr = write(event.key);
    if (ptr && ex.ex_key(i, ptr, +event.shiftKey)) {
      if (/^(Arrow|Home$|End$| $)/.test(event.key)) event.preventDefault();
      refresh();
    }
  });
  for (const [name, bit] of [['down', 1], ['move', 2], ['up', 4], ['cancel', 8]]) {
    if (!(mask & bit)) continue;
    el.addEventListener('pointer' + name, e => {
      if (!e.isPrimary || (bit === 1 && e.button !== 0)) return;
      if (bit === 1) el.setPointerCapture(e.pointerId);
      // Offset from this control's padding box, including events on its children.
      const bounds = el.getBoundingClientRect();
      if (ex.ex_pointer(i, bit, e.clientX - bounds.left - el.clientLeft,
        e.clientY - bounds.top - el.clientTop)) refresh();
    });
  }
}

// Start after the browser has a frame to paint the initial CSS state.
function timers(ex, refresh) {
  const pending = new Map();
  let initial = true;
  return () => {
    for (let i = 0; i < ex.ex_timer_count(); ++i) {
      const delay = ex.ex_timer_delay(i);
      const previous = pending.get(i);
      if (previous?.delay === delay) continue;
      if (previous) {
        cancelAnimationFrame(previous.frame);
        clearTimeout(previous.timer);
        pending.delete(i);
      }
      if (delay <= 0) continue;
      const task = { delay };
      pending.set(i, task);
      const start = () => {
        task.timer = setTimeout(() => {
          pending.delete(i);
          if (EXACT_VIDEO || EXACT_FLOW) ex.ex_set_time(performance.now());
          if (ex.ex_timer_fire(i)) refresh();
        }, delay);
      };
      if (initial) task.frame = requestAnimationFrame(start);
      else start();
    }
    initial = false;
  };
}

// Keep the fixed-height slots in flow for a stable scroll range. Only the
// rows within one extra viewport participate in layout and animation.
function windowLists() {
  for (const list of app.querySelectorAll('[data-virtualized="true"]')) {
    list.style.overflowAnchor = 'none';
    const rows = [...list.children];
    const cells = new Map();
    const observer = new IntersectionObserver(entries => {
      for (const { target, isIntersecting } of entries) {
        const cell = cells.get(target);
        if (!isIntersecting) cell.remove();
        else if (!cell.parentElement) target.append(cell);
      }
    }, { root: list, rootMargin: '100% 0px' });
    rows.forEach((row, i) => {
      delete row.dataset.exactListItem;
      row.dataset.listitemkey = String(i);
      row.setAttribute('aria-posinset', i + 1);
      row.setAttribute('aria-setsize', rows.length);
      Object.assign(row.style, {
        display: 'flex', flexDirection: 'column', flexShrink: '0', minWidth: '0', width: '100%',
        boxSizing: 'border-box', height: Number(list.dataset.estimateditemheight) + 'px',
      });
      cells.set(row, row.firstElementChild);
      observer.observe(row);
    });
  }
}

// Resolve both schemes in C at each mode boundary. The browser chooses the
// current scheme and keeps gradients, SVG paint and transitions in CSS.
function design(ex, read) {
  const defaults = EXACT_COLOR_DEFAULTS;
  const tokens = new Map();
  for (let j = 0; j < ex.ex_token_count(); ++j) {
    const name = read(ex.ex_token_name(j));
    tokens.set(name, name === 'AccentColor' ? '--exact-accent' : '--x-' + name.replaceAll('.', '-'));
  }
  function css(value, scope, definitions) {
    if (EXACT_CONTROLS || EXACT_SHARED) {
      if (value === 'LinkText') return 'var(--exact-linktext, var(--exact-accent, AccentColor))';
      if (value === 'AccentColorText') return 'var(--exact-accent-text, AccentColorText)';
      if (value === 'AccentColor') return 'var(--exact-accent, AccentColor)';
      if (Object.hasOwn(defaults, value)) return 'var(-' + value + ',' + defaults[value] + ')';
    }
    // Textflow's polygons contain only local path commands and coordinates.
    if (EXACT_FLOW && /^path\('[MLZ .0-9+-]+'\)$/.test(value)) return value;
    // These paint expressions take local values only. A dynamic value
    // must not turn into an implicit network load through a CSS URL.
    const local = /url\(#([\w.-]+)\)/g;
    if (/[\\'"]|\/\*|(?:url|src|image-set|image)\s*\(/i.test(scope ? value.replace(local, '') : value)) return '';
    if (scope) value = value.replace(local, (_, name) =>
      'url(#' + (scope.get(name) || definitions.get(name) || name) + ')');
    return value.replace(/[a-zA-Z_-][\w.-]*/g, key =>
      tokens.has(key) ? 'var(' + tokens.get(key) + ')' : key.startsWith('-exact-') ? 'var(-' + key + ')' : key);
  }
  function palette(style, i) {
    let j = 0;
    for (const name of tokens.values()) {
      const light = css(read(ex.ex_token_value(i, j, 0)));
      const dark = css(read(ex.ex_token_value(i, j, 1)));
      style.setProperty(name, light === dark ? light : 'light-dark(' + light + ',' + dark + ')');
      ++j;
    }
    if (tokens.has('AccentColor')) {
      style.setProperty('--exact-accent-design', 'var(--exact-accent)');
      style.setProperty('--exact-accent-said', 'var(--exact-accent-design)');
    }
  }
  return (item, i, parent, definitions) => {
    const { el, scope } = item;
    const root = document.documentElement.style;
    let boundary = !parent;
    let continuous = false;
    for (let j = 0; j < ex.ex_style_count(i); ++j) {
      const key = read(ex.ex_style_key(i, j));
      const raw = read(ex.ex_style_value(i, j));
      const value = key === 'color-scheme' && raw === 'system' ? 'light dark' : raw;
      if (key === '-exact-mode') {
        boundary = true;
        el.dataset.xPin = value;
      } else if (EXACT_SCREENS && (key === 'orientationlock' || key === 'wakelock'))
        el.setAttribute('data-exact-' + key, value);
      else if (EXACT_SCREENS && ['navigationPresentation', 'command', 'commandfor'].includes(key))
        el.setAttribute(key, value);
      else if (key === 'hatch') el.dataset.hatch = value;
      else if (EXACT_SHARED && transitions.property(item, key, value)) continue;
      else if (EXACT_CANVAS && el.localName === 'canvas' &&
        ['surface', 'step', 'bitmap-width', 'bitmap-height'].includes(key)) item[key] = value;
      else if (EXACT_TRANSCRIPT && key === 'scrollFollowEnd') item.follow = value === 'true';
      else if (EXACT_TRANSCRIPT && key === 'scroll-start') item.atEnd = value === 'end';
      else if (EXACT_TRANSCRIPT && key === 'retainFocus') {
        el.onmousedown = value === 'true' ? event => event.preventDefault() : null;
      }
      else if (EXACT_CONTROLS && ['type', 'autocomplete', 'maxlength', 'enterkeyhint', 'rows', 'min', 'max', 'step', 'value'].includes(key)) {
        el.setAttribute(key, value);
        if (key === 'type' && value === 'range') {
          delete el.dataset.native;
          el.dataset.exactControl = '';
          el.setAttribute('role', 'slider');
        } else if (key === 'type' && ['date', 'time', 'datetime-local'].includes(value)) {
          delete el.dataset.native;
          el.dataset.exactField = '';
        }
      }
      else if (EXACT_SURFACES && overlay.property(item, key, value)) continue;
      else if (EXACT_MAPS && el.localName === 'exact-map' &&
          ['latitude', 'longitude', 'zoomLevel', 'markers', 'selected'].includes(key))
        (item.mapProps ??= {})[key] = value;
      else if (EXACT_RECORDS && (key === 'scrollLeft' || key === 'scrollTop')) item.scroll = Number(value);
      else if (EXACT_RECORDS && ['estimated-item-width', 'estimated-item-height'].includes(key))
        el.setAttribute('data-exact-' + key, value);
      else if (EXACT_VIDEO && item.player && Object.hasOwn(el.exactMedia.props, key))
        el.exactMedia.props[key] = value;
      else if (key === 'interactive-widget') {
        const meta = document.querySelector('meta[name="viewport"]');
        if (meta && !meta.content.includes('interactive-widget=')) meta.content += ', interactive-widget=' + value;
      }
      else if (key === 'viewport-fit') {
        const meta = document.querySelector('meta[name="viewport"]');
        if (meta && !meta.content.includes('viewport-fit=')) meta.content += ', viewport-fit=' + value;
      }
      else if (key === 'tabindex' || key.startsWith('aria-')) el.setAttribute(key, value);
      else if (key === 'font-variation-settings') el.style.fontVariationSettings = value;
      else if (key === 'line-clamp') {
        item.display = '-webkit-box';
        el.style.webkitLineClamp = value;
        el.style.webkitBoxOrient = 'vertical';
        el.style.overflow = 'hidden';
      }
      else if (key === 'corner-shape' && value === '-exact-continuous') continuous = true;
      else if (EXACT_WINDOWED && key === 'virtualized') el.dataset.virtualized = value;
      else if (EXACT_WINDOWED && key === 'estimated-item-height') el.dataset.estimateditemheight = value;
      else if (scope && key === 'href') {
        const name = value.slice(1);
        if (/^#[\w.-]+$/.test(value)) el.setAttribute(key, '#' + (scope.get(name) || definitions.get(name) || name));
      } else if (scope && key === 'display') item.display = value;
      else if (scope && key === 'rotate') el.style.rotate = /^-?[\d.]+$/.test(value) ? value + 'deg' : value;
      else if (scope && svgAttribute(el.localName, key, value)) el.setAttribute(key, value);
      else {
        if (key === 'opacity') el.dataset.exactOpacity = '';
        if (key === 'filter') el.style.isolation = 'isolate';
        if (key === 'appearance') {
          el.dataset.exactSaid = key;
          if (value === 'none') delete el.dataset.native;
        }
        if (key === 'justify-content' && read(ex.ex_tag(i)) === 'box') item.display = 'flex';
        if (key === 'align-items' && el.hasAttribute('data-exact-text')) item.display = 'flex';
        if (key === 'flex-direction' && (read(ex.ex_tag(i)) === 'view' || el.localName === 'button'))
          item.display = 'flex';
        if (EXACT_RECORDS && key === 'overflow-x' && value === 'scroll' && ex.ex_list_end(i))
          item.display = 'flex';
        if (key === 'background-color' && el.localName === 'button') {
          el.dataset.exactSaid = key;
          // An authored fill also opts a plain text button out of native
          // chrome, just like a button with styled children.
          if (el.hasAttribute('data-native') && !ex.ex_explicit_style(i)) {
            delete el.dataset.native;
            delete el.dataset.buttonStyle;
            item.display = 'block';
            el.style.appearance = 'none';
            el.style.textAlign = 'center';
          }
        }
        if (key === 'color-scheme') boundary = true;
        if (!parent && key === 'color-scheme') root.colorScheme = value ||
          (ex.ex_dark(i, +matchMedia('(prefers-color-scheme: dark)').matches) ? 'dark' : 'light');
        if (key === 'accent-color') {
          const style = parent ? el.style : root;
          if (EXACT_SURFACES) {
            const accent = css(value);
            style.setProperty('accent-color', accent);
            style.setProperty('--exact-accent', value === 'auto' ? 'AccentColor' : value === 'AccentColor' ? '' : accent);
            style.setProperty('--exact-accent-said', value === 'auto' ? 'var(--exact-accent-design)' : '');
            continue;
          } else {
            style.setProperty('--exact-accent', css(value));
            style.setProperty('--exact-accent-said', css(value));
          }
        }
        if (!parent && key === 'background-color') root.setProperty('--exact-root-background', css(value));
        el.style.setProperty(key, value === 'AccentColor' ? 'var(--exact-accent, AccentColor)' : css(value, scope, definitions));
      }
    }
    if (continuous) {
      el.style.cornerShape = 'superellipse(1.6)';
      el.style.borderRadius = 'calc(' + el.style.borderRadius + ' * 1.52)';
    }
    if (boundary) palette(parent ? el.style : root, i);
    // A child inherits the computed color. Reapply the token when its
    // scheme or pin changes so that it resolves against the local palette.
    const color = read(ex.ex_color(i));
    item.color = color || parent?.color;
    if (color || (boundary && item.color)) el.style.color = css(item.color);
  };
}

// Coordinates, filter parameters and the SVG transform grammar are XML
// attributes. Paint, CSS transforms and animation use the style declaration.
function svgAttribute(tag, key, value) {
  if (key === 'transform') return !/(?:deg|rad|turn|px|%)/.test(value);
  if (key === 'scale') return tag === 'feDisplacementMap';
  return ['viewBox', 'preserveAspectRatio', 'x', 'y', 'x1', 'x2', 'y1', 'y2', 'z',
    'width', 'height', 'cx', 'cy', 'r', 'rx', 'ry', 'fx', 'fy', 'fr', 'd', 'dx',
    'dy', 'points', 'pathLength', 'offset', 'spreadMethod', 'gradientTransform',
    'gradientUnits', 'clipPathUnits', 'maskContentUnits', 'maskUnits', 'patternUnits',
    'patternTransform', 'markerWidth', 'markerHeight', 'markerUnits', 'refX', 'refY',
    'orient', 'type', 'values', 'stdDeviation', 'operator', 'in', 'in2', 'result',
    'mode', 'order', 'kernelMatrix', 'tableValues', 'radius', 'baseFrequency', 'seed',
    'diffuseConstant', 'surfaceScale', 'specularConstant', 'specularExponent',
    'azimuth', 'elevation', 'amplitude', 'exponent', 'intercept', 'slope', 'k2',
    'k3', 'xChannelSelector', 'yChannelSelector', 'numOctaves'].includes(key);
}

// Mirror packages/geolocation/web: checking permission must never prompt.
// Only a new token from the program starts a position request.
function geolocation(ex, write, refresh) {
  const geo = navigator.geolocation;
  let permission, generation = 0, requested = 0;
  async function status() {
    const next = ++generation;
    let state = 0;
    if (geo && navigator.permissions) {
      try {
        const result = await navigator.permissions.query({ name: 'geolocation' });
        if (next !== generation) return;
        if (permission) permission.onchange = null;
        permission = result;
        permission.onchange = status;
        state = { prompt: 1, granted: 2, denied: 3 }[result.state] || 0;
      } catch { /* Permissions API not available for geolocation. */ }
    }
    if (next === generation && ex.ex_geo_status(+!!geo, state, 0)) refresh();
  }
  window.addEventListener('focus', status);
  document.addEventListener('visibilitychange', status);
  queueMicrotask(status);
  return () => {
    const token = ex.ex_geo_token();
    if (token <= 0 || token === requested) return;
    requested = token;
    const failure = error => {
      const code = error?.code === 1 ? 'PERMISSION_DENIED' : error?.code === 3 ? 'TIMEOUT' : 'POSITION_UNAVAILABLE';
      if (ex.ex_geo_reply(token, 0, 0, write(code))) refresh();
    };
    try {
      geo.getCurrentPosition(({ coords }) => {
        if (ex.ex_geo_reply(token, coords.latitude, coords.longitude, 0)) refresh();
      }, failure, { maximumAge: 600000 });
    } catch (error) {
      failure(error);
    }
  };
}

// The C program expands the declared URLs and owns the resource state and
// JSON decoding. Only copy a complete, current reply into the shared buffer.
function sources(ex, read, refresh) {
  const pending = new Map();
  let frame;
  async function run(i, request) {
    const { token, controller } = request;
    let bytes, timeout, length = 0, status = 0;
    try {
      const url = new URL(read(ex.ex_request_url(i)));
      const method = read(ex.ex_request_method(i));
      // The original Completion Storm has separate loopback listeners so
      // the browser's data connection limit can't starve the release button.
      const local = (url.origin === 'http://127.0.0.1:4319' && method === 'GET' && url.pathname === '/api/hold') ||
        (url.origin === 'http://127.0.0.1:4320' && (
          (method === 'GET' && url.pathname === '/api/stats') ||
          (method === 'POST' && ['/api/open', '/api/release'].includes(url.pathname))));
      if (url.username || url.password || !local && (url.protocol !== 'https:' || method !== 'GET'))
        throw Error('Invalid source URL');
      bytes = new Uint8Array(local ? 4096 : 65535);
      // Held reads expire on the server after 30s.
      timeout = setTimeout(() => controller.abort(), local ? 35000 : 15000);
      const headers = { Accept: 'application/json' };
      if (local) headers['Cache-Control'] = 'no-store';
      const response = await fetch(url, {
        method, headers, signal: controller.signal, redirect: 'error', credentials: 'omit',
        cache: 'no-store', referrerPolicy: 'no-referrer',
      });
      if (!response.body) throw Error('Source unavailable');
      const reader = response.body.getReader();
      for (;;) {
        const { done, value } = await reader.read();
        if (done) break;
        if (value.byteLength > bytes.length - length) throw Error('Source reply too large');
        bytes.set(value, length);
        length += value.byteLength;
      }
      status = response.status;
    } catch {
      length = 0;
    } finally {
      clearTimeout(timeout);
      controller.abort();
    }
    if (pending.get(i) !== request) return;
    pending.delete(i);
    const ptr = length ? ex.ex_response_buffer() : 0;
    if (length) {
      const buffer = new Uint8Array(ex.memory.buffer, ptr, length + 1);
      buffer.set(bytes.subarray(0, length));
      buffer[length] = 0;
    }
    // Record each completion immediately, but repaint a burst just once.
    if (ex.ex_respond_status(i, token, status, ptr, length) && !frame)
      frame = requestAnimationFrame(() => { frame = 0; refresh(); });
  }
  return () => {
    for (let i = 0; i < ex.ex_request_count(); ++i) {
      const token = ex.ex_request_token(i);
      const previous = pending.get(i);
      if (previous?.token === token) continue;
      previous?.controller.abort();
      pending.delete(i);
      if (token <= 0) continue;
      const request = { token, controller: new AbortController() };
      pending.set(i, request);
      run(i, request);
    }
  };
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
    const pushed = !!ex.ex_can_back() && (!EXACT_SCREENS || (ex.ex_modal() < 0 && ex.ex_dialog() < 0));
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
