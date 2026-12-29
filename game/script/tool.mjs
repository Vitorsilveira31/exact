// The commands of a script game's folder: check, play, dev. Each says what it saw and names its fix.
import { existsSync, readFileSync, realpathSync, watch } from 'node:fs';
import { join, resolve } from 'node:path';

const USAGE = `usage: ./game check                    play it for 40 seconds, report what is wrong, write shots/check.png and dist/index.html
       ./game play "right 60; shot"    hold controls for ticks and see what happens, in shots/play.png
       ./game dev                      serve it and reload on each save`;

const fileOf = dir => {
  const file = ['game.js', 'game.ts'].map(name => join(dir, name)).find(existsSync);
  if (!file) throw Error('there is no game.js here; fix: write one, as AGENTS.md shows');
  return file;
};

/** An error with the line of the game it came from. */
export function told(error, dir) {
  const refusal = error?.name === 'GameError', said = [`${refusal ? 'refused: ' : `${error?.name ?? 'Error'}: `}${error?.message ?? error}`];
  const parts = error?.errors ?? [error];
  for (const part of parts) {
    if (part?.position) { said.push(`  ${part.position.file.replace(`${dir}/`, '')}:${part.position.line}:${part.position.column}  ${part.message}`, `    ${part.position.lineText.trim()}`); continue; }
    // Bun leaves a column of 1 out of a stack, and keeps the line beside it.
    const own = part?.sourceURL && part.line ? `\n${part.sourceURL}:${part.line}:${part.column ?? 1}` : '', stack = String(part?.stack ?? '');
    for (const [, file, line, column] of (/:\d+:\d+/.test(stack) ? stack : stack + own).matchAll(/\(?((?:\/|[A-Z]:)[^():\n]+):(\d+):(\d+)\)?/g)) if (file.startsWith(`${dir}/`) && !file.startsWith(`${dir}/.engine/`) && existsSync(file)) {
      said.push(`  at ${file.slice(dir.length + 1)}:${line}:${column}`, `    ${readFileSync(file, 'utf8').split('\n')[line - 1]?.trim().slice(0, 200)}`);
      if (said.length > 6) break;
    }
  }
  return said.join('\n');
}

const heard = sounds => Object.entries(sounds).map(([name, count]) => `${name} ${count}`).join(', ');

const COMMANDS = {
  async check(dir) {
    const { check } = await import('./play.mjs'), { ship } = await import('./ship.mjs'), file = fileOf(dir);
    const { problems, notes, ticks, tick, controls, sounds, state, title, scene } = await check(dir, file), made = await ship(dir, file, title, scene);
    console.log(`ran   ${ticks} ticks of busy play, ${tick.toFixed(2)} ms a tick; controls that work: ${controls.join(', ') || 'none'}${heard(sounds) ? `; sounds: ${heard(sounds)}` : ''}`);
    console.log(`state ${state.slice(0, 240)}`);
    for (const problem of problems) console.log(`FIX   ${problem}`);
    for (const note of notes) console.log(`note  ${note}`);
    console.log(`look  shots/check.png, six moments of that play; shots/phone.png, one on a phone held each way with the buttons fingers get\nopen  ${made.path}, the whole game in one file (${Math.round(made.bytes / 1024)} KB)`);
    return problems.length ? 1 : 0;
  },
  async play(dir, [text, ...rest]) {
    if (!text || rest.length) throw Error('play takes one quoted drive; fix: ./game play "right 60; right+a 12; expect s.score > 0; shot"');
    const { drive } = await import('./play.mjs'), made = await drive(dir, fileOf(dir), text);
    for (const line of made.lines) console.log(line);
    for (const problem of made.problems) console.log(`FIX   ${problem}`);
    console.log(`tick ${made.tick}${made.lines.length ? '' : `  s = ${made.state.slice(0, 600)}`}${heard(made.sounds) ? `\nsounds ${heard(made.sounds)}` : ''}\nlook  ${made.picture}`);
    return made.failed ? 1 : 0;
  },
  async dev(dir, [port = '4173']) {
    const { load } = await import('./play.mjs'), { pageOf } = await import('./ship.mjs'), file = fileOf(dir), open = new Set();
    const tail = '<script>new EventSource("/changes").onmessage=()=>location.reload()</script>';
    const server = Bun.serve({ port: +port, idleTimeout: 0, async fetch(request) {
      if (new URL(request.url).pathname === '/changes') return new Response(new ReadableStream({ start(stream) { open.add(stream); }, cancel(stream) { open.delete(stream); } }), { headers: { 'content-type': 'text/event-stream' } });
      try { const scene = !!(await load(`${file}?${Date.now()}`)).scene; return new Response(await pageOf(file, 'Game', { minify: false, tail, scene }), { headers: { 'content-type': 'text/html' } }); } catch (error) { return new Response(`<pre>${Bun.escapeHTML(told(error, dir))}</pre>${tail}`, { headers: { 'content-type': 'text/html' } }); }
    } });
    let timer;
    watch(dir, { recursive: true }, (_, name) => { if (!/\.(js|ts|json)$/.test(name ?? '') || /^(dist|shots)/.test(name)) return; clearTimeout(timer); timer = setTimeout(() => { for (const stream of open) try { stream.enqueue('data: 1\n\n'); } catch { open.delete(stream); } }, 60); });
    console.log(`serving ${server.url}`);
    return new Promise(() => {});
  },
};

export async function main(argv) {
  // Errors name files by their real path, which a linked folder such as /tmp hides.
  const at = argv.indexOf('--dir'), said = resolve(at >= 0 ? argv[at + 1] : '.'), dir = existsSync(said) ? realpathSync(said) : said, [command = 'check', ...rest] = at >= 0 ? argv.toSpliced(at, 2) : argv;
  if (!Object.hasOwn(COMMANDS, command)) { console.log(USAGE); return command === 'help' ? 0 : 2; }
  try { return await COMMANDS[command](dir, rest); } catch (error) { console.log(told(error, dir)); return 1; }
}

if (import.meta.main) process.exit(await main(process.argv.slice(2)));
