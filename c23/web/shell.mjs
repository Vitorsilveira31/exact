// Use Exact's own browser reset, palette, control styles and CSS selector.
// Keep rules for every compiled node, including conditionally hidden ones.
import { readFileSync } from 'node:fs';
import { withLook, schemeHead } from '../../host/web/look.mjs';
import { analyze, select, tokens } from '../../host/web-js/page-style.mjs';

const shell = withLook(readFileSync('../host/web/index.html', 'utf8'));
const base = shell.match(/<style>([\s\S]*?)<\/style>/)[1]
  .replace(/\/\*[\s\S]*?\*\//g, '').replace(/\s*\n\s*/g, '').replace(/\s*([{};,>])\s*/g, '$1').replace(/:\s+/g, ':').replace(/;}/g, '}');
const { instance: { exports: ex } } = await WebAssembly.instantiate(readFileSync('build/web/app.wasm'));
ex.ex_init();
const kinds = new Set(Array.from({ length: ex.ex_count() }, (_, i) => ex.ex_kind(i)));
let elements = '<html data-exact-input><div id="exact-root" style role aria-level data-testid data-exact-text>';
if (kinds.has(3)) elements += '<button data-native data-button-style type disabled data-pressed data-exact-on>';
if (kinds.has(4) || kinds.has(5)) elements += '<input data-native type placeholder checked disabled switch>';
const css = select(analyze(base), tokens(elements));
process.stdout.write(shell
  .replace(/<link rel="modulepreload" href="\.\/navigation.js">/, '')
  .replace(/<style>[\s\S]*?<\/style>/, () => schemeHead(null) + '<style>' + css + '</style>')
  .replace('src="./glue.js"', 'src="./host.js"'));
