// `game api`: the engine's public Rust items, read from the source of the engine this game
// links, so an answer needs no compile and is never of another version (LLP 1183.001 A11).
import { existsSync, readdirSync, readFileSync } from 'node:fs';
import { join, relative, sep } from 'node:path';
import { Refusal } from './line.mjs';

/** Directories under `game/` that no game links. */
const APART = new Set(['bench', 'dev', 'fixtures', 'guide', 'playtest', 'scripts', 'starter', 'target', 'tools', 'trials']);
const ITEM = /^(\s*)pub (?:(?:const|async|unsafe) )*(fn|struct|enum|trait|type|const|static) ([$\w]+)/;
const BLOCK = /^(\s*)(?:pub )?(?:unsafe )?(?:(trait|mod|macro_rules!) (\w+)|impl\b(.*?)\{?$)/;
const MANY = 12, LISTED = 40;

const directories = dir => readdirSync(dir, { withFileTypes: true }).filter(entry => entry.isDirectory()).map(entry => entry.name).sort();
const words = text => text.match(/\w+/g) ?? [];

/** The type an `impl` header is for, without its generics. */
function implemented(header) {
  let depth = 0, plain = '';
  for (const c of header.replaceAll('->', '')) { if (c === '<') depth++; else if (c === '>') depth--; else if (!depth) plain += c; }
  return (plain.split(' for ').at(-1).split(' where ')[0].match(/[$\w]+(?=\W*$)/) ?? ['?'])[0];
}

/** The public items of one source text, each with its documentation, signature and enclosing block. */
export function itemsOf(text, file = 'lib.rs') {
  const lines = text.split('\n'), items = [], blocks = [];
  let docs = [], hidden = false;
  for (let i = 0; i < lines.length; i++) {
    const line = lines[i], trimmed = line.trim(), indent = line.length - line.trimStart().length;
    if (/^\/\/\/ ?/.test(trimmed)) { docs.push(trimmed.replace(/^\/\/\/ ?/, '')); continue; }
    if (trimmed.startsWith('#[')) {
      if (/doc\(hidden\)|cfg\(test\)/.test(trimmed)) hidden = true;
      if (/^#\[cfg\(debug_assertions\)\]/.test(trimmed)) docs.push('(Development builds only.)');
      while (!lines[i].trimEnd().endsWith(']') && i + 1 < lines.length) i++;
      continue;
    }
    while (blocks.length && trimmed && indent <= blocks.at(-1).indent) blocks.pop();
    const within = blocks.at(-1), found = ITEM.exec(line) ?? (within?.kind === 'trait' ? /^(\s*)(?:unsafe )?(fn|type|const) (\w+)/.exec(line) : null);
    const seen = !hidden && !blocks.some(block => block.hidden);
    if (found && seen) {
      let end = i;
      while (!/[{;]\s*(\/\/.*)?$|\}\s*$/.test(lines[end]) && end + 1 < lines.length && end - i < 16) end++;
      const signature = lines.slice(i, end + 1).map(part => part.slice(indent)), body = [], open = /\s*\{\s*$/.test(signature.at(-1));
      if (['struct', 'enum'].includes(found[2]) && open) {
        const inner = `${found[1]}    `;
        for (let j = end + 1, kept = []; j < lines.length && !lines[j].startsWith(`${found[1]}}`); j++) {
          kept.push(lines[j].slice(indent));
          if (lines[j].trim().startsWith('//') || lines[j].trim().startsWith('#[')) continue;
          if (found[2] === 'enum' || lines[j].startsWith(`${inner}pub `)) body.push(...kept);
          kept = [];
        }
        if (body.length) body.push('}');
      }
      if (open && !body.length) signature.push(signature.pop().replace(/\s*\{\s*$/, ''));
      items.push({ kind: found[2], name: found[3], within: within?.kind === 'macro_rules!' ? undefined : within?.name, macro: blocks.find(block => block.kind === 'macro_rules!')?.name, file, line: i + 1, docs, signature, body });
    }
    const block = BLOCK.exec(line);
    if (block && !/[;}]\s*$/.test(trimmed)) blocks.push({ indent, kind: block[2] ?? 'impl', name: block[3] ?? implemented(block[4]), hidden: hidden || block[3] === 'tests' });
    if (trimmed) { docs = []; hidden = false; }
  }
  return items.flatMap(item => made(item, text));
}

/** An item a macro writes for `$name`, once for each type the file gives that macro. */
function made(item, text) {
  if (!item.macro || ![item.name, item.within].some(name => name?.startsWith('$'))) return [item];
  return [...text.matchAll(new RegExp(`^${item.macro}!\\s*[({]\\s*((?:///.*\\s*)*)((\\w+)\\s*\\{.*)`, 'gm'))].map(([, docs, given, name]) => item.within
    ? { ...item, within: name, signature: item.signature.map(line => line.replace(/\$\(\$field: (\w+)\),\+/, (_, type) => given.match(/\{(.*?)\}/)[1].split(',').map(field => `${field.trim()}: ${type}`).join(', '))) }
    : { ...item, name, docs: docs.split('\n').map(line => line.trim().replace(/^\/\/\/ ?/, '')).filter(Boolean), signature: [`pub ${item.kind} ${given.replace(/\);$/, '')}`], body: [] });
}

/** One crate's items that a game can name, each with the path it is named by. */
function crateItems(engine, dir) {
  const src = join(dir, 'src'), root = readFileSync(join(src, 'lib.rs'), 'utf8');
  const crate = /^name = "([^"]+)"/m.exec(readFileSync(join(dir, 'Cargo.toml'), 'utf8'))[1].replaceAll('-', '_');
  const uses = [...root.matchAll(/((?:^\s*#\[.*\]\n)*)^pub use ([^;]+);/gm)].filter(([, attributes]) => !attributes.includes('doc(hidden)')).map(([, , path]) => path);
  const named = new Set(uses.flatMap(words)), whole = new Set(uses.flatMap(path => /(\w+)::\*$/.exec(path)?.[1] ?? []));
  const open = new Set([...root.matchAll(/^pub mod (\w+)/gm)].map(match => match[1]));
  const files = readdirSync(src, { recursive: true }).map(String).filter(file => file.endsWith('.rs') && !/(^|[\\/_])tests?([\\/.]|$)/.test(file)).sort();
  const items = files.flatMap(file => {
    const module = file === 'lib.rs' ? undefined : file.replace(/\.rs$/, '').split(sep)[0];
    return itemsOf(readFileSync(join(src, file), 'utf8'), relative(engine, join(src, file)).split(sep).join('/')).map(item => ({ ...item, module }));
  });
  const reached = item => item.module === undefined || whole.has(item.module) || named.has(item.name) ? crate : open.has(item.module) ? `${crate}::${item.module}` : undefined;
  const types = new Map(items.filter(item => !item.within).map(item => [item.name, reached(item)]));
  const listed = items.flatMap(item => {
    const base = item.within === undefined ? reached(item) : types.get(item.within);
    return base ? [{ ...item, crate, path: [base, item.within, item.name].filter(Boolean).join('::') }] : [];
  });
  return { crate, uses, about: /^\/\/! (.*(?:\n\/\/! \S.*)*)/.exec(root)?.[1].replaceAll('\n//! ', ' ') ?? '', items: listed };
}

/** Every crate a game links, those the guide names first. An item another crate re-exports lists that path too. */
export function indexOf(engine) {
  const game = join(engine, 'game'), dirs = directories(game).filter(name => !APART.has(name)).flatMap(name => [join(game, name), ...directories(join(game, name)).map(inner => join(game, name, inner))]);
  const crates = dirs.filter(dir => existsSync(join(dir, 'Cargo.toml')) && existsSync(join(dir, 'src/lib.rs'))).map(dir => crateItems(engine, dir));
  for (const { crate, uses } of crates) for (const use of uses) {
    const [, from, rest] = /^(exact_game_\w+)(.*)$/s.exec(use) ?? [], source = crates.find(other => other.crate === from);
    if (!source) continue;
    const alias = /^ as (\w+)$/.exec(rest)?.[1], names = new Set(words(rest));
    for (const item of source.items) {
      const local = item.path.slice(from.length + 2);
      if (alias) (item.also ??= []).push(`${crate}::${alias}::${local}`);
      else if (names.has(local.split('::')[0])) (item.also ??= []).push(`${crate}::${local}`);
    }
  }
  const guide = join(game, 'GUIDE.md'), taught = existsSync(guide) ? readFileSync(guide, 'utf8') : '';
  return crates.sort((a, b) => taught.includes(b.crate) - taught.includes(a.crate));
}

/** How many single edits part two names. */
function edits(a, b) {
  let row = Array.from({ length: b.length + 1 }, (_, j) => j);
  for (let i = 1; i <= a.length; i++) row = row.reduce((next, up, j) => [...next, j ? Math.min(up + 1, next[j - 1] + 1, row[j - 1] + (a[i - 1] !== b[j - 1])) : i], []);
  return row[b.length];
}

/** A name's words, in lower case, however it joins them. */
const spoken = name => name.replace(/([a-z\d])([A-Z])/g, '$1_$2').toLowerCase().split('_').filter(Boolean);

/** How far an item's name is from the one asked for: 0 where it holds each word of it in order, or
 * its start, then the letters that differ, then one long word they share. */
function far(asked, name) {
  const wanted = spoken(asked), had = spoken(name), whole = wanted.join('');
  let next = 0;
  for (const word of had) if (next < wanted.length && word.startsWith(wanted[next])) next++;
  if (next === wanted.length || had.join('').includes(whole)) return 0;
  const letters = edits(whole, had.join('')), alike = Math.max(1, Math.floor(whole.length / 4));
  return letters <= alike ? letters : wanted.some(word => word.length > 3 && had.includes(word)) ? alike + 1 : Infinity;
}

/** The items a query names: `Follow`, `dead_zone` or `Follow::dead_zone`, in any case when none has its case. */
export function lookup(crates, query) {
  const parts = query.split('::'), items = crates.flatMap(crate => crate.items);
  const matches = same => items.filter(item => [item.path, ...item.also ?? []].some(path => {
    const tail = path.split('::').slice(-parts.length);
    return tail.length === parts.length && tail.every((part, i) => same(part, parts[i]));
  }));
  const exact = matches((a, b) => a === b), found = exact.length ? exact : matches((a, b) => a.toLowerCase() === b.toLowerCase());
  if (found.length) return found;
  const name = parts.at(-1);
  const near = [...new Set(items.map(item => item.name))].map(item => [far(name, item), item]).filter(([distance]) => distance < Infinity).sort(([a, x], [b, y]) => a - b || x.length - y.length || (x < y ? -1 : 1)).slice(0, 8).map(([, item]) => item);
  throw new Refusal(`the engine has no public item ${JSON.stringify(query)}${near.length ? `; the nearest are ${near.join(', ')}` : ''}`, near.length ? `./game api ${near[0]}` : './game api, which lists the crates');
}

const sentence = docs => /^(.*?\.)(\s|$)/s.exec(docs.join(' '))?.[1] ?? docs.join(' ');
const oneLine = item => item.signature.map(line => line.trim()).join(' ').replace(/\s*(\{\}|[{;])\s*$/, '').replace(/\( /g, '(').replace(/,? \)/g, ')');

/** The sections of the guide that name an item, by line. */
function guided(engine, { name, within }) {
  const use = new RegExp(`${within ? '(?:\\.|::)' : '\\b'}${name}\\b`), out = [], guides = ['GUIDE.md', ...existsSync(join(engine, 'game/guide')) ? readdirSync(join(engine, 'game/guide')).filter(file => file.endsWith('.md')).sort().map(file => `guide/${file}`) : []];
  for (const guide of guides.filter(file => existsSync(join(engine, 'game', file)))) {
    let heading = '', last;
    readFileSync(join(engine, 'game', guide), 'utf8').split('\n').forEach((line, i) => {
      if (/^#+ /.test(line)) heading = line.replace(/^#+ /, '');
      if (heading !== last && use.test(line)) { out.push(`game/${guide}:${i + 1} (${heading})`); last = heading; }
    });
  }
  return out;
}

/** What `game api` prints for one query, or the crates when there is none. */
export function describe(engine, query) {
  const crates = indexOf(engine);
  if (query === undefined) return [...crates.map(({ crate, about }) => `${crate} — ${sentence([about])}`), 'next: ./game api <Type>, <function> or <Type>::<method>'].join('\n');
  const found = lookup(crates, query);
  if (found.length > MANY) return [...found.slice(0, LISTED).map(item => `${item.path}  ${item.file}:${item.line}`), `${found.length} items; name one as ./game api <Type>::${query.split('::').at(-1)}`].join('\n');
  const out = [];
  for (const item of found) {
    out.push(`${item.path}  ${item.file}:${item.line}`, ...(item.also ?? []).map(path => `  also ${path}`), ...item.docs.map(line => `  /// ${line}`.trimEnd()), ...[...item.signature, ...item.body].map(line => `  ${line}`.trimEnd()));
    const members = item.within ? [] : crates.find(({ crate }) => crate === item.crate).items.filter(other => other.within === item.name && other.path.startsWith(`${item.path}::`));
    for (const member of members) out.push(`  ${oneLine(member)}  :${member.line}`, ...member.docs.length ? [`    ${sentence(member.docs)}`] : []);
    out.push('');
  }
  const sections = guided(engine, found[0]).slice(0, 6);
  return [...out, ...sections.map(section => `guide: ${section}`)].join('\n').trimEnd();
}
