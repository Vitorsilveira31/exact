//! Core-product selection, Swift compilation, and atomic `.app` assembly for macOS (`LLP 1252` D1).

#[path = "compatibility.rs"]
mod compatibility;
#[path = "prebuilt.rs"]
mod prebuilt;
#[path = "widgets.rs"]
mod widgets;
pub const HOST_PACK_ERROR: &str = "macOS host pack: ";
#[path = "build_plan.rs"]
mod plan;
pub use plan::{record_signing_plan, require_no_helper};
#[path = "publish.rs"]
mod publish;
#[path = "symbols.rs"]
pub(crate) mod symbols;
use publish::{copy_dir_recursive, directory_bytes};

pub use crate::links::emit_links;
use crate::package::{self, run_tool, MacosPackage, ReleaseOptions};
pub use crate::select::{
    macos_target_triple, select_for_plan, swift_defines, swift_target_triple, SelectedPlan,
};
use crate::{plist::render_plan_plist, select, MacosAppConfig, MacosBuildOptions, MacosProduct};
use exact_apple_tool::{
    build::{
        account_origin::{Account, ACCOUNT_SIGNING_REMEDY},
        build_target_core_archive, build_target_origin_archive_with_options as build_origin,
        build_target_world_archive_with_options as build_world, clipboard, compile_macos_release,
        core_archive_recipe, delivery, link_swift_product,
        native_views::{local, reuse},
        prebuilt::compile_clock_object,
        scene_headers, uniform_archive,
    },
    reject_if, root, run_swift, sdk_tool, strings,
};
use exact_diag::{ids, Diagnostic, Range};
use exact_plan::Plan;
use sha2::{Digest, Sha256};
use std::{
    fs,
    path::{Path, PathBuf},
};

/// Swift files linked into every app, development host and signed window exercise.
pub const HOST_SOURCES: &[&str] = &[
    "App.swift",
    "Snapshot.swift",
    "../../../apple/scene/SceneReads.swift",
    "../../../apple/swift/FittingWidth.swift",
    "SessionView.swift",
    "Applier.swift",
    "Placement.swift",
    "ViewRecycling.swift",
    "Text.swift",
    "IdentifiedView.swift",
    "Borders.swift",
    "Controls.swift",
    "Input.swift",
    "WindowHit.swift",
];

/// Compile `app_dir/app.contract`, returning either an ordinary plan or a local-first Origin
/// collection envelope (`apps/notes/fixtures/local`, `LLP 1172.026.006`).
pub fn compile_app_or_origin(app_dir: &Path) -> Result<(Plan, Vec<u8>, Option<Vec<u8>>), String> {
    let (plan, _, envelope, _) =
        compile_mapped_app(None, app_dir, None).map_err(|e| e.to_string())?;
    let bytes = plan.encode();
    Ok((plan, bytes, envelope))
}

fn compile_mapped_app(
    preview: Option<&str>,
    app_dir: &Path,
    inputs: Option<&mut Vec<PathBuf>>,
) -> Result<(Plan, contract::SourceMap, Option<Vec<u8>>, Option<Account>), BuildError> {
    let entry = app_dir.join("app.contract");
    reject_if!(!entry.is_file() => BuildError::Admission(format!(
        "missing {}; run `exact build macos` in a Contract app directory",
        entry.display()
    )));
    let mut session = contract::CompileSession::new();
    let compile = |session: &mut contract::CompileSession| match preview {
        Some(name) => session.compile_dev_preview(&entry, "macos", name),
        None => session.compile_path_ported_for_target(&entry, "macos"),
    };
    let result = if let Some(inputs) = inputs {
        let (result, paths) = session.observe_source_paths(compile);
        inputs.extend(paths);
        result
    } else {
        compile(&mut session)
    };
    match result.map_err(|errors| {
        let findings = errors
            .into_iter()
            .map(|e| {
                if let Some(finding) = e.module_finding() {
                    return finding;
                }
                let mut finding = Diagnostic::new(ids::CHECK_FINDING, e.to_string());
                finding.range = e.file.as_deref().and_then(|file| {
                    let name = file.strip_prefix(app_dir).ok()?;
                    let text = fs::read_to_string(file).ok()?;
                    let (start, end) = contract::edits::span_byte_range(&text, e.span)?;
                    Some(Range::in_text(name.to_string_lossy(), &text, start, end))
                });
                finding
            })
            .collect();
        BuildError::Source(findings)
    })? {
        contract::PortCompiled::Ordinary(mut plan, map) => {
            crate::admit::select_scroll_views(&mut plan, &map);
            Ok((plan, map, None, None))
        }
        contract::PortCompiled::Collection(coll) => {
            let account = crate::admit::collection_product(&coll);
            let plan = coll.plan.into_plan();
            match account {
                Ok(account) => Ok((plan, coll.map, Some(coll.envelope), account)),
                Err(message) => {
                    let refusal = crate::admit::keyed("host.macos.collection", message);
                    Err(presentation(plan, coll.map, vec![refusal]))
                }
            }
        }
    }
}

/// Compile `app_dir/app.contract` (resolving sibling `.forma` / `.contract` files via `contract`).
pub fn compile_app_plan(app_dir: &Path) -> Result<(Plan, Vec<u8>), String> {
    let (plan, bytes, _) = compile_app_or_origin(app_dir)?;
    Ok((plan, bytes))
}

// Keep the operation in errors from the shared Apple tool, including its full diagnostic.
macro_rules! apple_tool {
    ($action:literal => $call:expr) => {
        $call.map_err(|e| format!("{}: {e}", $action))?
    };
}

pub(super) fn resolve(path: &Path) -> Result<PathBuf, String> {
    path.canonicalize()
        .map_err(|e| format!("resolve {}: {e}", path.display()))
}

/// Where an app's build goes when nobody names a folder, beside its compilers' caches.
const DEFAULT_OUT: &str = ".exact/build/macos";

// Clang records module paths in its cache. An alias of the same directory
// can otherwise import a module twice when rebuilding the bridging header.
fn compiler_work_dir(output: &Path) -> Result<PathBuf, String> {
    let work = output.join("work");
    fs::create_dir_all(&work).map_err(|e| format!("create {}: {e}", work.display()))?;
    let path = resolve(&work)?;
    reject_if!(path.to_str().is_none() =>
        "choose a build directory with a UTF-8 path");
    Ok(path)
}

fn compile_clock(
    work_dir: &Path,
    minimum_os: &str,
    reuse_host: bool,
) -> Result<(String, String, PathBuf), String> {
    let sdk = apple_tool!("locate macOS SDK" =>
        sdk_tool("xcrun", &strings(&["--sdk", "macosx", "--show-sdk-path"])));
    let swift_triple = swift_target_triple(minimum_os);
    let clock_o = apple_tool!("compile macOS Clock.c" =>
        compile_clock_object("macosx", &swift_triple, &sdk, work_dir, reuse_host));
    Ok((sdk, swift_triple, clock_o))
}

fn path_args(paths: impl IntoIterator<Item = PathBuf>) -> impl Iterator<Item = String> {
    paths.into_iter().map(|p| p.display().to_string())
}

fn swift_driver(triple: &str, sdk: &str) -> Vec<String> {
    strings(&["--sdk", "macosx", "swiftc", "-target", triple, "-sdk", sdk])
}

fn stage_mcp_relay(
    config: &MacosAppConfig,
    driver: &[String],
    contents: &Path,
    work: &Path,
    release: bool,
) -> Result<Option<PathBuf>, String> {
    if !config.mcp_relay {
        return Ok(None);
    }
    let helper = contents.join(package::MCP_RELAY);
    fs::create_dir(helper.parent().unwrap()).map_err(|e| e.to_string())?;
    let mut args = driver.to_vec();
    args.extend(strings(&["-swift-version", "5", "-Osize"]));
    if release {
        args.push("-g".into());
    }
    args.extend(path_args([root().join("host/macos/swift/McpRelay.swift")]));
    args.push("-o".into());
    args.push(helper.display().to_string());
    apple_tool!("compile macOS MCP relay" => run_swift(&args, work));
    Ok(Some(helper))
}

#[path = "swift_inputs.rs"]
mod swift_inputs;
use swift_inputs::{frameworks, host_sources, swift_imports};

// Product and cached development hosts must agree on the selected scene and bridge.
fn write_host_headers(
    work: &Path,
    selected: &SelectedPlan,
    (header, swift): (String, String),
    template: bool,
) -> Result<(), String> {
    let plan = &selected.archive_plan;
    let (c, swift_scene) = if plan.mac_access_sets {
        exact_scene::OptionalHeaders::Collections(
            plan.playback.audio,
            plan.field_decorations,
            selected.scene_admission,
            plan.catalogue.starts_with("rust-vectors"),
            plan.images,
            plan.tier2,
        )
        .headers()
    } else if plan.playback.audio || plan.field_decorations {
        exact_scene::OptionalHeaders::Native(
            plan.playback.audio,
            false,
            plan.field_decorations,
            selected.scene_admission,
            plan.catalogue.starts_with("rust-vectors"),
            plan.images,
            plan.tier2,
        )
        .headers()
    } else {
        scene_headers(
            selected.scene_admission,
            plan.catalogue.starts_with("rust-vectors"),
            // As the engine's own rows are chosen.
            selected.native_hints || selected.uniform,
            selected.typography || selected.archive_plan.images,
            plan.images,
            plan.tier2,
        )
    };
    let write =
        |file: &str, text: &str| fs::write(work.join(file), text).map_err(|e| e.to_string());
    write("Scene.h", c)?;
    write("Scene.swift", swift_scene)?;
    if selected.workspace {
        // Keep the selected reader in the same file as the private table class.
        let mut workspace = include_str!("../swift/Workspace.swift").to_owned();
        exact_apple_tool::swift_sources!(workspace; plan.mac_table => [include_str!("../swift/WorkspaceColumns.swift")]
            else include_str!("../swift/WorkspaceList.swift"));
        if !plan.mac_table {
            exact_apple_tool::swift_sources!(workspace; selected.workspace_counts => [include_str!("../swift/WorkspaceCount.swift")]
                else r#"extension MacDataTable {
  struct Accessory: Equatable {
    mutating func take(_: UInt32, _: String, _: Snapshot) -> Bool { false }
    func detail(_ parts: [String], _ title: String) -> String { MacDataTable.details(parts, title) }
  }
}
"#);
        }
        exact_apple_tool::swift_sources!(workspace; selected.workspace_activation => [include_str!("../swift/WorkspaceActivation.swift")]
            else "extension MacDataTable { func installActivation() {} }\n");
        exact_apple_tool::swift_sources!(workspace; plan.mac_type_select => [include_str!("../swift/WorkspaceTypeSelect.swift")]);
        write("Workspace.swift", &workspace)?;
    }
    if selected.tier2 {
        write("ExglWire.swift", exact_scene::EXGL_SWIFT)?;
    }
    if selected.box_shadow && selected.native_hints {
        write("ShadowWire.swift", exact_scene::SHADOW_SWIFT)?;
    }
    let copy = |dir: &str, file: &str| {
        fs::copy(root().join(dir).join(file), work.join(file))
            .map_err(|e| format!("copy {file}: {e}"))
    };
    if selected.worlds {
        copy("apple/world/include", "exact_world.h")?;
        if selected.surfaces {
            copy("apple/world/include", "exact_world_surface.h")?;
        }
        if plan.development {
            copy("apple/world/include", "exact_world_snapshot.h")?;
        }
    }
    if selected.transport {
        copy("apple/transport", "Carrier.h")?;
    }
    write("Links.h", &header)?;
    write("Links.swift", &swift)?;
    let mut bridge = String::from(if template { "#pragma once\n" } else { "" });
    for (enabled, name) in [
        (plan.mac_type_select, "EXACT_MAC_TYPE_SELECT"),
        (plan.interest, "EXACT_INTEREST"),
        (plan.apple_backdrop, "EXACT_APPLE_BACKDROP"),
        (plan.popover_side, "EXACT_POPOVER_SIDE"),
        (plan.background_layers, "EXACT_BACKGROUND_LAYERS"),
        (plan.geometry_observers, "EXACT_GEOMETRY_OBSERVERS"),
        (selected.native_hints, "NATIVE_HINTS"),
        (selected.scene_admission, "SCENE_ADMISSION"),
        (plan.images, "IMAGES"),
        (selected.vectors, "VECTORS"),
    ] {
        if enabled {
            bridge.push_str(&format!("#define {name} 1\n"));
        }
    }
    bridge.push_str("#include \"Session.h\"\n#include \"Clock.h\"\n#include \"Links.h\"\n");
    write("Bridge.h", &bridge)
}

fn development_flags() -> Vec<String> {
    strings(&["-Onone", "-D", "DEVELOPMENT"])
}

fn swift_job_flags(work: &Path, release: bool, help: &str) -> Vec<String> {
    let mut flags = if release {
        strings(&["-Osize", "-g", "-emit-object"])
    } else {
        development_flags()
    };
    flags.extend(strings(&[
        "-whole-module-optimization",
        "-module-name",
        exact_apple_stamp::plist::APP_MODULE,
    ]));
    // Swift keys the job on the precompiled header path. Give it a stable
    // directory under the build lock, outside the disposable generation.
    flags.extend(reuse::swift_cache_options(work, help));
    flags
}

#[cfg(all(test, unix))]
#[path = "account_tests.rs"]
mod account_tests;
#[cfg(test)]
#[path = "dev_host_tests.rs"]
mod dev_host_tests;
#[cfg(all(test, unix))]
#[path = "build_tests.rs"]
mod tests;

/// Build an atomic native macOS `.app` bundle for the Contract app at `app_dir`.
pub fn build_app(app_dir: &Path, options: &MacosBuildOptions) -> Result<MacosProduct, String> {
    build_artifacts(app_dir, options, &ReleaseOptions::default())
        .map(|(product, _)| product)
        .map_err(|e| e.to_string())
}

include!("presentation.rs");

pub(super) const HELPER_SIGNING: &str = "host.macos.resources with a helper requires exact build macos --release --profile direct without --unsigned";

fn compile_presented_app(
    app_dir: &Path,
    inputs: Option<&mut Vec<PathBuf>>,
    release: bool,
) -> Result<PresentedApp, BuildError> {
    compile_presentation(app_dir, inputs, release, None)
}

fn compile_presentation(
    app_dir: &Path,
    inputs: Option<&mut Vec<PathBuf>>,
    release: bool,
    preview: Option<&str>,
) -> Result<PresentedApp, BuildError> {
    let resources = crate::resources::plan(app_dir, release).map_err(BuildError::Admission)?;
    let (plan, map, envelope, account) = compile_mapped_app(preview, app_dir, inputs)?;
    if let Some((full, sites)) = map.unpruned() {
        crate::admit::check_build_plan(
            full,
            app_dir,
            sites,
            envelope.is_some(),
            account.is_some(),
            release,
        )
        .map_err(|errors| presentation(full.clone(), sites.clone(), errors))?;
    }
    let (refusals, _) = crate::admit::plan_refusals(
        &plan,
        app_dir,
        Some(&map),
        envelope.is_some(),
        account.is_some(),
        release,
    );
    reject_if!(!refusals.is_empty() => presentation(plan, map, refusals));
    let used = contract::Manifest::read(app_dir)?.check_assets(app_dir, "macos", &plan);
    used.map_err(BuildError::Admission)?;
    let (plan_bytes, plan_digest) = crate::bundle_plan::encode(&plan, envelope.as_deref());
    Ok(PresentedApp {
        map,
        resources,
        packages: local::macos(&plan, app_dir).map_err(BuildError::Admission)?,
        plan_bytes,
        plan_digest,
        plan,
        origin_envelope: envelope,
        account,
    })
}

impl From<crate::MacosAdmissionRefusal> for BuildError {
    fn from(refusal: crate::MacosAdmissionRefusal) -> Self {
        let mut finding = Diagnostic::new(ids::CHECK_FINDING, refusal.message);
        finding.range = refusal.range;
        finding.actual = refusal.key;
        Self::Source(vec![finding])
    }
}

impl From<String> for BuildError {
    fn from(message: String) -> Self {
        Self::Tool(message)
    }
}

/// The App Store sandbox rules out the grant even when the app makes no calls.
pub fn store_grant_refusal(manifest: &serde_json::Value) -> Option<&'static str> {
    let mut grants = manifest["grants"]
        .as_array()?
        .iter()
        .filter_map(|g| g.as_str());
    grants
        .any(|line| line.split_whitespace().next() == Some(exact_module_schema::local::PROCESS_RUN))
        .then_some("The Mac App Store sandbox restricts child programs. Remove process.run or build with --profile direct.")
}

/// The app's settings with the options that replace them.
fn configured(app_dir: &Path, options: &MacosBuildOptions) -> Result<MacosAppConfig, BuildError> {
    let refused = |mut refusal: crate::MacosAdmissionRefusal| {
        refusal.range = fs::read_to_string(app_dir.join("app.json"))
            .ok()
            .and_then(|text| {
                crate::workspace::manifest_range("app.json", &text, refusal.key.as_deref()?)
            });
        BuildError::from(refusal)
    };
    let mut config = MacosAppConfig::load_mapped(app_dir, None).map_err(refused)?;
    if options.profile == Some(exact_toolchain_api::DistributionProfile::AppStore) {
        let manifest = contract::Manifest::read(app_dir).map_err(BuildError::Admission)?;
        if let Some(reason) = store_grant_refusal(&manifest.json) {
            return Err(BuildError::Admission(reason.into()));
        }
    }
    if let Some(id) = &options.bundle_id_override {
        config.bundle_id = id.clone();
    }
    if let Some(v) = &options.version_override {
        config.version = v.clone();
    }
    if let Some(b) = &options.build_number_override {
        config.build_number = b.clone();
    }
    config.validate().map_err(BuildError::Admission)?;
    config
        .check_containers(app_dir)
        .map_err(|e| refused(crate::admit::keyed("host.macos.manifest", e)))?;
    Ok(config)
}

pub(super) fn mapped_manifest(
    dir: &Path,
    map: Option<&contract::SourceMap>,
) -> Result<contract::Manifest, String> {
    match map.and_then(|m| m.admitted_manifest()) {
        Some((manifest, _)) => Ok(manifest.clone()),
        None => contract::Manifest::read(dir),
    }
}

/// The manifest and its event streams, as this kind of product can use them.
fn admit_manifest(
    manifest: contract::Manifest,
    plan: &Plan,
    standalone: bool,
    account: bool,
    release: bool,
) -> Result<(contract::Manifest, String), String> {
    manifest.admit_data_actor(standalone, !release)?;
    let streams =
        exact_apple_tool::build::streams::rows(&manifest, plan, standalone, account, !release)?;
    Ok((manifest, streams))
}

/// Compile and check all requested products in one private generation.
pub fn build_artifacts(
    app_dir: &Path,
    options: &MacosBuildOptions,
    release: &ReleaseOptions<'_>,
) -> Result<(MacosProduct, Option<MacosPackage>), BuildError> {
    reject_if!(!options.release && (release.dmg || release.notary_profile.is_some()) =>
        "packaging requires a macOS release");
    if let Some(profile) = release.notary_profile {
        let id = package::identity(options.signing_identity.as_deref());
        reject_if!(profile.trim().is_empty() || options.unsigned || matches!(id, None | Some("-")) =>
            "notarization requires a keychain profile and a Developer ID identity");
    }
    reject_if!(!cfg!(target_os = "macos") =>
        "building a native macOS .app requires macOS with the Xcode macOS SDK");
    let app_dir = resolve(app_dir)?;
    let config = configured(&app_dir, options)?;
    let use_pack = release.host_pack.is_some() || release.export_host_pack;
    plan::admit_helpers(&app_dir, options, use_pack)?;
    let compiled = compile_presented_app(&app_dir, None, options.release)?;
    plan::check_signing(
        options,
        compiled.packages.needs_profile(),
        compiled.account.is_some(),
    )?;
    build_compiled(
        &app_dir,
        config,
        options,
        compiled,
        release,
        Product::App,
        None,
    )
}

/// A push needs the release's resources, even for an app with a signed helper or App Group.
/// Keep the unsigned bundle private and discard it after reading the update.
pub fn update_candidate(app: &Path) -> Result<(tempfile::TempDir, PathBuf), BuildError> {
    reject_if!(!cfg!(target_os = "macos") =>
        "build the update on macOS with the Xcode macOS SDK");
    let app = resolve(app)?;
    let temp = tempfile::tempdir().map_err(|e| e.to_string())?;
    let options = MacosBuildOptions {
        release: true,
        unsigned: true,
        out_dir: Some(temp.path().to_owned()),
        ..Default::default()
    };
    let config = configured(&app, &options)?;
    let compiled = compile_presented_app(&app, None, true)?;
    let release = ReleaseOptions {
        shares_caches: true,
        ..Default::default()
    };
    let (product, _) = build_compiled(
        &app,
        config,
        &options,
        compiled,
        &release,
        Product::Update,
        None,
    )?;
    Ok((temp, product.bundle.join("Contents/Resources")))
}

enum Product {
    App,
    Development(Option<u64>),
    Update,
}

fn finish_session(selected: &mut SelectedPlan, worlds: bool, updates: bool) {
    selected.worlds = worlds;
    selected.archive_plan.worlds = worlds;
    selected.no_std = selected.archive_plan.uses_no_std();
    selected.styled_measure = !selected.no_std;
    // A world supplies its own links. A signed update can replace the label.
    selected.archive_plan.text_root &= selected.no_std && !updates;
}

fn build_compiled(
    app_dir: &Path,
    mut config: MacosAppConfig,
    options: &MacosBuildOptions,
    mut compiled: PresentedApp,
    release: &ReleaseOptions<'_>,
    product: Product,
    mut decision: Option<(&Path, serde_json::Value)>,
) -> Result<(MacosProduct, Option<MacosPackage>), BuildError> {
    let plan = &compiled.plan;
    let declared_helper = compiled.resources.helper();
    let origin = compiled.origin_envelope.as_deref();
    let documents =
        crate::reader::documents(plan, app_dir, origin.is_some()).map_err(BuildError::Admission)?;
    #[cfg(target_os = "macos")]
    if !options.release {
        compiled
            .packages
            .prepare_editor(app_dir, local::Target::Macos)?;
    }
    let packages = &compiled.packages;
    let use_pack = release.host_pack.is_some() || release.export_host_pack;
    let standalone = !use_pack && origin.is_none();
    let admitted = config.workspace_columns(plan);
    if let Err(refusal) = admitted.and_then(|_| config.admit_document(plan, standalone)) {
        return Err(presentation(compiled.plan, compiled.map, vec![refusal]));
    }
    let launch_sources = crate::launch::sources(app_dir, &config.launch)?;
    let (manifest, streams) = admit_manifest(
        mapped_manifest(app_dir, Some(&compiled.map))?,
        plan,
        standalone,
        !use_pack && compiled.account.is_some(),
        options.release,
    )?;
    local::check_apple_client(plan, &manifest.json, &config.bundle_id)
        .map_err(BuildError::Admission)?;
    let groups = plan::app_groups(&manifest);
    if !matches!(product, Product::Update) {
        plan::check_groups(&groups, options, packages.needs_profile())?;
    }
    let crate::calls::Provider { ibc, queries } = crate::calls::compile_mapped(
        plan,
        app_dir,
        Some(&compiled.map),
        &config,
        origin.is_some(),
        options.release,
    )?;
    // Only a release that takes signed updates pays for them.
    config.any_expression = manifest.updates_use_any_expression("macos")?
        && options.release
        && app_dir.join("delivery.json").is_file();
    let mut selected = compiled.select(&mut config, options.release);
    let live = queries.is_some();
    if live {
        reject_if!(use_pack => BuildError::Admission(exact_apple_tool::build::queries::MAC_STANDALONE.into()));
        selected.archive_plan.ibex_carrier = false;
        selected.archive_plan.queries = queries;
    }
    selected.archive_plan.quick = !options.release && !release.export_host_pack;
    selected.archive_plan.app_http = exact_apple_tool::build::app_http(ibc.as_deref());
    selected.archive_plan.app_upload = exact_apple_tool::build::app_upload(ibc.as_deref());
    selected.archive_plan.app_download = exact_apple_tool::build::app_download(ibc.as_deref());
    selected.archive_plan.app_secrets = exact_apple_tool::build::app_secrets(ibc.as_deref());
    selected.archive_plan.data_actor = manifest.data_actor();
    selected.archive_plan.app_socket =
        exact_apple_tool::build::app_socket(ibc.as_deref(), &selected.archive_plan.data_actor);
    selected.archive_plan.event_streams = streams;
    if config.store {
        selected.archive_plan.mac_store = Some(app_dir.join("store.rs"));
        selected.archive_plan.mac_store_package =
            crate::calls::store_package(app_dir, &config, use_pack)?;
    }
    let linked = crate::links_optional::list_placement_prefix(&selected).is_some();
    crate::admit::check_list_placement(plan, linked).map_err(|r| r.message)?;
    let mut out_dir = options
        .out_dir
        .clone()
        .unwrap_or_else(|| app_dir.join(DEFAULT_OUT));
    compiled.resources.check_output(&out_dir)?;
    // Keep build caches outside the disposable generation.
    let (mut output, mut work_dir, _lock) = publish::locked_work(out_dir.clone())?;
    let generation = match product {
        Product::Development(id) => id,
        _ => None,
    };
    if let Some(id) = generation {
        out_dir = out_dir.join(format!("app-gen-{id}"));
        fs::create_dir_all(&out_dir).map_err(|e| format!("create {}: {e}", out_dir.display()))?;
    }

    // A build that is stopped leaves its stage. In `work`, nobody takes it for the product.
    let stage = package::private_stage(&work_dir, ".mac-build-")?;
    // `exact build` compiles an app in one place, whatever folder it writes the product to.
    let caches = app_dir.join(DEFAULT_OUT);
    let mut _caches_lock = None;
    if release.shares_caches && compiler_work_dir(&caches).is_ok_and(|work| work != work_dir) {
        let (root, work, lock) = publish::locked_work(caches)?;
        (output, work_dir, _caches_lock) = (root, work, Some(lock));
    }
    let stage_root = stage.path();
    let exec_name = config.executable_name();
    let stage_bundle = stage_root.join(format!("{exec_name}.app"));
    let published = |file: &Path| out_dir.join(file.file_name().unwrap());
    // `exact dev macos` signs for this Mac, without the entitlements that need a profile.
    let external = options.unsigned && (packages.needs_profile() || plan::provisioned(&groups));
    let entitlements = if external {
        // Refuse before compiling native code. Publication checks again in case of a later edit.
        let file = publish::signing_input(&stage_bundle);
        publish::check_signing_input(published(&file), true)?;
        file
    } else {
        work_dir.join("ModuleEntitlements.plist")
    };
    let mut delivery_header = String::new();
    let mut delivery_sources = Vec::new();
    let delivery_json = plan::admit_updates(
        app_dir,
        (&mut delivery_header, &mut delivery_sources),
        packages,
        selected.origin,
        use_pack,
    )
    .map_err(BuildError::Admission)?;
    let pack_dir = stage_root.join(prebuilt::DIRECTORY);
    let world_archive = if selected.origin {
        None
    } else {
        let given = exact_apple_tool::build::given_to_surfaces(plan, &compiled.map);
        let world = apple_tool!("build macOS Metal world archive" =>
            build_world(app_dir, &given, macos_target_triple(), &work_dir, options.release, !options.release));
        world.map(|(archive, rows)| {
            selected.surfaces = exact_apple_tool::build::has_drawer(&rows);
            selected.world_selector += &exact_apple_tool::build::drawn_selector(&rows);
            archive
        })
    };
    finish_session(
        &mut selected,
        world_archive.is_some(),
        delivery_json.is_some(),
    );
    let ordinary_core = !selected.origin && !selected.worlds && delivery_json.is_none();
    if !ordinary_core
        || use_pack
        || generation.is_some()
        || !selected.archive_plan.event_streams.is_empty()
    {
        selected.worker_engine = false;
        selected.archive_plan.mac_split_resize = false;
        selected.archive_plan.worker_haptics = false;
    }
    // Origin, stores, worlds and signed updates can supply app-specific host inputs.
    let local_dev = !options.release
        && ordinary_core
        && manifest.data_actor().is_empty()
        && selected.archive_plan.event_streams.is_empty();
    let reuse_host = local_dev
        && !live
        && !config.store
        && launch_sources.is_empty()
        && packages.can_reuse_host();
    // An edit to the plan leaves the archive and Swift of such a host as they are.
    let mut own = selected.clone();
    let dynamic = local_dev && !live && !use_pack && selected.widen(&config);
    let share = local_dev
        && !use_pack
        && packages.shares_compiler_work()
        && (dynamic || (config.store && !packages.selected()));
    let framed = dynamic || compiled.framed();
    let ibex = dynamic || ibc.is_some();
    let (mut links_h, mut links_swift) =
        crate::links::emit_with_updates(&selected, delivery_json.is_some(), ibex, framed);
    links_h.push_str(&delivery_header);

    let (mut layers, mut links_source, mut _template) = (None, None, None);
    let origin_archive = if let Some(envelope) = origin {
        let (archive, header, swift) = apple_tool!("build macOS Origin staticlib" =>
            build_origin(&work_dir, envelope, selected.clock, &selected.archive_plan));
        links_h.push_str(&header);
        links_swift.push_str("\n// Origin link registry\n");
        links_swift.push_str(&swift.replace("import AppKit\n", ""));
        Some(archive)
    } else {
        // A refusal depends on what the app uses, not on what a widened host has.
        let used = if dynamic { &mut own } else { &mut selected };
        match used.core_links(plan) {
            Ok(links) => links_source = (!dynamic).then_some(links),
            Err(refusal) => return Err(presentation(compiled.plan, compiled.map, vec![refusal])),
        }
        let fixed_ibc = ibc.as_deref().filter(|_| options.release && !use_pack);
        if let Some(links) = &mut links_source {
            exact_apple_tool::build::select_code(links, delivery_json.is_some(), fixed_ibc);
        }
        if share {
            let recipe = prebuilt::recipe_args(&selected, links_source.as_deref())?;
            let key = recipe.join(" ") + &config.minimum_os;
            layers = publish::native_workspace(&root(), &output, &key);
            // Use the archive that the shared host has compiled, and hold it until the app is linked.
            let host = select::dynamic_dev_selection(&config.minimum_os);
            if let Some(shared) = &mut layers {
                if dynamic && recipe == prebuilt::recipe_args(&host, None)? {
                    let (_, work, lock) = publish::template_workspace(&root(), &output)?;
                    (shared.core, _template) = (work, Some(lock));
                }
            }
        }
        if layers.is_some() {
            if let Some(package) = &mut selected.archive_plan.mac_store_package {
                package.local_target(&work_dir);
            }
        }
        None
    };

    let local_work = work_dir;
    let (work_dir, cache, core) = match &layers {
        Some(shared) => (&shared.imports, &shared.cache, &shared.core),
        None => (&local_work, &local_work, &local_work),
    };
    if let Some((_, report)) = &mut decision {
        report["native_cache"] = match &layers {
            Some(shared) => serde_json::json!({
                "scope": "shared", "core_slot": shared.core.file_name().and_then(|s| s.to_str()),
            }),
            None => serde_json::json!({"scope": "local"}),
        };
    }

    // 2. Write matching Scene.h / Scene.swift, Links.h / Links.swift, and Bridge.h.
    let ws = root();
    let update = delivery_json
        .as_ref()
        .map(|_| delivery::target_archive(&selected.archive_plan));
    let update_archive = apple_tool!("build Mac update archive" => update.transpose());
    write_host_headers(work_dir, &selected, (links_h, links_swift), false)?;

    // 3. Compile Clock.c and link the Swift AppKit presenter against the single Rust archive.
    let (sdk, swift_triple, clock_o) = compile_clock(work_dir, &config.minimum_os, reuse_host)?;

    let contents_dir = stage_bundle.join("Contents");
    let macos_dir = contents_dir.join("MacOS");
    let resources_dir = contents_dir.join("Resources");
    fs::create_dir_all(&macos_dir).map_err(|e| e.to_string())?;
    fs::create_dir_all(&resources_dir).map_err(|e| e.to_string())?;

    let stage_exec = macos_dir.join(&exec_name);
    if selected.webview {
        crate::reader::bundle(&documents, &resources_dir)?;
    }
    let mut swift_sources = host_sources(&selected, work_dir, ibex || config.store || live);
    swift_sources.extend(launch_sources);
    swift_sources.extend(delivery_sources);
    let driver = swift_driver(&swift_triple, &sdk);
    if let Some(files) = &packages.mac_widgets {
        widgets::embed(
            files,
            &contents_dir,
            &config,
            &groups,
            &driver,
            (work_dir, stage_root),
            options,
        )?;
    }
    let helper = stage_mcp_relay(&config, &driver, &contents_dir, work_dir, options.release)?;
    let binary =
        compiled
            .resources
            .stage_binary(&local_work, &selected.archive_plan, &contents_dir)?;
    let help = apple_tool!("query macOS Swift compiler" =>
        sdk_tool("xcrun", &strings(&["--sdk", "macosx", "swiftc", "-help-hidden"])));
    let mut clipboard_args = Vec::new();
    let mut clipboard_links = Vec::new();
    if selected.archive_plan.clipboard_writer {
        apple_tool!("compile macOS clipboard adapter" =>
            clipboard::attach(work_dir, &sdk, &swift_triple, work_dir,
                &mut clipboard_args, reuse_host.then_some(&mut clipboard_links)));
        swift_sources.push(ws.join("apple/clipboard/ClipboardCommands.swift"));
    }
    let ctx = local::Build {
        out: work_dir,
        cache,
        resources: &resources_dir,
        sdk: &sdk,
        sdk_name: "macosx",
        triple: &swift_triple,
        has_exact_modules: selected.archive_plan.clipboard_writer,
    };
    let cache_help = reuse_host.then_some(help.as_str());
    let mut attach =
        || packages.attach_swift(&ctx, &mut swift_sources, cache_help, options.release);
    let why = decision
        .as_ref()
        .and_then(|(_, report)| compatibility::first_compile(report, core));
    if let Some(why) = why {
        eprintln!("{why}");
    }
    let build = || match origin_archive {
        Some(archive) => Ok(archive),
        None => prebuilt::archive(
            core,
            stage_root,
            &selected,
            links_source.as_deref(),
            release,
        ),
    };
    let warm = layers.is_some() && compatibility::compiled(core);
    let (archive, package_links) = if warm {
        std::thread::scope(|scope| {
            let rust = scope.spawn(build);
            let swift = attach();
            let archive = rust.join().map_err(|_| "macOS archive build panicked")??;
            Ok::<_, String>((archive, swift?))
        })?
    } else {
        // The first archive takes minutes. An error in the app's Swift takes seconds.
        let swift = attach()?;
        (build()?, swift)
    };
    let uniform_archive = apple_tool!("build the uniform renderer" => selected.uniform
        .then(|| uniform_archive(&selected.archive_plan, &config.minimum_os, options.release, &local_work))
        .transpose());
    let mut swift_args = driver.clone();
    swift_args.extend_from_slice(&clipboard_args);
    swift_args.extend(swift_imports(work_dir));
    swift_args.extend(swift_job_flags(work_dir, options.release, &help));
    swift_args.extend(swift_defines(&selected));
    if reuse_host {
        let object = apple_tool!("compile macOS Swift development host" =>
            reuse::host_object(work_dir, &swift_args, &swift_sources));
        if layers.is_some() {
            let copy = tempfile::NamedTempFile::new_in(&local_work).map_err(|e| e.to_string())?;
            fs::copy(&object, copy.path()).map_err(|e| e.to_string())?;
            copy.persist(local_work.join("ExactHost.o"))
                .map_err(|e| e.to_string())?;
        }
        swift_args = driver.clone();
        swift_args.push(object.display().to_string());
    } else {
        swift_args.extend(path_args(swift_sources));
    }
    if options.release {
        let link = apple_tool!("compile macOS Swift release object" =>
            compile_macos_release(packages, !config.launch.is_empty(), options.unsigned,
                work_dir, swift_args, &package_links));
        swift_args = driver;
        swift_args.extend(clipboard_args);
        swift_args.extend(link);
    }
    swift_args.extend(frameworks(&selected));
    swift_args.extend(strings(&["-Xlinker", "-dead_strip"]));
    for (enabled, symbol) in [
        (selected.worlds, "_exact_snapshot_admits_canvas"),
        (
            selected.origin && selected.account.is_none(),
            "_exact_apple_origin_start",
        ),
    ] {
        if enabled {
            swift_args.extend(strings(&["-Xlinker", "-u", "-Xlinker", symbol]));
        }
    }
    swift_args.extend(clipboard_links);
    swift_args.extend(package_links);
    swift_args.extend(path_args([clock_o, archive]));
    let archives = update_archive.into_iter().chain(world_archive);
    swift_args.extend(path_args(archives.chain(uniform_archive)));
    swift_args.extend(strings(&["-o", stage_exec.to_str().unwrap()]));
    apple_tool!("compile/link macOS Swift host" =>
        link_swift_product(&mut swift_args, work_dir, &stage_exec, selected.worlds));

    let compiler_work = work_dir.clone();
    drop(layers);
    let dsym_archive = if options.release && !matches!(product, Product::Update) {
        Some(symbols::archive(
            &stage_root,
            &stage_exec,
            &format!("{exec_name}-{}", &compiled.plan_digest[..12]),
            helper.as_deref(),
            binary.as_deref(),
        )?)
    } else {
        None
    };

    compiled.stage(app_dir, &contents_dir, &config)?;
    let vectors = match exact_apple_stamp::vectors::needed(plan) {
        true => fs::read(resources_dir.join("vectors.bin")).map_err(|e| e.to_string())?,
        false => delivery::NO_VECTORS.to_vec(),
    };
    let delivery_json = crate::links::updates::record_host(
        delivery_json,
        &selected,
        &resources_dir,
        (plan, &compiled.plan_bytes),
        &vectors,
        matches!(product, Product::Update),
    )?;
    apple_tool!("write Mac update manifest" =>
        delivery::record(&resources_dir, delivery_json.as_deref(), "plan.bin",
            &compiled.plan_bytes, ibc.as_deref(), None));
    if let Some(bytes) = &ibc {
        fs::write(resources_dir.join("app.ibc"), bytes).map_err(|e| e.to_string())?;
    }
    let signed = !options.unsigned;
    let identity = package::identity(options.signing_identity.as_deref());
    let hardened_runtime = signed && identity.is_some();
    let capture = hardened_runtime && (!packages.entitlements.is_empty() || !groups.is_empty());
    if capture || external {
        fs::write(
            &entitlements,
            crate::plist::module_entitlements(
                packages,
                &config.bundle_id,
                !options.release,
                &groups,
            ),
        )
        .map_err(|e| e.to_string())?;
    }
    if signed {
        let child = declared_helper.map(|path| contents_dir.join(path));
        package::sign_app(
            &stage_bundle,
            &config.bundle_id,
            child.as_deref(),
            identity,
            capture.then_some(&entitlements),
        )?;
        if let Some(group) = groups.first() {
            let info = run_tool!("codesign", "--display", "--verbose=4", &stage_bundle => "read signing team")?;
            plan::verify_team(group, &String::from_utf8_lossy(&info.stderr))?;
        }
    }
    if let Some(profile) = release.notary_profile {
        package::notarize(&stage_bundle, profile)?;
    }
    let executable_bytes = fs::metadata(&stage_exec).map_err(|e| e.to_string())?.len();
    let bundle_bytes = directory_bytes(&stage_bundle).map_err(|e| e.to_string())?;
    let plist = external.then_some(entitlements.as_path());
    let mut product = MacosProduct {
        bundle: stage_bundle,
        executable: stage_exec,
        identifier: config.bundle_id,
        catalogue: selected.archive_plan.catalogue,
        piece: selected.archive_plan.piece,
        no_std: selected.no_std,
        signed,
        hardened_runtime,
        entitlements_path: plist.map(published),
        dsym_archive,
        compiler_work,
        executable_bytes,
        bundle_bytes,
        plan_digest: compiled.plan_digest,
    };
    let mut image = release
        .dmg
        .then(|| package::stage_image(&product, stage_root, identity, release.notary_profile))
        .transpose()?;
    let dmg = image.as_ref().map(|pkg| pkg.dmg.as_path());
    let pack = release.export_host_pack.then_some(pack_dir.as_path());
    let outputs = [plist, product.dsym_archive.as_deref(), dmg, pack];
    let mut artifacts = vec![(product.bundle.as_path(), out_dir.as_path())];
    for file in outputs.into_iter().flatten() {
        artifacts.push((file, &out_dir));
    }
    let record;
    if let Some((cache, report)) = decision {
        record = compatibility::record(stage_root, report, "dedicated", &product.plan_digest)?;
        artifacts.push((&record, cache));
    }
    publish::publish(stage, &artifacts)?;
    product.bundle = published(&product.bundle);
    product.executable = product.bundle.join("Contents/MacOS").join(exec_name);
    product.dsym_archive = product.dsym_archive.as_deref().map(published);
    if let Some(package) = &mut image {
        package.dmg = published(&package.dmg);
        package.dsym_archive.clone_from(&product.dsym_archive);
    }
    Ok((product, image))
}

/// Check whether `app_dir/app.json` declares any Metal `worlds` or `surfaces`.
pub fn app_has_worlds(app_dir: &Path) -> Result<bool, String> {
    if !app_dir.join("app.json").is_file() {
        return Ok(false);
    }
    contract::Manifest::read(app_dir).map(|manifest| manifest.draws_in_rust())
}

/// Compute the cache invalidation key for `ExactDevHost.app` (`LLP 1258.002` D2).
pub fn dev_host_cache_key(minimum_os: &str, swift_dir: &Path) -> Result<String, String> {
    let mut hash = Sha256::new();
    for field in [
        env!("CARGO_PKG_VERSION"),
        option_env!("EXACT_SOURCE_REVISION").unwrap_or_default(),
        minimum_os,
        macos_target_triple(),
    ] {
        hash.update(field);
        hash.update([0]);
    }
    crate::links::hash_shared_images(&mut hash);
    hash.update(crate::links_desktop::PICKER_VALUE);
    let apple = root().join("apple");
    for source in [
        "swift/Clock.c",
        "swift/FittingWidth.swift",
        "swift/LinkOffer.swift",
        "motion/SavedLinkFile.swift",
        "scene/SceneReads.swift",
        "scene/Suggestions.swift",
        "include/Clock.h",
        "include/Session.h",
        "transport/Carrier.h",
        "transport/Carrier.swift",
        "transport/CarrierProtocol.swift",
        "transport/ReplyProtocol.swift",
        "vectors/swift/VectorRecord.swift",
        "vectors/swift/VectorDashes.swift",
        "vectors/swift/VectorLoops.swift",
        "image-pipeline/ExactAppFiles.swift",
        "native-views/AppWorker.swift",
        "native-views/HttpSender.swift",
        "native-views/HttpUpload.swift",
        "native-views/HttpDownload.swift",
        "video/AudioPlayer.swift",
        "sound/SoundPlayer.swift",
        "sound/SoundCommands.swift",
        "clipboard/ClipboardCommands.swift",
        "../modules/apple-runtime/ExactModules.swift",
        "../modules/packages/clipboard/swift/ExactClipboard.swift",
        "../modules/packages/clipboard/swift/Sanitizer.swift",
    ] {
        let path = apple.join(source);
        let bytes = fs::read(&path).map_err(|e| format!("read {}: {e}", path.display()))?;
        hash.update((bytes.len() as u64).to_le_bytes());
        hash.update(bytes);
    }
    if swift_dir.is_dir() {
        let mut entries: Vec<PathBuf> = fs::read_dir(swift_dir)
            .map_err(|e| format!("read {}: {e}", swift_dir.display()))?
            .map(|entry| entry.map(|e| e.path()))
            .collect::<Result<_, _>>()
            .map_err(|e| e.to_string())?;
        entries.retain(|p| {
            p.extension().is_some_and(|ext| ext == "swift") && !p.ends_with("McpRelay.swift")
        });
        entries.sort();
        for path in entries {
            if let Some(name) = path.file_name().and_then(|n| n.to_str()) {
                hash.update(name);
                hash.update([0]);
            }
            hash.update(fs::read(&path).map_err(|e| format!("read {}: {e}", path.display()))?);
            hash.update([0]);
        }
    }
    Ok(format!("{:x}", hash.finalize()))
}

/// Stage a fresh stamped candidate `.app` bundle (without clobbering any running generation)
/// for `app_dir` (`LLP 1258.002` D2). When `generation` is `Some(n)`, stamps into
/// `<cache_dir>/ExactDevHost.app.gen-<n>` using a private staging directory so
/// the previous running app and its bundle remain untouched until the new candidate launches.
/// When `generation` is `None`, stages atomically into `<cache_dir>/ExactDevHost.app`.
pub fn build_or_stamp_dev_host_generation(
    app_dir: &Path,
    cache_dir: &Path,
    generation: Option<u64>,
) -> Result<MacosProduct, String> {
    build_dev_generation_observing(app_dir, cache_dir, generation, None).map_err(|e| e.to_string())
}

/// Stamp a development generation with the foreground launcher's input observer.
pub fn build_dev_generation_observing(
    app_dir: &Path,
    cache_dir: &Path,
    generation: Option<u64>,
    inputs: Option<&mut Vec<PathBuf>>,
) -> Result<MacosProduct, BuildError> {
    build_dev_selection(app_dir, cache_dir, generation, inputs, None)
}

/// Stage the selected sample or the full app for a development launch.
pub fn build_dev_selection(
    app_dir: &Path,
    cache_dir: &Path,
    generation: Option<u64>,
    inputs: Option<&mut Vec<PathBuf>>,
    preview: Option<&str>,
) -> Result<MacosProduct, BuildError> {
    reject_if!(!cfg!(target_os = "macos") =>
        "building a native macOS dev host requires macOS with the Xcode macOS SDK");
    let app_dir = resolve(app_dir)?;

    let compiled = compile_presentation(&app_dir, inputs, false, preview)?;
    let mut config = MacosAppConfig::load_mapped(&app_dir, Some(&compiled.map))?;
    config.check_containers(&app_dir)?;
    reject_if!(compiled.packages.refuses_dev_host() => BuildError::ExternalSigning);
    let manifest = mapped_manifest(&app_dir, Some(&compiled.map))?;
    plan::check_groups(
        &plan::app_groups(&manifest),
        &MacosBuildOptions::default(),
        false,
    )?;
    crate::admit::warn_unsaved(&compiled.plan, generation);
    let (compatible, mut report) =
        compatibility::requirements(&compiled, &config, &app_dir, app_has_worlds(&app_dir)?);
    if !compatible {
        config.validate()?;
        let options = MacosBuildOptions {
            out_dir: Some(cache_dir.to_path_buf()),
            ..Default::default()
        };
        let (product, _) = build_compiled(
            &app_dir,
            config,
            &options,
            compiled,
            &ReleaseOptions::default(),
            Product::Development(generation),
            Some((cache_dir, report)),
        )?;
        return Ok(product);
    }
    if let Err(refusals) = crate::admit::development(&compiled.plan) {
        return Err(presentation(compiled.plan, compiled.map, refusals));
    }
    let ibc = crate::calls::compile_mapped(
        &compiled.plan,
        &app_dir,
        Some(&compiled.map),
        &config,
        false,
        false,
    )?
    .ibc;

    fs::create_dir_all(cache_dir).map_err(|e| e.to_string())?;
    let ws = root();
    let swift_dir = ws.join("host/macos/swift");
    let (templates, work_dir, lock) = publish::template_workspace(&ws, cache_dir)?;
    let current = templates.join(".dynamic-template");
    let template_bundle = current.join("ExactDevHost.template.app");
    let template_exec = template_bundle.join("Contents/MacOS/ExactDevHost");
    config.name = "ExactDevHost".to_owned();
    let name = match generation {
        Some(id) => format!("ExactDevHost.app.gen-{id}"),
        None => "ExactDevHost.app".to_owned(),
    };
    let target_bundle = cache_dir.join(&name);
    let prepare = || {
        let stage = package::private_stage(cache_dir, ".stage-dev-")?;
        let candidate_bundle = stage.path().join(&name);
        let contents = candidate_bundle.join("Contents");
        let binaries = contents.join("MacOS");
        fs::create_dir_all(&binaries).map_err(|e| e.to_string())?;
        // Rust's macOS copy clones on APFS and falls back to a regular copy.
        fs::copy(&template_exec, binaries.join("ExactDevHost")).map_err(|e| e.to_string())?;
        fs::create_dir_all(contents.join("Resources")).map_err(|e| e.to_string())?;
        compiled.stage(&app_dir, &contents, &config)?;
        let resources = contents.join("Resources");
        if let Some(bytes) = &ibc {
            fs::write(resources.join("app.ibc"), bytes).map_err(|e| e.to_string())?;
        }
        let sounds = serde_json::json!(exact_apple_tool::build::sounds::files(&compiled.plan));
        fs::write(resources.join("sounds.json"), sounds.to_string()).map_err(|e| e.to_string())?;
        run_tool!("codesign", "--force", "--sign", "-", &candidate_bundle =>
            "codesign failed on dev host")?;
        Ok::<_, String>((stage, candidate_bundle))
    };
    // The candidate is private until both validation and signing pass.
    // Discard it if the template needs replacement.
    #[cfg(target_os = "macos")]
    let started = std::time::SystemTime::now();
    #[cfg(target_os = "macos")]
    let snapshot =
        |key: &str| compatibility::snapshot(&work_dir, &template_exec, &current, key, started);
    #[cfg(not(target_os = "macos"))]
    let snapshot = |_: &str| None::<(String, serde_json::Value)>;
    let valid = fs::read_to_string(current.join(".validated")).ok();
    let (host_key, cached, provisional) = std::thread::scope(|scope| {
        let pending = valid
            .as_ref()
            .filter(|_| template_exec.is_file())
            .map(|_| scope.spawn(prepare));
        let key = dev_host_cache_key(&config.minimum_os, &swift_dir)?;
        let cached = valid.and_then(|old| snapshot(&key).filter(|(now, _)| *now == old));
        let staged = pending
            .map(|job| job.join())
            .transpose()
            .map_err(|_| "Mac staging panicked")?;
        Ok::<_, String>((key, cached, staged))
    })?;
    let (manifest, reused) = if let Some((_, manifest)) = cached {
        report["validation"] = "snapshot".into();
        (manifest, true)
    } else {
        report["validation"] = "full".into();
        let dynamic_selected = select::dynamic_dev_selection(&config.minimum_os);
        let (archive, manifest) = std::thread::scope(|scope| {
            let native = scope.spawn(|| compatibility::manifest(&host_key, &report));
            #[cfg(target_os = "macos")]
            compatibility::prepare_archive(&work_dir, &current, &ws)?;
            let archive = apple_tool!("build dynamic macOS core archive" =>
                build_target_core_archive(&work_dir, &dynamic_selected.archive_plan, None));
            let mut manifest = native
                .join()
                .map_err(|_| "macOS toolchain check panicked")??;
            let path = archive.strip_prefix(&work_dir).map_err(|e| e.to_string())?;
            manifest["archive_path"] = serde_json::json!(path);
            manifest["archive"] = prebuilt::digest(&archive)?.into();
            Ok::<_, String>((archive, manifest))
        })?;
        let mismatch = compatibility::mismatch(&current, &template_exec, &manifest);
        if let Some(reason) = mismatch {
            report["reason"] = reason.into();
            let links = emit_links(&dynamic_selected);
            write_host_headers(&work_dir, &dynamic_selected, links, true)?;
            let (sdk, swift_triple, clock_o) = compile_clock(&work_dir, &config.minimum_os, false)?;
            let stage = package::private_stage(&templates, ".stage-dev-")?;
            let staged = stage.path().join(".dynamic-template");
            let stage_app = staged.join("ExactDevHost.template.app");
            let stage_macos = stage_app.join("Contents/MacOS");
            fs::create_dir_all(&stage_macos).map_err(|e| e.to_string())?;
            let stage_exec = stage_macos.join("ExactDevHost");
            let mut args = swift_driver(&swift_triple, &sdk);
            apple_tool!("compile macOS clipboard adapter" =>
                clipboard::attach(&work_dir, &sdk, &swift_triple, &work_dir, &mut args, None));
            args.extend(swift_imports(&work_dir));
            args.extend(development_flags());
            args.extend(swift_defines(&dynamic_selected));
            args.extend(frameworks(&dynamic_selected));
            let sources = host_sources(&dynamic_selected, &work_dir, true);
            args.extend(path_args(sources));
            args.extend(path_args([
                ws.join("apple/clipboard/ClipboardCommands.swift")
            ]));
            args.extend(path_args([clock_o, archive]));
            args.extend(strings(&["-o", stage_exec.to_str().unwrap()]));
            apple_tool!("compile macOS dev host" => run_swift(&args, &work_dir));

            compatibility::seal(&staged, &stage_exec, &manifest)?;
            publish::publish(stage, &[(&staged, &templates)]).map_err(|e| e.to_string())?;
        }
        if let Some((key, _)) = snapshot(&host_key) {
            let _ = fs::write(current.join(".validated"), key);
        }
        let reused = mismatch.is_none();
        (manifest, reused)
    };
    report["manifest"] = manifest;

    let (stage, candidate_bundle) = match provisional {
        Some(result) if reused => result?,
        _ => prepare()?,
    };
    let executable = "Contents/MacOS/ExactDevHost";
    let executable_bytes = fs::metadata(candidate_bundle.join(executable))
        .map_err(|e| e.to_string())?
        .len();
    let bundle_bytes = directory_bytes(&candidate_bundle).map_err(|e| e.to_string())?;
    let action = if reused { "reused" } else { "rebuilt" };
    let record = compatibility::record(stage.path(), report, action, &compiled.plan_digest)?;
    publish::publish(
        stage,
        &[(&candidate_bundle, cache_dir), (&record, cache_dir)],
    )
    .map_err(|e| e.to_string())?;
    drop(lock);
    let host_exec = target_bundle.join(executable);
    Ok(MacosProduct {
        bundle: target_bundle,
        executable: host_exec,
        identifier: config.bundle_id,
        catalogue: "rust-vectors-admission-images".to_owned(),
        piece: "inputs".to_owned(),
        no_std: false,
        signed: true,
        hardened_runtime: false,
        entitlements_path: None,
        dsym_archive: None,
        compiler_work: work_dir,
        executable_bytes,
        bundle_bytes,
        plan_digest: compiled.plan_digest,
    })
}

/// Build or reuse a cached stampable dynamic-core macOS dev host (`LLP 1252` D1.3, `LLP 1258.002` D2),
/// then stamp `plan.bin`, `vectors.bin`, `font-stacks.json`, and `assets/` atomically into
/// `<cache_dir>/ExactDevHost.app`.
pub fn build_or_stamp_dev_host(app_dir: &Path, cache_dir: &Path) -> Result<MacosProduct, String> {
    build_or_stamp_dev_host_generation(app_dir, cache_dir, None)
}

/// Expose the underlying Cargo command line for unit tests verifying single-archive selection.
pub fn preview_recipe_args(
    plan: &Plan,
    config: &MacosAppConfig,
    release: bool,
) -> Result<(SelectedPlan, Vec<String>), String> {
    let selected = select_for_plan(plan, config, release);
    let args = core_archive_recipe("out", &selected.archive_plan, Some("links.rs"))
        .map_err(|e| format!("{e:?}"))?;
    Ok((selected, args))
}

#[test]
fn dev_preview_without_fieldbook_workspace_or_store() {
    let app = tempfile::tempdir().unwrap();
    let dir = app.path();
    fs::write(
        dir.join("app.json"),
        include_str!("../../../apps/fieldbook/app.json"),
    )
    .unwrap();
    fs::write(
        dir.join("app.contract"),
        concat!(
            include_str!("../../../apps/fieldbook/app.contract"),
            "\npreview \"Add\":\n  FolderIcon(name=\"plus\", size=15)\n"
        ),
    )
    .unwrap();
    let compiled = compile_presentation(dir, None, false, Some("Add")).unwrap();
    let config = MacosAppConfig::load_mapped(dir, Some(&compiled.map)).unwrap();
    assert!(config.workspace.is_none() && !config.store && config.store_sources.is_empty());
    assert_eq!(config.window.width, 1160.);
}
