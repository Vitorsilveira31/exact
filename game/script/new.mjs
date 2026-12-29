// Makes a script game's folder: the starter, and the kit that runs it with no engine checkout, compiler or install.
import { chmodSync, constants, cpSync, existsSync, mkdirSync, readdirSync, readFileSync, statSync, writeFileSync } from 'node:fs';
import { createRequire } from 'node:module';
import { basename, dirname, join } from 'node:path';

const HERE = import.meta.dir, STAGE = ['host.mjs', 'worker.mjs', 'fixture.wasm', 'stock.bin'];
const refuse = (what, fix) => { throw Error(`${what}; fix: ${fix}`); };

/** The engine's files that the 3D stage may be built from: a change in one makes the stage old. */
export function stageSources(root) {
  const listed = Bun.spawnSync(['git', 'ls-files', '-z', '--cached', '--others', '--exclude-standard', '--', ':(glob)game/**/src/**', ':(glob)game/web/*.*', 'game/script/stage', 'game/Cargo.lock', 'gpu/device'], { cwd: root });
  if (listed.exitCode !== 0) refuse(`${root} is no Git checkout of the engine`, 'make the game from one');
  return listed.stdout.toString().split('\0').filter(name => name && !/^game\/(starter|fixtures|trials|bench)\//.test(name) && existsSync(join(root, name)));
}

/** Builds the 3D stage where this checkout has none newer than its sources. */
function stage() {
  const at = join(HERE, 'stage/web/dist'), root = join(HERE, '../..'), made = file => statSync(file).mtimeMs;
  if (STAGE.every(name => existsSync(join(at, name))) && Math.min(...STAGE.map(name => made(join(at, name)))) >= Math.max(...stageSources(root).map(name => made(join(root, name))))) return at;
  console.log('building the 3D stage, once for each change of the engine');
  const run = (...command) => { const child = Bun.spawnSync(command, { cwd: root, stdout: 'pipe', stderr: 'inherit' }); if (child.exitCode !== 0) refuse('the 3D stage did not build', `run ${command.join(' ')} in the engine and read what it says`); return child.stdout; };
  run('bun', 'game/web/build.mjs', '--game', 'stage', '--toolchain', 'stable');
  writeFileSync(join(at, 'stock.bin'), run('cargo', 'run', '-q', '--release', '--manifest-path', 'game/Cargo.toml', '-p', 'exact-game-stage', '--example', 'stock'));
  return at;
}

/** Writes the kit: the tool and the page's three modules, each bundled whole, with the stage and the CPU canvas beside them. */
export async function kit(to) {
  const dist = stage(), canvas = dirname(createRequire(import.meta.url).resolve('@napi-rs/canvas/package.json')), copy = (from, name) => cpSync(from, join(to, name), { recursive: true, dereference: true, mode: constants.COPYFILE_FICLONE });
  mkdirSync(to, { recursive: true });
  for (const [names, target] of [[['tool.mjs'], 'bun'], [['page.mjs', 'runtime.mjs', 'stand.mjs'], 'browser']]) for (const name of names) {
    const built = await Bun.build({ entrypoints: [join(HERE, name)], target, minify: true, external: ['@napi-rs/canvas'] });
    writeFileSync(join(to, name), await built.outputs[0].text());
  }
  for (const name of STAGE) copy(join(dist, name), `stage/web/dist/${name}`);
  for (const name of readdirSync(dirname(canvas)).filter(name => name.startsWith('canvas'))) copy(join(dirname(canvas), name), `node_modules/@napi-rs/${name}`);
  // The canvas is this machine's. Another kind of machine gets its own from this.
  writeFileSync(join(to, 'package.json'), `${JSON.stringify({ private: true, dependencies: { '@napi-rs/canvas': JSON.parse(readFileSync(join(canvas, 'package.json'), 'utf8')).version } })}\n`);
  return to;
}

/** Makes the game, and returns the files it wrote. */
export async function make(dir) {
  const name = basename(dir);
  if (!/^[a-z][a-z0-9-]*$/.test(name)) refuse(`${JSON.stringify(name)} cannot name a game`, 'name the folder in lowercase letters, digits and hyphens, such as night-heron');
  if (existsSync(dir) && readdirSync(dir).length) refuse(`${dir} exists and is not empty`, 'name a folder that does not exist yet');
  mkdirSync(dir, { recursive: true });
  await kit(join(dir, '.engine'));
  const from = join(HERE, 'starter'), wrote = readdirSync(from);
  for (const file of wrote) { writeFileSync(join(dir, file), readFileSync(join(from, file))); chmodSync(join(dir, file), statSync(join(from, file)).mode & 0o777); }
  return { name, dir, wrote: [...wrote, '.engine'].sort() };
}
