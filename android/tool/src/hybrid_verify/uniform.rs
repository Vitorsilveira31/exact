//! What the uniform renderer adds to a hybrid APK, and that no other APK has it
//! (LLP 1172.023.007 D16).

use super::{check_host_library, HashMap, HybridTools, Result};
use contract::Manifest;

pub(crate) const LIB: &str = "lib/arm64-v8a/libexact_uniform.so";
pub(crate) const CLASS: &str = "UniformNative";
pub(crate) const METHODS: [&str; 22] = [
    "apply", "close", "drawings", "end", "face", "font", "forget", "gone", "letGo", "letter",
    "missing", "open", "picture", "refresh", "rest", "scroll", "shown", "still", "tile", "wanted",
    "whole", "window",
];

/// Whether app.json names the renderer.
pub(crate) fn draws(manifest: &Manifest) -> bool {
    manifest.json["renderer"] == "uniform"
}

/// `manifest` is None where the APK is checked without the app's folder.
pub(crate) fn check(
    manifest: Option<&Manifest>,
    entries: &HashMap<&str, &[u8]>,
    tools: &dyn HybridTools,
) -> Result<()> {
    let library = entries.get(LIB);
    if let Some(manifest) = manifest {
        reject_if!(library.is_some() != draws(manifest) =>
            "{LIB} disagrees with the renderer in app.json. Rebuild the APK.");
    }
    match library {
        Some(library) => check_host_library(LIB, &[(CLASS, &METHODS)], library, tools),
        None => Ok(()),
    }
}
