//! The WebAssembly module of an app's surfaces, for `gpu/surface/web` (LLP 1009 D17).
use super::super::world::{linked, Linked};
use super::*;
use exact_module_schema::local::rust;

/// The browser compiles the WGSL, so [`bake`] checks it alone.
pub(super) const TARGET: &str = "web";
const PACKAGE: &str = "exact-surface-module";
const WASM: &str = "wasm32-unknown-unknown";
/// The section that wasm-bindgen leaves for its tool.
const BINDGEN: &[u8] = b"__wasm_bindgen_unstable";

/// What the build made of the surfaces' crates.
#[derive(Clone, Debug)]
pub struct Module {
    /// `surface.wasm`, and the glue that wasm-bindgen writes for a crate that uses it.
    pub files: BTreeMap<String, Vec<u8>>,
    /// The files that it was built from.
    pub sources: BTreeSet<PathBuf>,
}

/// Links the surfaces' crates, in the order of `rows`.
pub fn module(root: &Path, app_dir: &Path, rows: &Rows, given: &Given) -> Result<Module> {
    let Linked {
        dirs,
        mut dependencies,
        engine,
        patches,
        lock,
    } = linked(root, app_dir, rows)?;
    let host = path_dependency(&engine.join("gpu/surface/web"));
    dependencies.insert("exact-web-surface".into(), host);
    let mut manifest = toml::toml! {
        [workspace]

        [package]
        name = PACKAGE
        version = "0.1.0"
        edition = "2021"
        publish = false

        [lib]
        path = "lib.rs"
        crate-type = ["cdylib"]

        [profile.release]
        opt-level = "s"
        panic = "abort"
        lto = true
        codegen-units = 1
        strip = true
    };
    manifest.insert("dependencies".into(), dependencies.into());
    if !patches.is_empty() {
        manifest.insert("patch".into(), patches.into());
    }
    let mut table = String::from("exact_web_surface::surface_table! {\n");
    for (name, path) in rows {
        writeln!(table, "    {name:?} => {path},").unwrap();
    }
    table.push_str("}\n");
    let out = app_dir.join("target/exact-web/surface");
    fs::create_dir_all(&out)?;
    let out = &out.canonicalize()?;
    let written = toml::to_string(&manifest).map_err(|e| e.to_string())?;
    for (file, text) in [("Cargo.toml", written), ("lib.rs", table)] {
        // Cargo links again after a write, also of the same text.
        if fs::read_to_string(out.join(file)).ok().as_ref() != Some(&text) {
            fs::write(out.join(file), text)?;
        }
    }
    if let Some(lock) = &lock {
        refresh_lock(lock, out)?;
    }
    bake(root, (rows, given), &dirs, lock.as_deref(), TARGET, out)?;
    let output = cargo(root)?
        .args(["build", "--release", "--target", WASM])
        .args([
            "--message-format=json-render-diagnostics",
            "--manifest-path",
        ])
        .arg(out.join("Cargo.toml"))
        .env("CARGO_TARGET_DIR", out.join("target"))
        .stderr(Stdio::inherit())
        .output()
        .map_err(|e| format!("cannot run cargo to build the app's surfaces: {e}"))?;
    reject_if!(!output.status.success() =>
        "The app's surfaces did not build for the web. Cargo's output is above. The Rust target is installed with: rustup target add {WASM}");
    let wasm = built(&output.stdout, PACKAGE, ".wasm")
        .ok_or_else(|| Failure::Internal("Cargo reported no module of the surfaces".into()))?;
    let record = fs::read_to_string(wasm.with_extension("d"))?;
    let sources = sources(&record).filter(|file| !file.starts_with(out));
    Ok(Module {
        files: files(out, &wasm)?,
        sources: sources.collect(),
    })
}

/// The files and folders that can repair the surfaces' crates: the crates, the local crates that
/// they take and those that the app puts in place of others. None if the app does not list one of
/// the surfaces' crates.
pub fn repairs(root: &Path, app_dir: &Path, rows: &Rows) -> BTreeSet<PathBuf> {
    let Ok(linked) = linked(root, app_dir, rows) else {
        return BTreeSet::new();
    };
    let patches = linked.patches.values().filter_map(toml::Value::as_table);
    let patches = patches.flat_map(|table| table.values());
    let patches = patches.filter_map(|patch| Some(PathBuf::from(patch.get("path")?.as_str()?)));
    rust::repairs(linked.dirs.into_values().chain(patches).collect())
}

fn files(out: &Path, wasm: &Path) -> Result<BTreeMap<String, Vec<u8>>> {
    let bytes = fs::read(wasm)?;
    let mut files = BTreeMap::new();
    if !bytes.windows(BINDGEN.len()).any(|part| part == BINDGEN) {
        files.insert("surface.wasm".into(), bytes);
        return Ok(files);
    }
    let glue = out.join("glue");
    if glue.exists() {
        fs::remove_dir_all(&glue)?;
    }
    let ran = Command::new("wasm-bindgen")
        .arg(wasm)
        .args(["--target", "bundler", "--no-typescript"])
        .args(["--out-name", "surface", "--out-dir"])
        .arg(&glue)
        .status();
    reject_if!(!ran.is_ok_and(|status| status.success()) =>
        "The app's surfaces use wasm-bindgen, whose tool did not run. Install it: cargo install --locked wasm-bindgen-cli --version {}",
        locked(&fs::read_to_string(out.join("Cargo.lock"))?));
    collect(&glue, &glue, &mut files)?;
    // The module that a bundler starts from. The worker starts the module itself.
    files.remove("surface.js");
    let bytes = files
        .remove("surface_bg.wasm")
        .ok_or("wasm-bindgen wrote no module")?;
    files.insert("surface.wasm".into(), bytes);
    Ok(files)
}

fn collect(root: &Path, dir: &Path, files: &mut BTreeMap<String, Vec<u8>>) -> Result<()> {
    for entry in fs::read_dir(dir)? {
        let path = entry?.path();
        if path.is_dir() {
            collect(root, &path, files)?;
            continue;
        }
        let parts = path.strip_prefix(root).expect("a file under root").iter();
        let parts: Vec<_> = parts.map(|part| part.to_string_lossy()).collect();
        files.insert(parts.join("/"), fs::read(&path)?);
    }
    Ok(())
}

/// The version of wasm-bindgen in a `Cargo.lock`, which its tool must have too.
fn locked(lock: &str) -> String {
    let lock: toml::Value = toml::from_str(lock).unwrap_or_else(|_| toml::Table::new().into());
    let packages = lock.get("package").and_then(toml::Value::as_array);
    packages
        .into_iter()
        .flatten()
        .find(|package| package["name"].as_str() == Some("wasm-bindgen"))
        .and_then(|package| package["version"].as_str())
        .unwrap_or("<the one in Cargo.lock>")
        .into()
}

#[cfg(test)]
mod tests {
    #[test]
    fn the_tool_is_named_by_the_version_that_the_app_locked() {
        let lock = "[[package]]\nname = \"wasm-bindgen\"\nversion = \"0.2.127\"\n";
        assert_eq!(super::locked(lock), "0.2.127");
    }
}
