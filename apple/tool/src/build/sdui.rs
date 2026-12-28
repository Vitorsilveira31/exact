use super::*;
use std::process::Command;

pub(super) fn bridge_include(root: &Path) -> String {
    format!(
        "#include \"{}\"\n",
        root.join("sdui/include/exact_sdui.h").display()
    )
}

pub(super) fn swift_source(root: &Path) -> PathBuf {
    root.join("sdui/apple/SduiBridge.swift")
}

pub(super) fn tree_view_swift_source(root: &Path) -> PathBuf {
    root.join("sdui/apple/ExactSduiTreeView.swift")
}

/// Builds `libexact_sdui_host.a` for the requested Apple target triple into an
/// isolated target directory under `out_dir` (never touching shared `target/`).
pub(super) fn build_archive(root: &Path, target: &str, out_dir: &Path) -> Result<PathBuf> {
    let manifest = root.join("Cargo.toml");
    let output = Command::new("cargo")
        .args([
            "rustc",
            "--locked",
            "--manifest-path",
            &manifest.display().to_string(),
            "-p",
            "exact-sdui-host",
            "--release",
            "--lib",
            "--crate-type",
            "staticlib",
            "--target",
            target,
            "--message-format=json",
        ])
        .env("CARGO_TARGET_DIR", out_dir.join("sdui-target"))
        .stderr(std::process::Stdio::inherit())
        .output()
        .map_err(|e| format!("failed to spawn cargo for exact-sdui-host: {e}"))?;
    reject_if!(!output.status.success() =>
        "exact-sdui-host staticlib build failed for target {target}");
    let messages = String::from_utf8_lossy(&output.stdout);
    let archive = core_product::archives(&messages, "exact_sdui_host").next();
    archive.ok_or_else(|| "Cargo did not report the exact-sdui-host staticlib archive".into())
}

pub(super) fn attach(root: &Path, enabled: bool, bridge: &mut String, sources: &mut Vec<PathBuf>) {
    if enabled {
        *bridge += &bridge_include(root);
        sources.push(swift_source(root));
        sources.push(tree_view_swift_source(root));
    }
}

pub(super) fn link_if_selected(
    root: &Path,
    enabled: bool,
    simulator: bool,
    out_dir: &Path,
    args: &mut Vec<String>,
) -> Result<()> {
    return_if!(!enabled => Ok(()));
    let rust_target = catalogue::target(simulator);
    let archive = build_archive(root, rust_target, out_dir)?;
    args.push(archive.display().to_string());
    args.extend(strings(&["-framework", "WebKit"]));
    Ok(())
}

#[cfg(test)]
#[path = "sdui_tests.rs"]
mod tests;
