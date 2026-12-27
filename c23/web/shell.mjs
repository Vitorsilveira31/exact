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
const { instance: { exports: ex } } = await WebAssembly.instantiate(wasm);
ex.ex_init();
const nodes = Array.from({ length: ex.ex_count() }, (_, i) => i);
const kinds = new Set(nodes.map(i => ex.ex_kind(i)));
const memory = new Uint8Array(ex.memory.buffer);
const decoder = new TextDecoder();
const read = ptr => decoder.decode(memory.subarray(ptr, memory.indexOf(0, ptr)));
const names = new Set(nodes.map(i => read(ex.ex_icon(i))).filter(Boolean));
const tags = new Set(nodes.map(i => read(ex.ex_tag(i))).filter(Boolean));
const roles = JSON.parse(readFileSync('../kernel/tables/schema.json', 'utf8')).symbols;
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
  },
});
if (!bundle.success) throw new AggregateError(bundle.logs, 'Unable to bundle the web adapter');
let elements = '<html data-exact-input><div id="exact-root" style role aria-level data-testid data-exact-text>';
if (kinds.has(3)) elements += '<span data-exact-text><button data-native data-button-style type disabled data-pressed data-exact-on role aria-label aria-checked aria-pressed>';
if (names.size) elements += '<img data-symbol-path data-symbol-source src alt>';
if (nodes.some(i => ex.ex_height(i))) elements += '<div data-exact-said>';
if (tags.has('list')) elements += '<div data-exact-list role data-exact-said data-scroll><div data-exact-list-item role>';
if (tags.has('select')) elements += '<select data-exact-said><option value>';
if (tags.has('textarea')) elements += '<textarea data-native data-exact-on>';
if (kinds.has(4) || kinds.has(5)) elements += '<input data-native data-exact-control aria-checked type placeholder checked disabled switch>';
const css = select(analyze(base), tokens(elements));
const adapter = inline
  ? 'data:text/javascript;base64,' + Buffer.from(await bundle.outputs[0].arrayBuffer()).toString('base64')
  : './host.js';
process.stdout.write(shell
  .replace('<base href="/">', '<base href="./">')
  .replace(/<link rel="modulepreload" href="\.\/navigation.js">/, '')
  .replace(/<style>[\s\S]*?<\/style>/, () => schemeHead(null) + '<style>' + css + '</style>')
  .replace('src="./glue.js"', 'src="' + adapter + '"'));
