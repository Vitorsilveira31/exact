//! The WebAssembly module that a worker of the page runs for a provider written in Rust
//! (LLP 1172.008.003 D3).
use super::build::{self, Provider};
use crate::{codegen, local, ModuleSchema, Target};
use std::{collections::BTreeSet, fs, path::Path};

const WASM: &str = include_str!("../../../../rust-runtime/wasm.rs");
const TARGET: &str = "wasm32-unknown-unknown";
/// WebAssembly memory does not shrink, and this one lasts as long as the session.
pub const MEMORY: u64 = 256 << 20;
/// The import by which a script in `web/` runs the Rust provider of its module.
pub const IMPORT: &str = "exact:rust";

const ENTRY: &str = r#"#[allow(dead_code)]
mod api;
#[path = "ModuleSource"]
mod implementation;
mod json;
#[allow(dead_code)]
mod module;
mod wasm;

thread_local! {
    static SESSION: std::cell::RefCell<wasm::Session<api::Provider>> =
        const { std::cell::RefCell::new(wasm::Session::new()) };
}

#[unsafe(no_mangle)]
extern "C" fn exact_input(length: usize) -> *mut u8 {
    SESSION.with_borrow_mut(|session| session.input(length))
}

#[unsafe(no_mangle)]
extern "C" fn exact_call(name: usize) -> bool {
    SESSION.with_borrow_mut(|session| session.call(name))
}

#[unsafe(no_mangle)]
extern "C" fn exact_output() -> *const u8 {
    wasm::output().0
}

#[unsafe(no_mangle)]
extern "C" fn exact_output_length() -> usize {
    wasm::output().1
}
"#;

/// Whether a script in `web/` of the module under `root` names [`IMPORT`].
pub fn imported(root: &Path) -> Result<bool, String> {
    let mut files = BTreeSet::new();
    let folder = root.join(Target::Web.as_str());
    if root.join(super::ENTRY).is_file() && folder.is_dir() {
        super::tree(&folder, &mut files, 0, &super::generated)?;
    }
    for file in files.iter().filter(|file| file.is_file()) {
        let bytes = fs::read(file).map_err(|e| format!("{}: {e}", file.display()))?;
        if String::from_utf8_lossy(&bytes).contains(IMPORT) {
            return Ok(true);
        }
    }
    Ok(false)
}

/// Compile the provider of `app` that `schema` declares. `cache` belongs to the app.
pub fn build(schema: &ModuleSchema, app: &Path, cache: &Path) -> Result<Vec<u8>, String> {
    let slug = local::slug(&schema.package_id)?;
    let api = codegen::generate_rust_provider(schema, Target::Web)
        .map_err(|error| format!("{error}. Answer it in modules/{slug}/web/ without {IMPORT}"))?;
    let module = app.join("modules").join(slug);
    let provider = Provider::new(module.join("rust"), super::inputs(&module)?)?;
    let built = provider.build(&build::Library {
        // Not the slug alone, because Cargo's folder beside this one is `target`.
        stage: &cache.join(format!("{}{slug}", super::desktop::PREFIX)),
        target: TARGET,
        kind: "cdylib",
        entry: ENTRY,
        sources: &[
            ("api.rs", &api),
            ("json.rs", build::JSON),
            ("later.rs", build::LATER),
            ("module.rs", build::MODULE),
            ("wasm.rs", WASM),
        ],
        variables: &[
            ("CARGO_PROFILE_RELEASE_STRIP", "symbols".as_ref()),
            ("CARGO_PROFILE_RELEASE_LTO", "fat".as_ref()),
            ("CARGO_PROFILE_RELEASE_CODEGEN_UNITS", "1".as_ref()),
        ],
        arguments: &[
            format!("-Clink-arg=--max-memory={MEMORY}"),
            "--cfg".into(),
            "exact_web".into(),
        ],
    })?;
    fs::read(&built).map_err(|e| format!("{}: {e}", built.display()))
}
