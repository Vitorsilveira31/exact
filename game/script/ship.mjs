// Writes a script game as one HTML file that opens from a disk, with no server and no network.
import { existsSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';

const HERE = import.meta.dir, ENTRY = 'exact-script-page', HOST = 'exact-stage-host', STAGE = join(HERE, 'stage/web/dist');

/** A file the 3D stage's build wrote. */
export function staged(name) {
  const file = join(STAGE, name);
  if (!existsSync(file)) throw Error(`the 3D stage is not built (${name}); fix: run bun game/web/build.mjs --game stage in the engine once`);
  return readFileSync(file);
}
const swap = (text, pairs) => pairs.reduce((said, [from, to]) => { if (!said.includes(from)) throw Error(`the 3D stage has no ${from}; fix: build it again with this engine`); return said.replace(from, () => to); }, text);
const packed = name => JSON.stringify(Buffer.from(Bun.gzipSync(staged(name), { level: 9 })).toString('base64'));

/** The stage's scripts and data as a module: what they fetch beside themselves is given to them by `stand`. */
const stage = () => {
  const own = name => `new URL(\`./${name}\`,import.meta.url)`;
  const worker = swap(staged('worker.mjs').toString(), [[own('fixture.wasm'), '"exact:wasm"'], [own('names.json'), '"exact:refusals"'], [own('refusals.json'), '"exact:refusals"'], [own(''), '"http://stage/"'], ['new URL(`./shapes.bin`,e)', '"exact:shapes"']]).replace(/export\{[^}]*\};?\s*$/, '');
  return `import { stand } from ${JSON.stringify(join(HERE, 'stand.mjs'))}; import { open } from ${JSON.stringify(HOST)};
    export default (canvas, shapes) => stand(canvas, shapes, { open, worker: ${JSON.stringify(worker)}, wasm: ${packed('fixture.wasm')}, stock: ${packed('stock.bin')} });`;
};

/** The page's text, with the game and the engine's page bundled into it, and the 3D stage where the game has a scene. */
export async function pageOf(file, title, { minify = true, tail = '', scene = false } = {}) {
  const modules = {
    [ENTRY]: () => `import * as made from ${JSON.stringify(file)}; import { gameOf } from ${JSON.stringify(join(HERE, 'runtime.mjs'))}; import { open } from ${JSON.stringify(join(HERE, 'page.mjs'))};
      ${scene ? `import stand from 'exact-stage';` : 'const stand = undefined;'} window.exactGame = open(gameOf(made), { stand });`,
    'exact-stage': stage,
    [HOST]: () => swap(staged('host.mjs').toString(), [['new URL(`./worker.mjs`,import.meta.url).href', 'globalThis.exactStage'], [',{type:`module`}', '']]), // A page opened from a disk can start only a classic worker.
  };
  const built = await Bun.build({
    entrypoints: [ENTRY], target: 'browser', format: 'iife', minify, throw: false,
    plugins: [{ name: 'page', setup(build) {
      build.onResolve({ filter: /^exact-(script-page|stage|stage-host)$/ }, ({ path }) => ({ path, namespace: 'page' }));
      build.onLoad({ filter: /.*/, namespace: 'page' }, ({ path }) => ({ loader: 'js', contents: modules[path]() }));
    } }],
  });
  if (!built.success) throw Error(built.logs.map(String).join('\n'));
  const code = (await built.outputs[0].text()).replaceAll('</script', '<\\/script');
  const name = title.replace(/[&<>]/g, c => `&#${c.charCodeAt(0)};`);
  return `<!doctype html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover"><title>${name}</title></head><body><script>${code}</script>${tail}</body></html>\n`;
}

export async function ship(dir, file, title, scene) {
  const text = await pageOf(file, title, { scene }), out = join(dir, 'dist');
  mkdirSync(out, { recursive: true });
  writeFileSync(join(out, 'index.html'), text);
  return { path: 'dist/index.html', bytes: text.length };
}
