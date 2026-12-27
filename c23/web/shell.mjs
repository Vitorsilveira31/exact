// Project the original contract with the same C23/Wasm exports used for events.
// Publish one standalone document. Static text has no script or runtime payload.
import { readFileSync, existsSync } from 'node:fs';
import { resolve, dirname } from 'node:path';
import { binding, describe } from './props.js';
const path = resolve(dirname(process.argv[2]), 'app.json');
const app = existsSync(path) ? JSON.parse(readFileSync(path, 'utf8')) : {};
const title = app.name || app.app?.name || '';
const wasm = readFileSync('build/app.wasm');
const { instance: { exports: ex } } = await WebAssembly.instantiate(wasm);
const { read } = binding(ex);
ex.ex_init();
const indices = Array.from({ length: ex.ex_count() }, (_, i) => i);
const escape = s => String(s).replaceAll('&', '&amp;').replaceAll('<', '&lt;')
  .replaceAll('>', '&gt;').replaceAll('"', '&quot;');
const tag = i => read(ex.ex_tag(i));
let css = '';
const routed = indices.some(i => !!read(ex.ex_nav_back(i)) || !!read(ex.ex_nav_key(i)));
const sheets = routed && indices.some(i => Array.from({ length: ex.ex_style_count(i) }, (_,j) =>
  read(ex.ex_style_key(i,j)) === 'navigationPresentation').some(Boolean));
const sources = ex.ex_request_count() > 0;
const timers = ex.ex_timer_count() > 0;
const lists = indices.some(i => ex.ex_list_end(i)>0);
const gestures = indices.some(i => ex.ex_gesture_mask(i) || Array.from(
  {length:ex.ex_style_count(i)}, (_,j)=>read(ex.ex_style_key(i,j))).includes('reorderFor'));
const identity = Array.from({length: ex.ex_request_count()}, (_, i) => read(ex.ex_request_url(i)))
  .includes('local:processIdentity');
const dialogs = indices.some(i => tag(i) === 'dialog');
const tokens = ex.ex_token_count() > 0;
const symbols = {};
const photos = indices.some(i => tag(i) === 'image' && !(read(ex.ex_icon(i)) || read(ex.ex_text(i))).startsWith('symbol:'));
const meter = indices.some(i => tag(i) === 'canvas' && Array.from({length:ex.ex_style_count(i)},
  (_,j) => read(ex.ex_style_key(i,j)) === 'surface' && read(ex.ex_style_value(i,j)) === 'meter').some(Boolean));
if (indices.some(i => !!read(ex.ex_icon(i)) || tag(i) === 'image')) {
  const { symbols: table } = JSON.parse(readFileSync('../kernel/tables/schema.json', 'utf8'));
  for (const i of indices) {
    const name = read(ex.ex_icon(i)) || (tag(i) === 'image' ? read(ex.ex_text(i)) : '');
    if (!name.startsWith('symbol:')) continue;
    const key = name.slice(7);
    const art = table.find(([portable, sf]) => key === portable || key === 'sf/' + sf);
    if (!art) throw Error('Unsupported icon: ' + name);
    symbols[name] = art[2];
  }
}
const dynamic = routed || sources || dialogs || photos || meter || timers || lists || gestures ||
  indices.some(i => ex.ex_kind(i) >= 4 || ex.ex_pressable(i) || ex.ex_event_mask(i));
if (indices.some(i => ex.ex_heading(i))) css += '[data-exact-layout=h]{margin-block:0}';
if (indices.some(i => ex.ex_kind(i) === 3))
  css += '[data-exact-layout=b]{box-sizing:content-box}button:disabled{opacity:.45}';
if (indices.some(i => ex.ex_kind(i) === 4))
  css += 'input::placeholder{color:var(--exact-placeholder,revert)}';
if (dialogs) css += readFileSync('../web/src/alert.css', 'utf8').replace(/\/\*[\s\S]*?\*\//g, '').trim();
let resize = '';
if (sheets) {
  for (const file of ['route-sheet','route-dialog']) {
    css += readFileSync('../web/src/'+file+'.css', 'utf8')
      .replace(/\/\*\}else\{\*\/[\s\S]*?\/\*\}(dialog|resize)\*\//g, '')
      .replace(/\/\*[\s\S]*?\*\//g,'').replace(/\s*\n\s*/g,'');
  }
  const source = readFileSync('../web/src/route-sheet.js','utf8');
  resize = source.match(/function routeResize\([\s\S]*?\n\}/)?.[0];
  if (!resize) throw Error('Missing routeResize in web/src/route-sheet.js');
}
if (gestures) resize += '\n' + readFileSync('../web/src/drag-velocity.js','utf8');
if (indices.some(i => tag(i) === 'svg' || read(ex.ex_color(i)).includes('light-dark(')) || tokens)
  css += 'html{color-scheme:light dark}';
if (ex.ex_full_height(0)) css += 'html{height:100%;height:100dvh}body{height:100%}';
css += 'body{margin:0;font:1rem system-ui,sans-serif}';
let markup = '';
if (dynamic) {
  const defs = {
    SOURCE: sources, ROUTED: routed, SHEETS: sheets, DIALOGS: dialogs, PHOTOS: photos, IDENTITY: identity,
    METER: meter, TIMERS: timers, LISTS: lists, GESTURES: gestures, SYMBOLS: symbols, DATA: wasm.toString('base64'),
  };
  const bundle = await Bun.build({
    entrypoints: ['web/host.js'], minify: true, target: 'browser', format: 'esm',
    define: Object.fromEntries(Object.entries(defs).map(([key,value]) => [key, JSON.stringify(value)])),
  });
  if (!bundle.success) throw new AggregateError(bundle.logs);
  markup = '<script type="module">' + resize + (await bundle.outputs[0].text()).replace(/<\/script/gi,'<\\/script') + '</script>';
} else {
  const parts = [];
  for (const i of indices) {
    if (!ex.ex_visible(i)) continue;
    const parent = ex.ex_parent(i);
    const node = describe(ex, read, i);
    const part = { ...node, children: [] };
    if (parent >= 0) parts[parent].children.push(part);
    parts[i] = part;
  }
  function render({ name, attrs, style, text, children }) {
    const css = Object.entries(style).map(([k,v]) => k + ':' + v).join(';');
    if (css) attrs.style = css;
    const attributes = Object.entries(attrs).map(([k,v]) => ' '+k+'="'+escape(v)+'"').join('');
    const open = '<' + name + attributes + '>';
    if (name === 'input') return open;
    return open + escape(text) + children.map(render).join('') + '</' + name + '>';
  }
  markup = render(parts[0]);
}
process.stdout.write('<!doctype html><html lang="en"><head><meta charset="utf-8"><title>' + escape(title)
  + '</title><meta name="viewport" content="width=device-width,initial-scale=1' + (meter ? ',viewport-fit=cover' : '')
  + '"><link rel="icon" href="data:,"><style>'
  + css + '</style></head><body>' + markup + '</body></html>');
