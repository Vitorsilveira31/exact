// Use Exact's own browser reset, palette, control styles and CSS selector.
// Keep rules for every compiled node, including conditionally hidden ones.
import { readFileSync } from 'node:fs';
import { withLook, schemeHead } from '../../host/web/look.mjs';
import { analyze, select, tokens } from '../../host/web-js/page-style.mjs';

const shell = withLook(readFileSync('../host/web/index.html', 'utf8'));
const base = shell.match(/<style>([\s\S]*?)<\/style>/)[1]
  .replace(/\/\*[\s\S]*?\*\//g, '').replace(/\s*\n\s*/g, '').replace(/\s*([{};,>])\s*/g, '$1').replace(/:\s+/g, ':').replace(/;}/g, '}');
const inline = process.argv.includes('--inline');
const wasm = readFileSync('build/web/app.wasm');
const header = readFileSync('build/app.h', 'utf8');
const live = /^#define EX_LIVE_LIST 1$/m.test(header);
const tour = /^#define EX_TYPE_TOUR 1$/m.test(header);
const shared = /^#define EX_SHARED 1$/m.test(header);
const transcript = live || /^#define EX_HISTORY 1$/m.test(header);
const { instance: { exports: ex } } = await WebAssembly.instantiate(wasm);
ex.ex_init();
const nodes = Array.from({ length: ex.ex_count() }, (_, i) => i);
const kinds = new Set(nodes.map(i => ex.ex_kind(i)));
const memory = new Uint8Array(ex.memory.buffer);
// Match the CSS face descriptors to the embedded OpenType axes. Without
// these ranges Chromium treats a variable face as a single regular weight.
function descriptors(index) {
  const view = new DataView(memory.buffer, ex.ex_face_data(index), ex.ex_face_size(index));
  const result = { display: 'optional' };
  if (ex.ex_face_weight(index)) result.weight = String(ex.ex_face_weight(index));
  if (ex.ex_face_italic(index)) result.style = 'italic';
  for (let i = 0; i < view.getUint16(4); ++i) {
    const entry = 12 + i * 16;
    if (view.getUint32(entry) !== 0x66766172) continue; // fvar
    const start = view.getUint32(entry + 8);
    const size = view.getUint16(start + 10);
    for (let j = 0; j < view.getUint16(start + 8); ++j) {
      const axis = start + view.getUint16(start + 4) + j * size;
      const lo = view.getInt32(axis + 4) / 65536;
      const hi = view.getInt32(axis + 12) / 65536;
      if (view.getUint32(axis) === 0x77676874) result.weight = lo + ' ' + hi; // wght
      if (view.getUint32(axis) === 0x77647468) result.stretch = lo + '% ' + hi + '%'; // wdth
    }
    break;
  }
  return result;
}
const faces = Array.from({ length: ex.ex_face_count() }, (_, j) => descriptors(j));
const decoder = new TextDecoder();
const read = ptr => decoder.decode(memory.subarray(ptr, memory.indexOf(0, ptr)));
const names = new Set(nodes.map(i => read(ex.ex_icon(i))).filter(Boolean));
const tags = new Set(nodes.map(i => read(ex.ex_tag(i))).filter(Boolean));
const routed = !!read(ex.ex_location());
const tabs = nodes.some(i => read(ex.ex_role(i)) === 'tabpanel');
const { symbols: roles, metrics, textStyles, textStyleBodies, colors } =
  JSON.parse(readFileSync('../kernel/tables/schema.json', 'utf8'));
const fonts = new Set(nodes.map(i => read(ex.ex_font(i))).filter(Boolean));
const ink = nodes.map(i => read(ex.ex_color(i))).filter(Boolean);
const labels = new Set(ink.filter(name => name.startsWith('-exact-')));
const design = ex.ex_token_count() > 0 || nodes.some(i => ex.ex_style_count(i)) ||
  ink.some(name => !labels.has(name));
const screens = tags.has('dialog') || nodes.some(i => {
  for (let j = 0; j < ex.ex_style_count(i); ++j)
    if (['navigationPresentation', 'orientationlock', 'wakelock'].includes(read(ex.ex_style_key(i, j)))) return true;
  return false;
});
const windowed = nodes.some(i => {
  for (let j = 0; j < ex.ex_style_count(i); ++j)
    if (read(ex.ex_style_key(i, j)) === 'virtualized') return true;
  return false;
});
const flow = nodes.some(i => {
  for (let j = 0; j < ex.ex_style_count(i); ++j)
    if (read(ex.ex_style_key(i, j)) === 'wrap-flow') return true;
  return false;
});
const surfaces = nodes.some(i => {
  for (let j = 0; j < ex.ex_style_count(i); ++j)
    if (read(ex.ex_style_key(i, j)) === 'popover') return true;
  return false;
});
// The compiler preserves source order. Multiple properties at the same
// stop share a block so that easing applies to the whole interval.
const frames = new Map();
for (let j = 0; j < ex.ex_frame_count(); ++j) {
  const name = read(ex.ex_frame_name(j)), key = read(ex.ex_frame_key(j));
  const at = ex.ex_frame_percent(j);
  let value = read(ex.ex_frame_value(j)).trim();
  if (!/^[\w-]+$/.test(name) || !/^[\w-]+$/.test(key) || !/^[\w., ()%#+-]+$/.test(value) ||
      /(?:url|src|image)\s*\(/i.test(value)) throw Error('Unsupported animation property');
  if (/^-?[\d.]+$/.test(value)) {
    if (['x', 'y', 'cx', 'cy', 'r', 'rx', 'ry', 'width', 'height'].includes(key)) value += 'px';
    if (key === 'rotate') value += 'deg';
  }
  if (!frames.has(name)) frames.set(name, new Map());
  const stops = frames.get(name);
  stops.set(at, (stops.get(at) || '') + key + ':' + value + ';');
}
let animations = '';
for (const [name, stops] of frames) {
  animations += '@keyframes ' + name + '{';
  for (const [at, rules] of stops) animations += at + '%{' + rules + '}';
  animations += '}';
}
const body = textStyleBodies.indexOf(16);
let typography = '';
for (let i = 0; i < ex.ex_token_count(); ++i) {
  if (read(ex.ex_token_name(i)) !== 'AccentColor') continue;
  typography += '#exact-root#exact-root :where(:focus-visible:not([aria-invalid=true])){outline:2px solid var(--exact-accent)}' +
    '#exact-root#exact-root :where(button[data-native]:is([data-button-style=filled],[data-button-style=bordered-prominent]):focus-visible){outline-offset:2px}';
}
for (const font of fonts) {
  const row = textStyles.find(([key]) => '-exact-' + key === font);
  if (!row) throw new Error('Unknown text style ' + font);
  typography += '#exact-root [data-exact-font="' + font + '"]{font-size:' + row[5][body] / 16 +
    'rem;font-style:normal;font-weight:' + row[4][3] + ';line-height:normal}';
}
for (const label of labels) {
  const row = colors.find(([key]) => '-exact-' + key === label);
  if (!row) throw new Error('Unknown color ' + label);
  typography += '#exact-root [data-exact-color="' + label + '"]{color:var(-' + label +
    ',light-dark(' + row[6] + ',' + row[7] + '))}';
}
// Match contract/lower/src/headings.rs against the neutral column.
const levels = new Set(nodes.map(i => ex.ex_heading(i)).filter(Boolean));
let headings = '';
for (const level of levels) {
  const style = level >= 4 ? 'headline' : 'title' + level;
  const row = textStyles.find(([key]) => key === style);
  const size = row[5][body] / 16;
  const metric = level === 3 ? 'heading-small-title-weight' : 'heading-title-weight';
  const weight = level >= 4 ? row[4][3] : metrics.find(([key]) => key === metric)[5];
  headings += '#exact-root h' + level + '{font-size:' + size + 'rem;font-weight:' + weight + ';line-height:normal}';
}
// Use the same trusted shadow markup for Back as the original renderer.
// The host's full router would duplicate the C program's stack and history.
const back = routed && tags.has('header')
  ? readFileSync('../host/web/navigation/routes.js', 'utf8').match(/^const BACK = `([^`]*)`;/m)?.[1]
  : '';
if (back === undefined) throw new Error('Missing web host Back template');
const icons = Object.fromEntries(roles.filter(([name]) => names.has('symbol:' + name))
  .map(([name, , path]) => ['symbol:' + name, path]));
if (Object.keys(icons).length !== names.size) throw new Error('Unknown symbol');
const bundle = await Bun.build({
  entrypoints: ['web/host.js'], target: 'browser', minify: true,
  ...(inline ? {} : { outdir: 'build/web' }),
  define: {
    EXACT_WASM_SRC: JSON.stringify(inline ? 'data:application/wasm;base64,' + wasm.toString('base64') : './app.wasm'),
    EXACT_ICONS: names.size ? JSON.stringify(icons) : 'null',
    EXACT_LIST: JSON.stringify(tags.has('list')),
    EXACT_RECORDS: JSON.stringify(nodes.some(i => ex.ex_list_end(i))),
    EXACT_TRANSCRIPT: JSON.stringify(transcript),
    EXACT_LIVE: JSON.stringify(live),
    EXACT_WINDOWED: JSON.stringify(windowed),
    EXACT_SOURCES: JSON.stringify(ex.ex_request_count() > 0),
    EXACT_STREAMS: JSON.stringify(ex.ex_stream_count() > 0),
    EXACT_SERVICES: JSON.stringify(ex.ex_service_count() > 0),
    EXACT_MAPS: JSON.stringify(tags.has('exact-map')),
    EXACT_SURFACES: JSON.stringify(surfaces),
    EXACT_CONTROLS: JSON.stringify(surfaces || tour),
    EXACT_TYPE_TOUR: JSON.stringify(tour),
    EXACT_SHARED: JSON.stringify(shared),
    EXACT_CANVAS: JSON.stringify(tags.has('canvas')),
    // A route's dynamic tokens may be absent while the route is unmounted.
    EXACT_COLOR_DEFAULTS: surfaces || tour || shared ? JSON.stringify(Object.fromEntries(
      colors.filter(row => wasm.includes('-exact-' + row[0])).map(row =>
        ['-exact-' + row[0], 'light-dark(' + row[6] + ',' + row[7] + ')']))) : 'null',
    EXACT_GEO: JSON.stringify(ex.ex_geo_token() >= 0),
    EXACT_PROGRESS: JSON.stringify(tags.has('progress')),
    EXACT_RICH: JSON.stringify(nodes.some(i => ex.ex_rich_button(i))),
    EXACT_FONTS: JSON.stringify(fonts.size > 0),
    EXACT_FACES: faces.length ? JSON.stringify(faces) : 'null',
    EXACT_VIEWPORT: JSON.stringify(!!ex.ex_wants_viewport()),
    EXACT_GESTURES: JSON.stringify(nodes.some(i => ex.ex_event_mask(i))),
    EXACT_FLOW: JSON.stringify(flow),
    EXACT_REFLOW: JSON.stringify(/^#define EX_REFLOW 1$/m.test(header)),
    EXACT_COLORS: JSON.stringify(labels.size > 0),
    EXACT_TABULAR: JSON.stringify(nodes.some(i => ex.ex_tabular(i))),
    EXACT_DESIGN: JSON.stringify(design),
    EXACT_SCREENS: JSON.stringify(screens),
    EXACT_SVG: JSON.stringify(tags.has('svg')),
    EXACT_IMAGES: JSON.stringify(tags.has('image')),
    EXACT_VIDEO: JSON.stringify(tags.has('video')),
    EXACT_TIMERS: JSON.stringify(ex.ex_timer_count() > 0),
    EXACT_MODULES: JSON.stringify(tags.has('exact-swatch')),
    EXACT_ROUTED: JSON.stringify(routed),
    EXACT_TABS: JSON.stringify(tabs),
    EXACT_BACK: JSON.stringify(back),
  },
});
if (!bundle.success) throw new AggregateError(bundle.logs, 'Unable to bundle the web adapter');
let elements = '<html data-exact-input><div id="exact-root" style role aria-level data-testid data-exact-text>';
if (kinds.has(3)) elements += '<span data-exact-text><button data-native data-button-style type disabled data-pressed data-exact-on role aria-label aria-checked aria-pressed>';
if (names.size) elements += '<img data-symbol-path data-symbol-source src alt>';
if (tags.has('image')) elements += '<img src alt decoding>';
if (tags.has('video')) elements += '<video src controls playsinline autoplay loop muted preload>';
if (tags.has('canvas')) elements += '<canvas>';
if (routed) elements += '<main navigationkey navigationback data-exact-visit data-exact-policy>';
if (tabs) elements += '<div aria-selected aria-controls data-exact-tab-bar-placed data-exact-tab-bar data-exact-above-tab-bar data-exact-sidebar data-exact-sidebar-tabs inert>';
if (tags.has('header')) elements += '<header data-exact-bar data-exact-back-word>';
for (const level of levels) elements += '<h' + level + ' data-fontshorthand>';
if (nodes.some(i => ex.ex_height(i))) elements += '<div data-exact-said>';
if (tags.has('list')) elements += '<div data-exact-list role data-exact-said data-scroll><div data-exact-list-item role>';
if (tags.has('scroll')) elements += '<div data-scroll data-exact-policy>';
if (screens) elements += '<html data-exact-scroll-locked><dialog open><button command commandfor>' +
  '<html data-scrolldocument><div data-exact-frame data-exact-page-stack data-exact-page-scroller ' +
  'data-exact-page-fits data-exact-page-holds data-exact-page-held>' +
  '<main data-exact-scrim><div navigationpresentation data-exact-covered data-exact-dialog tabindex aria-modal inert ' +
  'data-exact-sheet-geometry data-exact-sheet-step data-exact-under-sheet data-exact-sheet-stacked>';
if (tags.has('svg')) elements += '<svg viewBox><circle cx cy r fill stroke>';
if (tags.has('defs')) elements += '<g data-exact-id data-exact-on><use href><text><tspan><foreignObject>';
if (tags.has('polyline')) elements += '<polyline pathLength points><circle data-exact-opacity>';
if (windowed) elements += '<div data-virtualized data-estimateditemheight><div data-listitemkey data-view aria-posinset aria-setsize>';
if (tags.has('exact-swatch')) elements += '<exact-swatch data-nativeviewmodulename data-exact-on data-nativeviewprops><div data-hatch>';
if (nodes.some(i => ex.ex_list_rows(i))) elements += '<div data-listrows>';
if (tags.has('progress')) elements += '<div data-exact-progress aria-busy aria-label>';
if (tags.has('exact-map')) elements += '<exact-map data-nativeviewmodulename><button><img><svg><span><a>';
if (surfaces) elements += '<dialog role closedby data-exact-no-ring><div data-alertpart>' +
  '<div role popover data-defaultsurface data-exact-quiet data-exact-context-point data-exact-popover-lower>' +
  '<button data-exact-on data-exact-open data-destructive data-exact-menuitem popovertarget popovertargetaction>' +
  '<a href rel target data-view><hr><input min max value data-exact-switch><progress value max>';
if (fonts.size) elements += '<div data-fontshorthand>';
if (tags.has('select')) elements += '<select data-exact-said><option value>';
if (tags.has('textarea')) elements += '<textarea data-native data-exact-on>';
if (kinds.has(4) || kinds.has(5)) elements += '<input data-native data-exact-control aria-checked type placeholder checked disabled switch>';
if (tour) elements += '<input min max step value data-exact-switch data-exact-field><button data-exact-on>';
const used = tokens(elements);
if (surfaces || tour || shared) for (const [name] of colors) {
  const variable = '-exact-' + name;
  if (wasm.includes(variable)) used.add('v:-' + variable);
}
const css = select(analyze(base), used) + headings + typography + animations;
const adapter = inline
  ? 'data:text/javascript;base64,' + Buffer.from(await bundle.outputs[0].arrayBuffer()).toString('base64')
  : './host.js';
process.stdout.write(shell
  .replace('<base href="/">', '<base href="./">')
  .replace(/<link rel="modulepreload" href="\.\/navigation.js">/, '')
  .replace(/<link rel="preload" href="\.\/app\.wasm"[^>]*>/, link => inline ? '' : link)
  .replace(/<style>[\s\S]*?<\/style>/, () => schemeHead(null) + '<style>' + css + '</style>')
  .replace('src="./glue.js"', 'src="' + adapter + '"'));
