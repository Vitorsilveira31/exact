// Static policy scanner for LLP 1229 D1/D2 (`1229/no-in-process-native-patching`):
// Refuses direct `libloading`/`dlopen`/`dlopen2` Cargo dependencies, `crate-type = ["dylib"]`
// app/game reload crates, and non-allowlisted `dlopen` / native hot-patching hooks in non-test
// sources under `host/`, `data/`, `cli/`, and `game/`.
// Three files may load a library: two take one that the build made for the installed app, with its
// provider or its surfaces, and the third takes a library of the system.
import { existsSync, readdirSync, readFileSync } from 'node:fs';
import { join, relative, resolve } from 'node:path';

/**
 * Exact verified allowlist for OS-libc `bun:ffi` `dlopen` calls (e.g. `flock`, `renamex_np`,
 * `renameat2`). Each entry is still verified to load ONLY OS libc names, never user libraries.
 */
export const OS_LIBC_DLOPEN_ALLOWLIST = new Set();

/** Loads an app's own provider, which is no reload while the file holds `PROVIDER_LIBRARY_RULES`. */
export const PROVIDER_LIBRARY = 'host/linux/src/providers/library.rs';
const LOADERS = /\b(?:dlopen|dlmopen|LoadLibrary\w*)\s*\(/g;
const PROVIDER_LIBRARY_RULES = [
  ['second-library-load', 'loads a library in more than one place, or not only once for a provider', code => {
    const calls = system => (system.match(LOADERS) ?? []).length - (system.match(/\bfn (?:dlopen|LoadLibraryExW)\s*\(/g) ?? []).length;
    const systems = code.split('#[cfg(windows)]');
    return systems.length === 2 && systems.every(system => calls(system) === 1) &&
      !FORBIDDEN_CRATES.test(code) && (code.match(/\bentry\(&/g) ?? []).length === 1 &&
      /if self\.module\.is_none\(\) \{\s*let entry = entry\(&self\.path\)/.test(code);
  }],
  ['library-unload', 'unloads a library, so another build could take its place', code => !/\b(?:dlclose|FreeLibrary\w*)\b/.test(code)],
  ['library-path', 'takes the library from another place than the folder of the program', code =>
    (code.match(/\bLibrary::new\(/g) ?? []).length === 1 &&
      /let program = std::env::current_exe\(\)[^;]*;\s*let path = program\.with_file_name\(file\);\s*Self::linked\(bytes, move \|\| Box::new\(Library::new\(path, build, window\)\)\)/.test(code)],
];

/** Opens the system's WebKitGTK for an `iframe`, while the file holds `SYSTEM_LIBRARY_RULES`. */
export const SYSTEM_LIBRARY = 'host/linux/src/desktop/reader/webkit.rs';
const SYSTEM_LIBRARY_MANIFEST = 'host/linux/Cargo.toml';
const SYSTEM_LIBRARY_RULES = [
  ['second-library-load', 'loads a library in more than one place', code =>
    (code.match(FORBIDDEN_CRATES_ANYWHERE) ?? []).length === 2 && /\blibloading::Library::new\(name\)/.test(code) &&
      /\blibloading::Error\b/.test(code) && !code.match(LOADERS)],
  ['library-unload', 'can unload the library, so another build could take its place', code => /\bstd::mem::forget\(library\);/.test(code)],
  ['library-path', 'takes a name that the program does not hold as a constant', code =>
    (code.match(/\bfn open\(/g) ?? []).length === 1 && /\bfn open\(name: &'static str\)/.test(code)],
];

/** Loads the surfaces of an app, which is no reload while the file holds `SURFACE_LIBRARY_RULES`. */
export const SURFACE_LIBRARY = 'host/linux/src/desktop/surface/library.rs';
const SURFACE_LIBRARY_RULES = [
  ['second-library-load', 'loads a library in more than one place', code =>
    // One declaration and one call per platform.
    (code.match(LOADERS) ?? []).length === 4 && /\bfn dlopen\(/.test(code) &&
      /\bfn LoadLibraryExW\(/.test(code) && !code.match(FORBIDDEN_CRATES_ANYWHERE)],
  PROVIDER_LIBRARY_RULES[1],
  ['library-path', 'takes another file than the one that its caller has checked', code =>
    (code.match(/\bLibrary::open\(/g) ?? []).length === 1 &&
      /#\[cfg\(windows\)\]\s*fn open\(file: &Path\)/.test(code) &&
      code.includes('let path: Vec<_> = file.as_os_str().encode_wide().chain([0]).collect();') &&
      code.includes('LoadLibraryExW(path.as_ptr(), ptr::null_mut(), LOAD_LIBRARY_SEARCH_SYSTEM32)') &&
      /#\[cfg\(not\(windows\)\)\]\s*fn open\(file: &Path\)[^{]*\{\s*let path = CString::new\(file\.[^;]*;[\s\S]*\bdlopen\(path\.as_ptr\(\)/.test(code) &&
      /pub fn open\(file: &Path, [^)]*\)[^{]*\{\s*let library = Library::open\(file\)/.test(code)],
];
const LOADED_LIBRARIES = new Map([
  [PROVIDER_LIBRARY, PROVIDER_LIBRARY_RULES],
  [SYSTEM_LIBRARY, SYSTEM_LIBRARY_RULES],
  [SURFACE_LIBRARY, SURFACE_LIBRARY_RULES],
]);

const ALLOWED_OS_LIBC_NAMES = /(?:libSystem\.B\.dylib|libc\.so\.6|kernel32\.dll|process\.platform)/;
const SCAN_DIRS = ['host', 'data', 'cli', 'game'];
const SKIP_DIRS = new Set(['target', 'node_modules', '.git', 'dist', 'dist-kept', 'tests', 'benches', 'examples', 'trials', 'fixtures']);
const FORBIDDEN_CARGO_DEPS = /^\s*(libloading|dlopen|dlopen2)\s*=/m;
const FORBIDDEN_DYLIB_CRATE_TYPE = /^\s*crate-type\s*=\s*\[[^\]]*["']dylib["'][^\]]*\]/m;
const FORBIDDEN_CRATES = /\b(?:libloading::|dlopen2::)/;
const FORBIDDEN_CRATES_ANYWHERE = /\b(?:libloading|dlopen2)\b/g;
const FORBIDDEN_SOURCE_CALLS = /\b(?:libloading::|dlopen2::|libc::dlopen\b|dlopen\s*\()/;

function walk(root, dir, out = []) {
  if (!existsSync(dir)) return out;
  for (const entry of readdirSync(dir, { withFileTypes: true })) {
    const full = join(dir, entry.name);
    if (entry.isSymbolicLink()) continue;
    if (entry.isDirectory()) {
      if (SKIP_DIRS.has(entry.name)) continue;
      walk(root, full, out);
    } else if (entry.isFile()) {
      out.push(full);
    }
  }
  return out;
}

/** Scans a single Cargo.toml manifest text for forbidden dynamic-reload dependencies or crate types. */
export function scanCargoManifestText(relPath, text) {
  const violations = [];
  // Strip [dev-dependencies] sections since test harnesses are excluded.
  const withoutDev = text.replace(
    /^\[(?:dev-dependencies|target\.[^\]]+\.dev-dependencies)\][\s\S]*?(?=^\[|$(?![\s\S]))/gm,
    '',
  );
  const depMatch = withoutDev.match(FORBIDDEN_CARGO_DEPS);
  const system = relPath === SYSTEM_LIBRARY_MANIFEST && depMatch?.[1] === 'libloading';
  if (depMatch && !system) {
    violations.push({
      file: relPath,
      kind: 'forbidden-dep',
      detail: `direct native dynamic-loader dependency \`${depMatch[1]}\` is refused by LLP 1229 D1/D2`,
    });
  }
  if (FORBIDDEN_DYLIB_CRATE_TYPE.test(withoutDev)) {
    violations.push({
      file: relPath,
      kind: 'forbidden-dylib-crate',
      detail: 'crate-type = ["dylib"] is refused for app/game hosts by LLP 1229 D1/D2',
    });
  }
  return violations;
}

/** Scans a single non-test source file for forbidden `dlopen` / `libloading` patching hooks. */
export function scanSourceText(relPath, text) {
  const rules = LOADED_LIBRARIES.get(relPath);
  if (rules) {
    const code = text.replace(/^\s*\/\/.*$/gm, '');
    return rules.filter(([, , holds]) => !holds(code)).map(([kind, problem]) => ({
      file: relPath,
      kind,
      detail: `${relPath} ${problem}, which LLP 1229 D2 refuses`,
    }));
  }
  if (!FORBIDDEN_SOURCE_CALLS.test(text)) return [];
  if (OS_LIBC_DLOPEN_ALLOWLIST.has(relPath)) {
    // Allowlisted OS-libc callers must only reference OS libc symbols, never user libraries.
    const lines = text.split('\n');
    const bad = [];
    lines.forEach((line, idx) => {
      if (/\bdlopen\s*\(/.test(line) && !ALLOWED_OS_LIBC_NAMES.test(line) && !/dlopen\s*\(\s*lib\b/.test(line)) {
        bad.push({
          file: relPath,
          line: idx + 1,
          kind: 'non-libc-dlopen',
          detail: `allowlisted file ${relPath} called dlopen with a non-OS-libc target`,
        });
      }
    });
    return bad;
  }
  const lines = text.split('\n');
  const violations = [];
  lines.forEach((line, idx) => {
    const trimmed = line.trim();
    if (trimmed.startsWith('//') || trimmed.startsWith('*')) return;
    if (FORBIDDEN_SOURCE_CALLS.test(line)) {
      violations.push({
        file: relPath,
        line: idx + 1,
        kind: 'forbidden-dlopen',
        detail: `in-process native dynamic loading (\`${trimmed.slice(0, 80)}\`) is refused by LLP 1229 D1/D2`,
      });
    }
  });
  return violations;
}

/** Scans `repoRoot` against `1229/no-in-process-native-patching`. */
export function scanRepoReloadPolicy(repoRoot) {
  const root = resolve(repoRoot);
  const violations = [];
  let manifestsScanned = 0;
  let sourcesScanned = 0;

  const rootCargo = join(root, 'Cargo.toml');
  if (existsSync(rootCargo)) {
    manifestsScanned += 1;
    violations.push(...scanCargoManifestText('Cargo.toml', readFileSync(rootCargo, 'utf8')));
  }

  for (const sub of SCAN_DIRS) {
    for (const full of walk(root, join(root, sub))) {
      const rel = relative(root, full).split('\\').join('/');
      if (rel.endsWith('/Cargo.toml') || rel === 'Cargo.toml') {
        manifestsScanned += 1;
        violations.push(...scanCargoManifestText(rel, readFileSync(full, 'utf8')));
      } else if (
        (rel.endsWith('.rs') || rel.endsWith('.mjs') || rel.endsWith('.js')) &&
        !rel.includes('/tests/') &&
        !rel.endsWith('_tests.rs') &&
        !rel.endsWith('.test.mjs') &&
        rel !== 'game/dev/policy.mjs'
      ) {
        sourcesScanned += 1;
        violations.push(...scanSourceText(rel, readFileSync(full, 'utf8')));
      }
    }
  }

  return { ok: violations.length === 0, manifestsScanned, sourcesScanned, violations };
}
