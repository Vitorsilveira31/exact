//! Compile a program of its own for an app with native modules (LLP 1271.008).
use crate::ops::providers::{quoted, sdk_identity, Sdk, Stage};
use exact_module_schema::{codegen, local, Target};
use exact_plan::Plan;
use exact_windows_api as api;
use sha2::{Digest, Sha256};
use std::{
    path::{Path, PathBuf},
    process::Command,
};

/// The program's name in a build's report.
pub(super) const PROGRAM: &str = "exact-windows-provider";

/// Names the C compiler that the interpreter of app.ts needs.
const CLANG: &str = "CC_x86_64_pc_windows_msvc";

/// Where the C++ compiler and the linker come from.
pub(in crate::ops) const CPP: &str = "\"Desktop development with C++\" from https://visualstudio.microsoft.com/visual-cpp-build-tools/";

const PACKAGE: &str = r#"
pub mod api;
mod implementation;
use exact_windows_app::modules::Package;
pub fn package() -> Result<Package, String> {
    Package::linked(include_bytes!("schema.json"), || Box::new(api::Provider::default()))
}
"#;

const IMAGE: &str = "src/clipboard.json";

const MANIFEST: &str = r#"
[workspace]
resolver = "2"

[package]
name = "exact-windows-provider"
version = "0.1.0"
edition = "2021"
publish = false
build = BUILDPATH

[dependencies]
exact-windows-app = { path = HOSTPATH, features = ["modules", RUNNER] }

[profile.dev]
debug = 0
panic = "unwind"
incremental = false

[profile.dev.package."*"]
opt-level = 2

[profile.release]
opt-level = 3
lto = "thin"
codegen-units = 1
panic = "unwind"
strip = true
"#;

/// Read the app's providers without compiling them, and name them in its package.
pub(super) fn collect(
    root: &Path,
    plan: &Plan,
    app: &mut api::App,
) -> Result<Option<Stage>, String> {
    // A page can link a module's view and call none of its functions.
    if plan.modules.is_empty() && plan.views.is_empty() && plan.surfaces.is_empty() {
        return Ok(None);
    }
    let mut stage = Stage::default();
    if !plan.modules.is_empty() || !plan.views.is_empty() {
        for id in local::provider_ids(plan) {
            if local::provider_interface(id) == local::clipboard::PACKAGE_ID {
                let schema = local::clipboard_provider(
                    plan,
                    id,
                    exact_pkg_clipboard::schema(),
                    Target::Windows,
                )?;
                schema.validate().map_err(|errors| errors[0].to_string())?;
                stage.files.insert(
                    IMAGE.into(),
                    serde_json::to_vec(&schema).map_err(|e| e.to_string())?,
                );
            }
        }
        let release = local::inspect(root, plan, Target::Windows)?;
        for (id, digest) in &release.implementations {
            let schema = local::load(root, id, Target::Windows)?;
            let host = "exact_windows_app::modules";
            if stage.load(&schema, Target::Windows, digest, host)? {
                continue;
            }
            let api = codegen::generate_windows(&schema)?;
            stage.add(root, &schema, Target::Windows, (PACKAGE, api))?;
        }
    }
    let digest = stage.identity(&app.id);
    app.providers = Some(digest.iter().map(|b| format!("{b:02x}")).collect());
    Ok(Some(stage))
}

/// Cargo, once everything that compiles a program of this kind is here.
pub(super) fn cargo(runner: api::Runner) -> Result<PathBuf, String> {
    let cargo = crate::ops::release::windows::cargo_path();
    let mut missing = Vec::new();
    if cargo.is_none() {
        missing.push("Rust from https://rustup.rs");
    }
    if !linker() {
        missing.push(CPP);
    }
    let clang = || {
        let compiler = std::env::var_os(CLANG)?;
        let asked = Command::new(compiler).arg("--version").output().ok()?;
        asked.status.success().then_some(())
    };
    if runner >= api::Runner::Script && clang().is_none() {
        missing.push("LLVM's clang-cl for app.ts, with CC_x86_64_pc_windows_msvc=clang-cl set");
    }
    let cargo = cargo.filter(|_| missing.is_empty()).ok_or_else(|| {
        format!(
            "An app with native modules or surfaces is compiled on this computer. Install {}, then open a new terminal.",
            missing.join(" and ")
        )
    })?;
    source()?;
    Ok(cargo)
}

/// Whether Visual Studio or its build tools have the C++ compiler and linker.
pub(in crate::ops) fn linker() -> bool {
    // A developer prompt or a toolchain without an installer sets these.
    let set = |name| std::env::var_os(name).is_some();
    if !cfg!(windows) || set("VCINSTALLDIR") || set("LIB") {
        return true;
    }
    // Visual Studio's installer keeps this program at one address.
    let Some(programs) = std::env::var_os("ProgramFiles(x86)") else {
        return false;
    };
    let query = Path::new(&programs).join("Microsoft Visual Studio/Installer/vswhere.exe");
    let found = Command::new(query)
        .args(["-products", "*", "-property", "installationPath"])
        .args([
            "-requires",
            "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
        ])
        .output();
    found.is_ok_and(|found| found.status.success() && !found.stdout.is_empty())
}

/// The host's source: `windows-sdk` beside `exact`, or the checkout that built `exact`.
fn source() -> Result<PathBuf, String> {
    let installed = std::env::current_exe()
        .map_err(|e| e.to_string())?
        .with_file_name("windows-sdk");
    let sources = [installed.clone(), contract::root::checkout()];
    let whole = |source: &PathBuf| {
        let files = ["Cargo.lock", "host/windows/app/Cargo.toml"];
        files.iter().all(|file| source.join(file).is_file())
    };
    sources.into_iter().find(whole).ok_or_else(|| format!(
        "Native modules and surfaces need the source of the Windows host. Put the Exact source of this version in {}.",
        installed.display()
    ))
}

/// The key of the builds that used `source`. Cargo compares the files of a checkout itself.
fn key(source: &Path) -> Result<[u8; 32], String> {
    if source == contract::root::checkout() {
        return Ok(Sha256::digest(source.as_os_str().as_encoded_bytes()).into());
    }
    sdk_identity(source).map_err(|e| format!("{}: {e}", source.display()))
}

/// Cargo can add 160 characters below the module directory for an MSVC import
/// library or an rlib. The linker still refuses a path of 260 UTF-16 units.
fn module_builds(
    root: &Path,
    local: Option<&Path>,
) -> std::io::Result<(PathBuf, Option<std::fs::File>)> {
    let modules = root.join("target/exact-windows/modules");
    let units = |path: &Path| path.to_string_lossy().encode_utf16().count();
    let length = units(&modules);
    if length + 160 >= 260 {
        if let Some(local) = local.filter(|path| path.is_absolute()) {
            let cache = local.join("exact/windows");
            // A leased workspace adds a separator and 16 digits of the app's key.
            if units(&cache) + 17 < length {
                let key = Sha256::digest(root.as_os_str().as_encoded_bytes());
                let (path, lease) = exact_native_cache::workspace(&cache, key.into(), 4)?;
                return Ok((path, Some(lease)));
            }
        }
    }
    Ok((modules, None))
}

fn digest(path: &Path) -> Result<[u8; 32], String> {
    let mut library = std::fs::File::open(path).map_err(|e| format!("{}: {e}", path.display()))?;
    let mut hash = Sha256::new();
    std::io::copy(&mut library, &mut hash).map_err(|e| e.to_string())?;
    Ok(hash.finalize().into())
}

/// Compile the staged providers into `output`, with their libraries beside it.
pub(super) fn link(
    root: &Path,
    (stage, plan, surfaces): (&Stage, &Plan, Option<&super::Surfaces>),
    (app, runner): (&api::App, api::Runner),
    release: bool,
    cargo: &Path,
    output: &Path,
) -> Result<super::SurfaceBuild, String> {
    let folder = output.parent().ok_or("the program needs a folder")?;
    let local = std::env::var_os("LOCALAPPDATA").map(PathBuf::from);
    let (builds, _lease) = module_builds(root, local.as_deref())
        .map_err(|e| format!("Windows module build directory: {e}"))?;
    let mut libraries = Vec::new();
    for library in &stage.libraries {
        let cache = builds.join("rust");
        library.build(root, &cache, exact_toolchain_api::TARGET, folder)?;
        let file = library.file();
        let hash = digest(&folder.join(&file))?;
        libraries.push((file, hash));
    }
    if !stage.libraries.is_empty() {
        // Cargo read the app's own files.
        let mut now = app.clone();
        collect(root, plan, &mut now)?;
        if now.providers != app.providers {
            return Err("a module changed during the build. Build again.".into());
        }
    }
    let source = source()?;
    let lock = source.join("Cargo.lock");
    let lock = std::fs::read(&lock).map_err(|e| format!("{}: {e}", lock.display()))?;
    let mut built_surface = super::SurfaceBuild::default();
    if let Some(library) = surfaces {
        let out = root.join("target/exact-windows/surface");
        let file = folder.join("surface.dll");
        let read = library.write(&source, root, &out, &file)?;
        let digest = digest(&file)?;
        built_surface = super::SurfaceBuild {
            read,
            digest: Some(digest),
        };
    }
    let (stage, manifest) = program(
        stage,
        &source,
        runner,
        app.providers.as_deref().unwrap_or_default(),
        &libraries,
        built_surface.digest,
    )?;
    let sdk = Sdk {
        host: "Windows",
        root: &source,
        lock: &lock,
        manifest: &manifest,
        builds: &builds.join("v1"),
        key: key(&source)?,
    };
    sdk.build(&stage, cargo, release, (PROGRAM, output), |cargo| {
        // The program then runs on a computer without the C runtime's installer. Every crate
        // gets the flag, because some compile C or C++ for the same runtime.
        cargo.env("RUSTFLAGS", "-Ctarget-feature=+crt-static");
    })?;
    Ok(built_surface)
}

fn program(
    stage: &Stage,
    source: &Path,
    runner: api::Runner,
    identity: &str,
    libraries: &[(String, [u8; 32])],
    surface: Option<[u8; 32]>,
) -> Result<(Stage, String), String> {
    let (feature, variant) = match runner {
        api::Runner::Script => ("script", "Script"),
        api::Runner::Web => ("web", "Web"),
        api::Runner::Streams => ("streams", "Streams"),
        api::Runner::Sockets => ("sockets", "Sockets"),
        _ => ("standard", "Standard"),
    };
    let mut extra_args = String::new();
    let mut feature = format!("{feature:?}");
    if let Some(digest) = surface {
        extra_args = format!(", {digest:?}");
        feature.push_str(r#", "surfaces""#);
    }
    if stage.files.contains_key(IMAGE) {
        feature.push_str(r#", "clipboard-image""#);
        extra_args.push_str(r#", include_bytes!("clipboard.json")"#);
    }
    let manifest = MANIFEST
        .replace("RUNNER", &feature)
        .replace(
            "BUILDPATH",
            &quoted(&source.join("host/windows/manifest.rs"))?,
        )
        .replace("HOSTPATH", &quoted(&source.join("host/windows/app"))?);
    let (mut modules, mut packages) = (String::new(), String::new());
    for name in &stage.packages {
        modules.push_str(&format!("mod {name};\n"));
        packages.push_str(&format!("{name}::package()?, "));
    }
    let main = format!(
        "#![cfg_attr(windows, windows_subsystem = \"windows\")]
{modules}
fn main() {{
    use exact_windows_app::modules::{{main, Runner}};
    main(Runner::{variant}, {identity:?}, || Ok(vec![{packages}]), &{libraries:?}{extra_args});
}}
"
    );
    let mut stage = stage.clone();
    stage.files.insert("src/main.rs".into(), main.into_bytes());
    Ok((stage, manifest))
}

#[cfg(test)]
mod tests;
