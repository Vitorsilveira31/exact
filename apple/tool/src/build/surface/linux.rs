//! The library that a Linux or Windows window loads for an app's surfaces (LLP 1231.000 D11). Its crate
//! links the same rows as the world table of an Apple app.
use super::super::world::{linked, Linked};
use super::*;

const PACKAGE: &str = "exact-surface-library";

/// Bakes the shaders of the app's surfaces and links their crates under `out`. Answers the
/// library, and the files of those crates that it was built from.
pub fn library(
    root: &Path,
    app_dir: &Path,
    rows: &Rows,
    given: &Given,
    out: &Path,
) -> Result<(PathBuf, BTreeSet<PathBuf>)> {
    let Linked {
        dirs,
        mut dependencies,
        engine,
        patches,
        lock,
    } = linked(root, app_dir, rows)?;
    let host = path_dependency(&engine.join("game/surface/linux"));
    dependencies.insert("exact-linux-surface".into(), host);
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
        overflow-checks = true
        panic = "unwind"
        codegen-units = 1
        strip = "debuginfo"
    };
    manifest.insert("dependencies".into(), dependencies.into());
    if !patches.is_empty() {
        manifest.insert("patch".into(), patches.into());
    }
    let mut table = String::from("exact_linux_surface::surface_table! {\n");
    for (index, (name, path)) in rows.iter().enumerate() {
        let file = shader_file(index);
        writeln!(table, "    {name:?} => {path} => include_bytes!({file:?}),").unwrap();
    }
    table.push_str("}\n");
    fs::create_dir_all(out)?;
    let out = &out.canonicalize()?;
    let written = toml::to_string(&manifest).map_err(|e| e.to_string())?;
    fs::write(out.join("Cargo.toml"), written)?;
    fs::write(out.join("lib.rs"), table)?;
    if let Some(lock) = &lock {
        refresh_lock(lock, out)?;
    }
    exact_surface_build::bake(
        root,
        (rows, &given.calls),
        &dirs,
        lock.as_deref(),
        Target::Vulkan,
        (out, &out.join("bake-target")),
    )?;
    let flags = crate::build::world::world_audit::merged_encoded_rustflags(
        std::env::var("CARGO_ENCODED_RUSTFLAGS").ok().as_deref(),
        std::env::var("RUSTFLAGS").ok().as_deref(),
        &["--cfg=exact_baked_shaders"],
    );
    let output = cargo(root)?
        .args(["build", "--release"])
        .args([
            "--message-format=json-render-diagnostics",
            "--manifest-path",
        ])
        .arg(out.join("Cargo.toml"))
        .env("CARGO_TARGET_DIR", out.join("target"))
        .env_remove("CARGO_BUILD_TARGET")
        .env("CARGO_ENCODED_RUSTFLAGS", flags)
        .stderr(Stdio::inherit())
        .output()
        .map_err(|e| format!("cannot run cargo to build the app's surfaces: {e}"))?;
    reject_if!(!output.status.success() =>
        "The app's surfaces did not build for this computer. Cargo's output is above.");
    let extension = if cfg!(windows) { ".dll" } else { ".so" };
    let library = built(&output.stdout, PACKAGE, extension)
        .ok_or_else(|| Failure::Internal("Cargo reported no library of the surfaces".into()))?;
    let inputs = fs::read_to_string(library.with_extension("d"))?;
    let inputs = sources(&inputs).filter(|file| !file.starts_with(out));
    Ok((library, inputs.collect()))
}
