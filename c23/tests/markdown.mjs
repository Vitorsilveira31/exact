import assert from 'node:assert/strict';
import {markdownNodes} from '../web/atoms.js';

const text=node=>node.text+node.children.map(text).join('');
const walk=nodes=>nodes.flatMap(n=>[n,...walk(n.children)]);
const visible=nodes=>nodes.map(text).join('');
const links=nodes=>walk(nodes).filter(n=>n.name==='a').map(n=>[n.attrs.href,n.text]);

// Mixed-depth and loose lists from web/src/markup_tests.rs.
const [ul]=markdownNodes('- First\n  4. four\n    - bullet\n  5. five\n- Last');
assert.equal(ul.children.length,2);
const ol=ul.children[0].children[1];
assert.equal(ol.name,'ol');
assert.deepEqual(ol.children.map(n=>n.attrs.value),[4,5]);
assert.equal(ol.children[0].children[1].name,'ul');
assert.equal(visible(ol.children),'fourbulletfive');
const loose=markdownNodes('- first\n\n- second');
assert.equal(loose.length,1);
assert.equal(loose[0].children[0].children.at(-1).name,'div');
const tasks=markdownNodes('- [x] done\n- [ ] todo')[0].children;
assert.deepEqual(tasks.map(text),['done','todo']);
assert.deepEqual(tasks.map(n=>n.style['list-style']),["'☑ '","'☐ '"]);
const [quote]=markdownNodes('> Outer\n> > Inner\n> Outer again');
assert.equal(quote.children.filter(n=>n.name==='blockquote').length,1);

const line='See (https://example.org/a(b)?x=1&y=2), <a@example.org> and [**Docs**](/help).';
const content=markdownNodes(line);
assert.deepEqual(links(content),[
  ['https://example.org/a(b)?x=1&y=2','https://example.org/a(b)?x=1&y=2'],
  ['mailto:a@example.org','a@example.org'],['/help','Docs']
]);
const anchors=walk(content).filter(n=>n.name==='a');
assert.equal(anchors[0].attrs.rel,'external noopener');
assert.equal(anchors[2].style['font-weight'],'700');
assert.deepEqual(links(markdownNodes('[bad](javascript:alert(1)) [net](//other.example) `https://example.org`')),[]);
assert.deepEqual(links(markdownNodes('[see **https://in-label.example**] **https://a_b.test**')),[]);
assert.deepEqual(links(markdownNodes('[Read](/help title) **https://a.example/p_q**')),
  [['/help','Read'],['https://a.example/p_q','https://a.example/p_q']]);
assert.equal(markdownNodes('# \x60code\x60')[0].children[0].style['font-size'],'1.472em');
assert.equal(markdownNodes('City | Visits\n--- | ---\n~~~ | Tokyo')[0].style['font-family'],'ui-monospace,monospace');
assert.deepEqual(links(markdownNodes('[outer [inner](v)](u) [manual](\n/docs)')),[
  ['u','outer '],['v','inner'],['/docs','manual']
]);
assert.deepEqual(links(markdownNodes('[\x60a](u) b\x60')),[]);
assert.deepEqual(links(markdownNodes('_https://example.org/wiki/Rust_(programming_language)_')),
  [['https://example.org/wiki/Rust_(programming_language)','https://example.org/wiki/Rust_(programming_language)']]);
const escaped=markdownNodes('\\*literal\\* snake_case_key &amp; **escaped \\* mark**');
assert.equal(visible(escaped),'*literal* snake_case_key & escaped * mark');
assert.equal(escaped.find(n=>n.text.includes('mark')).style['font-weight'],'700');
assert.equal(visible(markdownNodes('A &copy; \\&amp; &#x1f4ce; &#0;')),'A © &amp; 📎 �');
const notes=markdownNodes('A claim[^7] and another[^note], again[^7].\n\n[^note]: With *emphasis*.\n[^7]: Source.');
assert.equal(visible(notes),'A claim[1] and another[2], again[1].[2] With emphasis.[1] Source.');
assert.equal(visible(markdownNodes('\x60[^not-a-note]\x60 and [^a]')),'[^not-a-note] and [1]');
const fence=markdownNodes('~~~html\n<div>\n```\n~~~');
assert.equal(visible(fence),'<div>```');
assert.ok(walk(fence).every(n=>['span','br'].includes(n.name)));

const raw='📎 Note\r\n\r\n- Group\n  - **[Ann](ref:1)**';
const kinds=JSON.stringify([{link:'ref:',name:'person',role:'button'}]);
const atom=walk(markdownNodes(raw,kinds,true)).find(n=>n.attrs['data-exact-atom']);
const pos=raw.indexOf('[');
assert.deepEqual(JSON.parse(atom.attrs['data-exact-atom-press']),
  ['person','[Ann](ref:1)','ref:1',pos,pos+'[Ann](ref:1)'.length]);
console.log('PASS Web Markdown lists, quotes, links, escapes, fences and atom offsets');

const nested=markdownNodes('***A** B* and ~~one~~~~two~~');
assert.equal(visible(nested),'A B and one~~~~two');
assert.equal(nested[0].style['font-weight'],'700');
assert.equal(nested[0].style['font-style'],'italic');
assert.equal(nested[1].style['font-style'],'italic');
assert.equal(nested.at(-1).style['text-decoration'],'line-through');
assert.equal(visible(markdownNodes('**a **b** c**')),'a b c');
assert.deepEqual(links(markdownNodes('**https://x.dev/a\\![alt](img.png)**')),[
  ['https://x.dev/a','https://x.dev/a'],['img.png','alt']
]);
assert.deepEqual(links(markdownNodes('[![logo](image.png)](/page)')), [['image.png','logo']]);
assert.deepEqual(links(markdownNodes('https://x.dev/\x60see **https://y.dev** now\x60')),[
  ['https://x.dev/\x60see','https://x.dev/\x60see']
]);
assert.deepEqual(links(markdownNodes('[link](\u00a0 /docs)')), [['/docs','link']]);
assert.deepEqual(links(markdownNodes('| [x | y](z) |\n| - | - |\n| abc | https://x.dev/p|')),[
  ['https://x.dev/p','https://x.dev/p']
]);
assert.deepEqual(links(markdownNodes('https://youtu.be/example.')),[
  ['https://youtu.be/example.','https://youtu.be/example.']
]);
console.log('PASS Web Markdown nested emphasis, split destinations, cell boundaries and marked URLs');
