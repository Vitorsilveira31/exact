//! The provider script of a module written in Rust, and the module that its worker runs
//! (LLP 1172.008.003 D3).
use super::{local::provider_api, *};
use exact_module_schema::{local, local::rust::web, ModuleSchema};
use sha2::{Digest, Sha256};
use wasmparser::{Parser, Payload, Validator};

const WORKER: &str = include_str!("rust-worker.js");
const PROVIDER: &str = include_str!("rust-provider.js");

/// The module's published path and bytes, and the source of the script that opens it.
pub(super) fn provider(
    schema: &ModuleSchema,
    slug: &str,
    app: &Path,
) -> Result<((String, Vec<u8>), String), String> {
    // Beside the folders of the other hosts' providers.
    let module = web::build(schema, app, &app.join("target/exact-web/modules/rust"))?;
    check(&module).map_err(|why| format!("modules/{slug}/{}: {why}", local::rust::ENTRY))?;
    let file = format!("exact-pkg/local/{slug}/{:x}.wasm", Sha256::digest(&module));
    let api = provider_api(schema);
    let ops = api["ops"].as_object().ok_or("missing operations")?;
    let results: BTreeMap<_, _> = ops.iter().map(|(name, op)| (name, &op[1])).collect();
    let source = format!(
        "const label = {}, worker = {}, file = {}, integrity = \"sha256-{}\", types = {}, results = {};\n{PROVIDER}",
        quote(&schema.package_id),
        quote(WORKER),
        quote(&file),
        crate::chunk_api::inline_digest(&module),
        api["types"],
        serde_json::json!(results),
    );
    Ok(((file, module), source))
}

/// The worker gives the module nothing, so a module that asks for something cannot start.
pub(crate) fn check(module: &[u8]) -> Result<(), String> {
    Validator::new()
        .validate_all(module)
        .map_err(|e| format!("Rust built an invalid WebAssembly module: {e}"))?;
    let mut memories = 0;
    for payload in Parser::new(0).parse_all(module) {
        match payload.map_err(|e| e.to_string())? {
            Payload::ImportSection(imports) => {
                let names = imports.into_iter().map(|import| {
                    let import = import.map_err(|e| e.to_string())?;
                    Ok(format!("{}.{}", import.module, import.name))
                });
                let names = names.collect::<Result<Vec<_>, String>>()?;
                if !names.is_empty() {
                    return Err(format!(
                        "the module imports {}, which only a JavaScript binding provides. Turn off the crate feature that uses it, such as `js`",
                        names.join(", ")
                    ));
                }
            }
            Payload::StartSection { .. } => {
                return Err("the module has a start function".into());
            }
            Payload::MemorySection(section) => {
                for memory in section {
                    let memory = memory.map_err(|e| e.to_string())?;
                    memories += 1;
                    let limit = web::MEMORY / 65_536;
                    if memory.shared
                        || memory.memory64
                        || memory.maximum.is_none_or(|most| most > limit)
                    {
                        return Err(format!(
                            "the module needs one private 32-bit memory of at most {} MiB",
                            web::MEMORY >> 20
                        ));
                    }
                }
            }
            _ => {}
        }
    }
    if memories != 1 {
        return Err(format!("the module has {memories} memories and needs one"));
    }
    Ok(())
}

#[cfg(test)]
#[path = "rust_tests.rs"]
mod tests;
