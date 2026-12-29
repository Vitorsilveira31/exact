//! An origin product links a session archive of its own.

use super::*;
use crate::selection::{OriginArchive, OriginCollection};

pub(super) const RESOURCE: &str = "origin.plan";
const ARCHIVE: &str = "exact_apple_origin";
pub(super) const START: &str = "_exact_apple_origin_start";

impl OriginArchive {
    pub(super) fn colour_suffix(self) -> String {
        selected([
            (self.code.theme_modes, "-theme-modes"),
            (self.code.dials, "-dials"),
        ])
        .collect()
    }

    pub(crate) fn with_updates(mut self, updates: bool) -> Self {
        self.code.paged |= updates;
        self.code.rereads |= updates;
        self.code.shared_answers |= updates;
        self.bundle_version |= updates;
        self
    }
}

/// Both the registry reader and the nested account reader use this archive's code storage.
pub(super) fn select_code(cargo: &mut std::process::Command, archive: OriginArchive) {
    cargo.env("EXACT_ORIGIN_CODE", archive.code.to_string());
}

/// Link the Notebook origin product for SDK qualification and size recording.
#[doc(hidden)]
pub fn build(options: Options) -> Result<Product> {
    reject_if!(options.reference || options.development =>
        "origin qualification requires a release host");
    link_notebook(options, BuildAction::LinkOrigin)
}

#[derive(Clone, Copy)]
pub(super) struct Probe<'a> {
    pub name: &'a str,
    pub source: &'a Path,
}

pub(super) fn qualification<'a>(action: &BuildAction<'a>) -> (bool, Option<Probe<'a>>) {
    match action {
        BuildAction::LinkOrigin => (true, None),
        BuildAction::LinkOriginProbe(probe) => (true, Some(*probe)),
        #[cfg(test)]
        BuildAction::OriginLinkSeed { origin, .. } => (*origin, None),
        _ => (false, None),
    }
}

/// Build simulator-only instrumentation with the release flags and a separate bundle identity.
#[doc(hidden)]
pub fn build_probe(name: &str, source: &Path) -> Result<Product> {
    reject_if!(name.is_empty()
        || !name
            .bytes()
            .all(|byte| byte.is_ascii_lowercase() || byte.is_ascii_digit() || byte == b'-') =>
        "choose a nonempty probe name with lowercase letters, digits or hyphens".into());
    link_notebook(
        Options::release(true),
        BuildAction::LinkOriginProbe(Probe { name, source }),
    )
}

fn link_notebook(options: Options, action: BuildAction<'_>) -> Result<Product> {
    let source = root().join("apps/notes/fixtures/local/app.contract");
    options.link_standalone("notebook", &source, action)
}

pub(super) fn target_flags(plan: &CoreArchivePlan) -> Vec<&'static str> {
    let mut flags = Vec::new();
    catalogue_flags(&mut flags, &plan.catalogue, plan.images);
    let markdown = plan.appkit_host && flags.contains(&"exact_native");
    flags.extend(core_product::plan_cfgs(plan));
    flags.extend(cfgs([
        (
            !(plan.system_spacing || plan.development),
            super::NO_SYSTEM_SPACING,
        ),
        // A local collection samples its own clock. The account door opens
        // each engine with the session clock, which also reads the languages.
        (
            plan.piece == "account-origin" && plan.localized,
            "exact_wall_clock",
        ),
        (plan.root_settings, "exact_root_settings"),
        (markdown, "exact_apple_markdown"),
        (plan.interest, "exact_invokers"),
    ]));
    flags
}

pub(super) fn target_directory(
    out: &Path,
    selected: OriginArchive,
    timer: bool,
    plan: &CoreArchivePlan,
    flags: &[&str],
) -> PathBuf {
    let private = std::env::var_os("EXACT_HOURLY_PRIVATE_TARGET").map(PathBuf::from);
    let mut directory =
        archive_directory(out, private.as_deref(), false, (selected.collection, timer));
    directory.as_mut_os_string().push(selected.colour_suffix());
    if !flags.is_empty() || plan.debug_info {
        // Each set of choices has a folder of its own, so a change of plan rebuilds nothing else.
        let choices = [
            plan.development,
            plan.debug_info,
            plan.app_module_views,
            plan.account_windows,
        ];
        let set = format!("{flags:?}{choices:?}");
        let set = exact_apple_stamp::host_manifest::sha256_hex(set.as_bytes());
        directory
            .as_mut_os_string()
            .push(format!("-{}-{}", plan.catalogue, &set[..12]));
    }
    directory
        .as_mut_os_string()
        .push(super::streams::archive_suffix(&plan.event_streams));
    directory
}

/// Build the `exact-apple-origin` staticlib archive for a specific target triple (`aarch64-apple-darwin`
/// on macOS) with the plan's selected scene catalogue (`vectors`, `images`, `native_hints`,
/// `typography`, `scene_admission`) and return its path (`LLP 1252` Slice 2).
pub fn build_target_origin_archive_with_options(
    out: &Path,
    envelope: &[u8],
    timer: bool,
    plan: &CoreArchivePlan,
) -> Result<(PathBuf, String, String)> {
    let selected = OriginArchive::for_envelope(envelope)?;
    let mut flags = target_flags(plan);
    let directory = target_directory(out, selected, timer, plan, &flags);
    let dir_str = directory
        .to_str()
        .ok_or("the origin output path is not UTF-8")?;
    let account = plan.piece == "account-origin";
    let (package, library) = if account {
        ("exact-apple-account-origin", "exact_apple_account_origin")
    } else {
        ("exact-apple-origin", ARCHIVE)
    };
    let mut args = rust_archive_in(&plan.target, dir_str, package);
    if !account {
        args.extend(strings(selected.collection.features()));
        if timer {
            args.extend(strings(&["--features", "timer"]));
        }
        if plan.app_module_views {
            args.extend(strings(&[
                "--features",
                "exact-apple-session/app-module-views",
            ]));
        }
    }
    super::streams::archive(&plan.event_streams, &mut args, &mut flags);
    if plan.account_windows {
        args.extend(strings(&["--features", "windows"]));
    }
    if plan.debug_info {
        args.push("--config".into());
        args.push("profile.release.debug=\"line-tables-only\"".into());
    }
    flags.extend_from_slice(release_size_flags(&plan.target, plan.development));
    push_rustflags(&mut args, &flags);
    push_own_std(&mut args, &plan.target, plan.development);
    args.push("--message-format=json-render-diagnostics".into());
    let mut cargo = catalogue::device_cargo(&root(), Path::new(dir_str), &mut args)?;
    select_code(&mut cargo, selected);
    if let Some(deploy) = &plan.deployment_target {
        cargo.env("MACOSX_DEPLOYMENT_TARGET", deploy);
    }
    let archive_path = core_product::run_archive(cargo, &args, library)?;
    return_if!(account => Ok((archive_path, String::new(), String::new())));
    let ((reg_h, reg_swift), _) = crate::selection::swift_origin_registry(envelope)?;
    let reg_swift = reg_swift
        .replace("import UIKit\n", "import AppKit\n")
        .replace(
            "extension SessionView { func presentEntries() throws {} }\n",
            "",
        );
    Ok((archive_path, reg_h, reg_swift))
}

/// The archive an origin product links: an account product's own unit in place of the
/// origin archive, so one origin archive carries the session's entries.
pub(super) fn product_archive(
    out: &Path,
    target: &str,
    catalogue: &str,
    piece: &str,
    (probe, origin, hooks): (bool, &origin::Origin, &swift_hooks::SwiftHooks),
    updates: bool,
    development: bool,
) -> Result<PathBuf> {
    let selected = origin.archive.with_updates(updates);
    match origin.account {
        Some(_) => delivery::build_archive(
            target,
            "account-origin",
            Some(account_archive(catalogue, selected, origin, hooks)),
            development,
        ),
        None => archive(
            out,
            (target, development),
            catalogue,
            piece,
            (probe, selected, hooks),
        ),
    }
}

pub(super) fn account_archive<'a>(
    catalogue: &'a str,
    archive: OriginArchive,
    origin: &'a origin::Origin,
    hooks: &swift_hooks::SwiftHooks,
) -> delivery::AccountArchive<'a> {
    delivery::AccountArchive {
        catalogue,
        archive,
        origin,
        update_script: hooks.checks_script(),
        button_hints: hooks.button_hints,
        access_options: hooks.access_options,
        list_rotors: hooks.list_rotors,
        accessibility_actions: hooks.accessibility_actions,
        access_focus: hooks.access_focus,
        focus_pairs: hooks.focus_pairs,
        access_disabled: hooks.access_disabled,
        link_moves: hooks.link_moves,
        drag_results: hooks.drag_results,
        press_detail: hooks.press_detail,
        pointer_events: hooks.pointer_events,
        pointer_samples: hooks.pointer_samples,
        context_events: hooks.context_events,
        apple_backdrop: hooks.apple_backdrop,
        popover_side: hooks.popover_side,
        popover_anchor: hooks.popover_anchor,
        popover_rect: hooks.popover_rect,
        background_layers: hooks.background_layers,
        live_options: hooks.live_options,
        search_tokens: hooks.owner.search_tokens,
    }
}

pub(super) fn archive(
    out: &Path,
    target: (&str, bool),
    catalogue: &str,
    piece: &str,
    selection: (bool, OriginArchive, &swift_hooks::SwiftHooks),
) -> Result<PathBuf> {
    let (cargo, args) = command(out, target, (catalogue, piece), selection)?;
    core_product::run_archive(cargo, &args, ARCHIVE)
}

pub(super) fn command(
    out: &Path,
    (target, development): (&str, bool),
    (catalogue, piece): (&str, &str),
    (probe, selected, hooks): (bool, OriginArchive, &swift_hooks::SwiftHooks),
) -> Result<(std::process::Command, Vec<String>)> {
    let mut flags = Vec::new();
    let images = selected.list_selection && hooks.images;
    catalogue_flags(&mut flags, catalogue, images);
    let needs_native = selected.list_selection
        || selected.markdown_runs
        || selected.slider_limits
        || hooks.list_rotors
        || selected.keyboard_context
        || selected.suggestions
        || hooks.gestures
        || hooks.select_control
        || hooks.apple_backdrop
        || hooks.press_detail
        || hooks.context_events
        || hooks.pointer_events
        || hooks.access_focus;
    // Native controls also carry typography, including the line height for system gaps.
    let supported = (!needs_native || flags.contains(&"exact_native"))
        && (!(selected.system_spacing || selected.text_language)
            || flags.contains(&"exact_typography"));
    reject_if!(!supported || !matches!(piece, "shown" | "inputs") =>
        "The iOS collection host needs the shown or inputs archive, but this plan selects {catalogue}/{piece}.");
    let private = std::env::var_os("EXACT_HOURLY_PRIVATE_TARGET").map(PathBuf::from);
    let mut directory = archive_directory(
        out,
        private.as_deref(),
        probe,
        (selected.collection, hooks.clock),
    );
    directory.as_mut_os_string().push(selected.colour_suffix());
    if images {
        directory.as_mut_os_string().push("-img");
    }
    if catalogue != "rust" {
        directory.as_mut_os_string().push(format!("-{catalogue}"));
    }
    if hooks.gestures {
        directory.as_mut_os_string().push("-gestures");
    }
    for (needed, suffix, flag) in [
        (development, "-development", IOS_DEVELOPMENT),
        (selected.widget_values, "-widgets", "exact_widget_values"),
        (hooks.link_moves, "-link-moves", "exact_link_drags"),
        (hooks.drag_results, "-drag-results", "exact_drag_results"),
        (selected.markdown_runs, "-markdown", "exact_apple_markdown"),
        (hooks.select_control, "-select", "exact_select_control"),
        (hooks.owner.search_tokens, "-tokens", "exact_search_tokens"),
        (hooks.live_options, "-live-options", "exact_live_options"),
        (hooks.press_detail, "-press-detail", "exact_press_detail"),
        (
            hooks.apple_backdrop,
            "-apple-backdrop",
            "exact_apple_backdrop",
        ),
        (hooks.popover_side, "-popover-side", "exact_popover_side"),
        (
            hooks.popover_anchor,
            "-popover-anchor",
            "exact_popover_anchor",
        ),
        (hooks.popover_rect, "-popover-rect", "exact_popover_rect"),
        (
            hooks.background_layers,
            "-background-layers",
            "exact_background_layers",
        ),
        (hooks.pointer_events, "-pointer", "exact_pointer_events"),
        (hooks.pointer_samples, "-samples", "exact_pointer_samples"),
        (hooks.context_events, "-context", "exact_context_events"),
        (hooks.button_hints, "-advisory", "exact_advisory"),
        (hooks.access_options, "-access", "exact_access_options"),
        (hooks.list_rotors, "-list-rotors", "exact_list_rotors"),
        (
            hooks.accessibility_actions,
            "-access-actions",
            "exact_accessibility_actions",
        ),
        (hooks.access_focus, "-access-focus", "exact_access_focus"),
        (hooks.focus_pairs, "-focus-pairs", "exact_focus_pairs"),
        (
            hooks.access_disabled,
            "-access-disabled",
            "exact_access_disabled",
        ),
        (
            selected.button_subtitles,
            "-subtitles",
            "exact_button_subtitles",
        ),
        (selected.root_settings, "-settings", "exact_root_settings"),
        (selected.localized, "-localized", "exact_localized"),
        (selected.text_language, "-language", "exact_text_language"),
        (selected.box_edges, "-box-edges", "exact_box_edges"),
        (selected.scroll_clip, "-scroll-clip", "exact_scroll_clip"),
        (selected.scroll_zoom, "-scroll-zoom", "exact_scroll_zoom"),
        (selected.inset_clip, "-inset-clip", "exact_inset_clip"),
        (
            selected.text_size_limit,
            "-text-size",
            "exact_text_size_limit",
        ),
        (
            selected.conditional_pan || development,
            "-conditional-pan",
            "exact_layout_pan",
        ),
        (
            selected.slider_limits,
            "-slider-limits",
            "exact_slider_limits",
        ),
        (
            selected.keyboard_context,
            "-keyboard-context",
            "exact_keyboard_context",
        ),
        (selected.suggestions, "-suggestions", "exact_suggestions"),
        (
            selected.shared_labels,
            "-shared-labels",
            "exact_shared_labels",
        ),
        (selected.list_pins, "-list-pins", "exact_list_pins"),
        (selected.bundle_version, "-version", "exact_bundle_version"),
        (
            selected.list_selection,
            "-list-selection",
            "exact_list_selection",
        ),
    ] {
        if needed {
            directory.as_mut_os_string().push(suffix);
            flags.extend(["--cfg", flag]);
        }
    }
    if selected.system_spacing {
        directory.as_mut_os_string().push("-spacing");
    } else {
        flags.extend(["--cfg", NO_SYSTEM_SPACING]);
    }
    let directory = directory
        .to_str()
        .ok_or("the origin output path is not UTF-8")?;
    let mut args = rust_archive_in(target, directory, "exact-apple-origin");
    if probe {
        args.extend(strings(&["--features", "startup-probe"]));
    }
    args.extend(strings(selected.collection.features()));
    if hooks.clock {
        args.extend(strings(&["--features", "timer"]));
    }
    if hooks.gestures {
        args.extend(strings(&["--features", "exact-apple-session/gestures"]));
    }
    flags.extend_from_slice(release_size_flags(target, development));
    push_rustflags(&mut args, &flags);
    push_own_std(&mut args, target, development);
    args.push("--message-format=json-render-diagnostics".into());
    let mut cargo = catalogue::device_cargo(&root(), Path::new(directory), &mut args)?;
    select_code(&mut cargo, selected);
    Ok((cargo, args))
}

pub(super) fn archive_directory(
    out: &Path,
    private: Option<&Path>,
    probe: bool,
    (collection, timer): (OriginCollection, bool),
) -> PathBuf {
    let name = match collection {
        OriginCollection::Flat => "rust-origin",
        OriginCollection::Projected => "rust-origin-projected",
        OriginCollection::Notebook => "rust-origin-notebook",
    };
    let name = if timer {
        format!("{name}-timer")
    } else {
        name.to_owned()
    };
    match private {
        Some(private) if probe => private.join(format!("{name}-probes")),
        Some(private) => private.join(name),
        None if probe => product_directory("simulator-notebook-origin-probes").join(name),
        None => out.join(name),
    }
}

pub(super) fn link(args: &mut Vec<String>, bundle: &Path, origin: &origin::Origin) -> Result<()> {
    let start = match origin.account {
        Some(_) => super::account_origin::START,
        None => START,
    };
    args.extend(strings(&["-Xlinker", "-u", "-Xlinker", start]));
    fs::write(bundle.join(RESOURCE), &origin.envelope).map_err(Into::into)
}

pub fn identifiers(header: &mut String, swift: &mut String) {
    *header += "ExactIdentifierCursor *exact_origin_view_identifiers(void *, ExactIdentifierCursor *, void *, ExactIdentifierReceive);\n";
    *swift += "let exact_session_identifiers = exact_origin_view_identifiers\n";
}

/// Session aliases shared by the AppKit and UIKit Origin hosts.
pub fn origin_session_links(header: &mut String, swift: &mut String, clock: bool) {
    *header += "#include \"Origin.h\"\n";
    if clock {
        *header += "bool exact_origin_view_live_clock(void *, double (*)(void));\n";
        *header += "bool exact_origin_view_deadline(void *, double, double *, double *);\n";
        *header += "bool exact_origin_view_wake(void *, double);\n";
    }
    let mut alias = |name: &str| {
        use std::fmt::Write;
        let _ = writeln!(swift, "let exact_session_{name} = exact_origin_view_{name}");
    };
    for name in [
        "resize",
        "run",
        "take",
        "free",
        "error",
        "acknowledge",
        "refuse",
        "scrolled",
        "press",
        "text",
    ] {
        alias(name);
    }
    if clock {
        for name in ["live_clock", "deadline", "wake"] {
            alias(name);
        }
    }
}

pub(super) fn startup(
    header: &mut String,
    swift: &mut String,
    sources: &mut Vec<PathBuf>,
    options: Options,
    clock: bool,
    probe: Option<Probe<'_>>,
    account: Option<(&str, bool)>,
) {
    if let Some((record, windows)) = account {
        return super::account_origin::startup(header, swift, sources, record, windows);
    }
    origin_session_links(header, swift, clock);
    if options.development {
        *header += "bool exact_origin_view_development_sites(void *, const uint8_t *, size_t);\n";
        *swift += r#"let exact_session_development_sites = exact_origin_view_development_sites
@MainActor func installOriginSites(_: OriginStartup, _ session: UnsafeMutableRawPointer) throws {
  try SessionView.installDevelopmentSites(session)
}
"#;
    }
    *swift += r#"@inline(__always) func appSceneDelegate(_: SceneDelegate.Type) -> AnyClass { OriginStartup.self }
@inline(__always) func defersAppSession(_: SessionView.Type) -> Bool { true }
func createAppSession(_ b: UnsafePointer<UInt8>?, _ n: Int, _ id: UInt64, _ w: Float, _ h: Float, _ font: Float, _ openAtCreation: Bool = true) -> UnsafeMutableRawPointer? { preconditionFailure("mount a certified origin session") }
let exact_session_scroll_quiet = exact_origin_view_scroll_quiet
let exact_session_scroll_interactive = exact_origin_view_scroll_interactive
let exact_session_take_renewed = exact_origin_view_take_renewed
"#;
    if options.simulator {
        *header += "#include \"Clock.h\"\n";
        sources.push(root().join("apple/tool/tests/origin/Observe.swift"));
    } else {
        *swift += "@inline(__always) func originStartupWitness(_ startup: OriginStartup, _ event: String) {}\n";
    }
    if let Some(probe) = probe {
        *header += include_str!("../../tests/origin/Probe.h");
        sources.push(probe.source.to_owned());
    } else {
        sources.push(root().join("apple/swift/OriginStartup.swift"));
        if options.simulator {
            *swift += "@inline(__always) func originProbeControl(_ startup: OriginStartup, _ control: OriginProbeControl) {}\n";
            *swift += "@inline(__always) func originProbeDraft(_ app: SessionView, _ draft: UITextField) {}\n";
            *swift +=
                "@inline(__always) func originProbeTouch(_ app: SessionView, _ name: String) {}\n";
            *swift += "@inline(__always) func originProbeBackground(_ app: SessionView) {}\n";
        }
        *swift += "@inline(__always) func originProbeReading(_ startup: OriginStartup) -> [String: Any] { [:] }\n@inline(__always) func originProbeTeardown(_ startup: OriginStartup, _ write: @escaping () -> Void) {}\n";
    }
}
