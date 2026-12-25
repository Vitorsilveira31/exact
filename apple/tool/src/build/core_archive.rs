//! The Cargo command that builds a core product's session archive, and the archive it writes.
use super::core_product::Selected;
use super::*;
use std::process::Command;

/// Map a supported core product piece to its Cargo package and library target name.
fn package_for(piece: &str) -> Option<(&'static str, &'static str)> {
    match piece {
        "session" => Some(("exact-apple-session", "exact_apple_session")),
        "transport" => Some(("exact-apple-transport", "exact_apple_transport")),
        "shown" => Some(("exact-apple-shown", "exact_apple_shown")),
        "inputs" => Some(("exact-apple-inputs", "exact_apple_inputs")),
        _ => None,
    }
}

/// Core products support the session, transport, shown, and inputs archives of the
/// base, typography, native, admission, and vector catalogues, in both release and development builds.
pub(super) fn admit(
    _development: bool,
    catalogue: &str,
    piece: &str,
) -> Result<(&'static str, &'static str)> {
    let base = catalogue.strip_suffix("-images").unwrap_or(catalogue);
    let family = base
        .strip_prefix("rust-vectors")
        .or_else(|| base.strip_prefix("rust"));
    let supported = matches!(family, Some("" | "-typography" | "-native" | "-admission"));
    package_for(piece).filter(|_| supported).ok_or_else(|| {
        Failure::finding(
            format!(
                "a core product's session has no {piece} archive of the {catalogue} catalogue; build this product on the current engine"
            ),
            &build_fix("device"),
        )
    })
}

/// The directory, under a product's own, that its session archive is built in, and the
/// cfg that selects the core in it. The catalogue shares the cfg for fixed text.
pub(super) const DIRECTORY: &str = "rust-core";
const DIRECTORY_TIER2: &str = "rust-core-tier2";
const DYNAMIC_DIRECTORY: &str = "rust-core-dynamic";
const REMAP: [&str; 2] = [
    "--remap-path-prefix=.=exact3",
    "--remap-path-prefix=/rustc/=/rustc/",
];
pub(super) const SELECTS: &str = "exact_core_product";
pub(super) const DYNAMIC: &str = "exact_core_dynamic";
pub(super) const NO_STD: &str = "exact_core_no_std";
const SHARED_SETTINGS: &str = "exact_shared_settings";
pub(super) const TIER2_TEXT: &str = "exact_tier2_text";

fn core_archive_args(directory: &str, target: &str, piece: &str) -> Vec<String> {
    let (package, _) = package_for(piece).expect("admitted core product piece");
    let mut args = strings(&[
        "rustc",
        "--locked",
        "--offline",
        "--message-format=json-render-diagnostics",
    ]);
    args.extend(staticlib_args(target, directory, package));
    args
}

fn recipe_for_plan(directory: &str, plan: &CoreArchivePlan, links: Option<&str>) -> Vec<String> {
    let target = &plan.target;
    let catalogue = &plan.catalogue;
    let piece = plan.piece.as_str();
    let mut args = core_archive_args(directory, target, piece);
    let text = if plan.tier2_stress_lab {
        "tier2-stress-lab"
    } else {
        "tier2-text"
    };
    let actor = !plan.data_actor.is_empty();
    let modules = plan.app_modules;
    let mut features = selected([
        (plan.tier2, text),
        (plan.gestures, "gestures"),
        (modules, "app-modules"),
        (!modules && plan.app_module_views, "app-module-views"),
        (actor, "data-actor"),
        (plan.ibex_carrier && !actor, "ibex-carrier"),
        (plan.clipboard_writer, "clipboard-writer"),
    ])
    .map(|name| {
        if piece == "session" || (name == "clipboard-writer" && matches!(piece, "inputs" | "shown"))
        {
            name.to_owned()
        } else {
            format!("exact-apple-session/{name}")
        }
    })
    .collect::<Vec<_>>();
    let force = |args: &mut Vec<String>, name: &str, value: &str| {
        args.extend([
            "--config".into(),
            format!("env.{name}.value={value:?}"),
            "--config".into(),
            format!("env.{name}.force=true"),
        ]);
    };
    if actor {
        force(&mut args, "EXACT_DATA_ACTOR", &plan.data_actor.join("\n"));
    }
    if plan.worker_haptics {
        features.push("worker-haptics".to_owned());
    }
    if !features.is_empty() {
        args.extend(["--features".into(), features.join(",")]);
    }
    let mut flags: Vec<&str> = Vec::new();
    let product = links.is_some() || plan.text_root || plan.mac_dynamic(links);
    if product {
        flags.extend(REMAP);
    }
    catalogue_flags(&mut flags, catalogue, plan.images);
    // AppKit module packs need these callbacks even without a per-plan links file.
    flags.extend(cfgs([
        (plan.app_http, "exact_app_http"),
        (plan.worlds, "exact_apple_world"),
        (actor, "exact_data_actor"),
        (plan.tier2, TIER2_TEXT),
        (plan.control_label, "exact_control_label"),
        (plan.switch_control, "exact_switch_control"),
        (
            !(plan.system_spacing || plan.development),
            super::NO_SYSTEM_SPACING,
        ),
        (
            plan.app_modules && !(plan.shared_streams || plan.development),
            "exact_no_shared_streams",
        ),
        (plan.date_picker, "exact_date_input"),
        (plan.live_options, "exact_live_options"),
        (plan.grouped_rows, "exact_grouped_rows"),
        (plan.section_reorder, "exact_section_reorder"),
        (plan.root_settings, "exact_root_settings"),
        (plan.watch_state, "exact_watch_state"),
        (plan.wall_clock, "exact_wall_clock"),
    ]));
    if product {
        flags.extend(["--cfg", SELECTS]);
        flags.extend(cfgs([
            (plan.text_root, "exact_text_root"),
            (
                plan.positions
                    && !plan.appkit_host
                    && !plan.development
                    && flags.contains(&"exact_native"),
                "exact_positions",
            ),
            (plan.delivery_check, "exact_delivery_check"),
            // An update can bring Markdown to an app that has none.
            (
                !(plan.markdown_runs
                    || plan.delivery_check
                    || plan.development
                    || plan.appkit_host),
                "exact_no_markdown",
            ),
            (!plan.timer_delays, "exact_literal_timers"),
            (plan.button_metrics, "exact_button_metrics"),
            (plan.sheet_return, "exact_sheet_return"),
            (plan.modal_blur, "exact_modal_blur"),
            (plan.key_routes, "exact_key_routes"),
            (plan.context_events, "exact_context_events"),
            (plan.bar_menus, "exact_bar_menus"),
            (plan.leading_titles, "exact_leading_titles"),
            (plan.header_default, "exact_header_default"),
            (plan.shortcut_rows, "exact_shortcuts"),
            (plan.invokers, "exact_invokers"),
            (plan.arrangement, "exact_arrangement"),
            (plan.hatches, "exact_hatches"),
            (plan.file_picker, "exact_file_input"),
            (plan.file_cancel, "exact_file_cancel"),
            (plan.slider_text, "exact_slider_text"),
            (plan.slider_neutral, "exact_slider_neutral"),
            (plan.bound_path, "exact_bound_path"),
            (plan.vector_clips, "exact_vector_clips"),
            (plan.vector_gradients, "exact_vector_gradients"),
            (plan.field_length, "exact_field_length"),
            (plan.field_decorations, "exact_field_decorations"),
            (plan.inline_atoms, "exact_inline_atoms"),
            (plan.orientationlock, "exact_orientationlock"),
            (plan.playback.audio, "exact_audio"),
            (
                plan.playback.audio_reports || plan.playback.drives_video(),
                "exact_audio_reports",
            ),
            (plan.playback.video_policy, "exact_video_policy"),
            (plan.playback.picture, "exact_video_picture"),
            (plan.playback.now_playing(), "exact_now_playing"),
            (plan.wakelock, "exact_wakelock"),
            (plan.sounds, "exact_sounds"),
            (plan.uses_no_std(), NO_STD),
        ]));
        args.push("--config".into());
        args.push("profile.release.panic=\"abort\"".into());
    }
    if let Some(links) = links {
        force(&mut args, "EXACT_CORE_LINKS", links);
    }
    flags.extend(plan_cfgs(plan));
    flags.extend(host_cfgs(plan, links));
    flags.extend_from_slice(release_size_flags(target, plan.development));
    push_rustflags(&mut args, &flags);
    push_own_std(&mut args, target, plan.development);
    args
}

/// Cargo's arguments for the stampable `dev-device` dynamic-core archive (LLP 1242 D2.2):
/// isolated in `rust-core-dynamic` with `exact_core_dynamic` so per-app core products never
/// depend on `exact-core-link`, `exact-runner`, or `exact-kernel` (P9).
pub(super) fn ios_dynamic_recipe(
    directory: &str,
    target: &str,
    (catalogue, piece): (&str, &str),
    host: &Selected,
) -> Vec<String> {
    let mut args = core_archive_args(directory, target, piece);
    args.extend(strings(&["--config", "profile.release.panic=\"abort\""]));
    let mut flags = REMAP.to_vec();
    flags.extend(cfgs([
        (true, SELECTS),
        (true, DYNAMIC),
        (true, "exact_selection_events"),
        (host.config.sheet_return, "exact_sheet_return"),
        (true, "exact_bar_menus"),
        (true, "exact_leading_titles"),
        (true, "exact_header_default"),
        (true, "exact_arrangement"),
        (true, "exact_sizing_titles"),
        (true, "exact_date_input"),
        (true, "exact_field_length"),
        (true, "exact_popover_side"),
        (true, "exact_text_popover"),
        (true, "exact_background_layers"),
        (true, "exact_wall_clock"),
        (true, "exact_localized"),
        (catalogue.starts_with("rust-vectors"), "exact_bound_path"),
        (catalogue.starts_with("rust-vectors"), "exact_vector_clips"),
        (
            catalogue.starts_with("rust-vectors"),
            "exact_vector_gradients",
        ),
        (true, IOS_DEVELOPMENT),
        (true, "exact_modal_blur"),
        (true, "exact_share_html"),
        (true, "exact_key_routes"),
        (true, "exact_context_events"),
        (true, "exact_press_detail"),
        (true, "exact_advisory"),
        (true, "exact_file_input"),
        (true, "exact_file_cancel"),
        (true, "exact_slider_neutral"),
        (true, "exact_composition"),
        (true, "exact_switch_control"),
        (true, "exact_grouped_rows"),
        (true, "exact_control_label"),
        (true, "exact_section_reorder"),
        (true, "exact_select_control"),
        (true, "exact_live_options"),
        (host.config.app_http, "exact_app_http"),
    ]));
    catalogue_flags(&mut flags, catalogue, host.config.images);
    if flags.contains(&"exact_native") {
        flags.extend(["--cfg", "exact_apple_markdown"]);
    }
    push_rustflags(&mut args, &flags);
    let features = if host.module_host {
        "exact-apple-session/gestures,exact-apple-session/app-modules,exact-apple-session/ibex-carrier,clipboard-writer"
    } else {
        "exact-apple-session/gestures,clipboard-writer"
    };
    args.extend(strings(&["--features", features]));
    args
}

pub(super) fn dynamic_archive(
    out: &Path,
    options: Options,
    (catalogue, piece): (&str, &str),
    host: &Selected,
) -> Result<PathBuf> {
    let (_, library) = admit(options.development, catalogue, piece)?;
    let dir = out.join(DYNAMIC_DIRECTORY);
    let target = catalogue::target(options.simulator);
    let mut args = ios_dynamic_recipe(archive_path(&dir)?, target, (catalogue, piece), host);
    let cargo = catalogue::device_cargo(&root(), &dir, &mut args)?;
    run_archive(cargo, &args, library)
}

pub(super) fn core_directory(out: &Path, tier2: bool) -> PathBuf {
    out.join(if tier2 { DIRECTORY_TIER2 } else { DIRECTORY })
}

fn archive_path(path: &Path) -> Result<&str> {
    path.to_str()
        .ok_or_else(|| "the core product's output path is not UTF-8".into())
}

pub(super) fn core_links(out: &Path, source: &str) -> Result<String> {
    let path = out.join("core-links.rs");
    // Cargo tracks this include! by timestamp. Keep an unchanged archive fresh.
    if fs::read(&path).as_deref().ok() != Some(source.as_bytes()) {
        fs::write(&path, source)?;
    }
    Ok(archive_path(&path)?.to_owned())
}

/// Shared single-archive Apple Core-product recipe plan (`LLP 1252` D1.2, `P11`).
#[derive(Clone, Debug, Default, PartialEq)]
pub struct CoreArchivePlan {
    pub target: String,
    pub deployment_target: Option<String>,
    pub development: bool,
    pub catalogue: String,
    pub piece: String,
    pub images: bool,
    pub worlds: bool,
    pub tier2: bool,
    /// Enable the `gestures` Cargo feature alongside `--cfg exact_apple_world` or
    /// `--cfg exact_tier2_text` when a world or Tier-2 product declares a gesture.
    pub gestures: bool,
    pub tier2_stress_lab: bool,
    /// Whether the plan is one fixed text, which the shared text session shows.
    pub text_root: bool,
    pub literal_colours: bool,
    /// Emit DWARF line tables inside the release staticlib so macOS `dsymutil` captures Rust
    /// symbols before `strip -S -x` strips the shipping executable (`LLP 1258.002` D3).
    pub debug_info: bool,
    /// Enable `Host::Appkit` snapshot validation in `apple/src/snapshot.rs` (`LLP 1258.001` D1).
    pub appkit_host: bool,
    /// A virtualized AppKit list presents a local WebKit document on the worker.
    pub mac_reader: bool,
    pub reader_links: bool,
    pub mac_table: bool,
    pub mac_type_select: bool,
    pub list_selection: bool,
    pub selection_events: bool,
    pub mac_paragraph_menus: bool,
    pub mac_file_drops: bool,
    pub mac_paste: bool,
    pub mac_paste_html: bool,
    pub composition: bool,
    pub field_length: bool,
    pub popover_side: bool,
    pub text_popover: bool,
    pub background_layers: bool,
    pub mac_split_resize: bool,
    pub mac_replacements: bool,
    pub mac_focus: bool,
    pub mac_characters: bool,
    pub mac_text_export: bool,
    pub mac_export_check: bool,
    pub markdown_runs: bool,
    pub geometry_observers: bool,
    /// Swift entry points that need the full session even in the minimal scene catalogue.
    pub host_requires_std: bool,
    pub paint_order: bool,
    pub positions: bool,
    /// Enable `ibex-carrier` when `app.ibc` ships beside `app.contract` (LLP 1208, P9).
    pub ibex_carrier: bool,
    pub app_http: bool,
    /// The `app.ts` sources that share one retained realm (LLP 1192 D1).
    pub data_actor: Vec<String>,
    pub app_modules: bool,
    /// Resources that read one live stream share its provider call (LLP 1172.008.003 D4).
    pub shared_streams: bool,
    pub app_module_views: bool,
    pub worker_haptics: bool,
    pub delivery_check: bool,
    pub clipboard_writer: bool,
    /// The plan binds `wakelock`: the archive compiles its holders (`exact_wakelock`) and
    /// the app links `Wakelock.swift`.
    pub wakelock: bool,
    /// The app links `apple/sound` and the archive hands it the voice table's operations.
    pub sounds: bool,
    pub field_decorations: bool,
    pub inline_atoms: bool,
    pub orientationlock: bool,
    pub playback: crate::admit::Playback,
    pub bar_menus: bool,
    pub leading_titles: bool,
    pub header_default: bool,
    pub shortcut_rows: bool,
    pub button_hints: bool,
    pub press_detail: bool,
    pub invokers: bool,
    pub interest: bool,
    pub arrangement: bool,
    pub hatches: bool,
    pub key_routes: bool,
    /// A `contextmenu` handler outside the links that open a menu.
    pub context_events: bool,
    pub file_picker: bool,
    pub file_cancel: bool,
    pub slider_text: bool,
    pub slider_neutral: bool,
    pub bound_path: bool,
    pub vector_clips: bool,
    pub vector_gradients: bool,
    pub sizing_titles: bool,
    pub date_picker: bool,
    pub control_label: bool,
    pub select_control: bool,
    pub live_options: bool,
    pub switch_control: bool,
    /// Whether a column or a row stands its boxes apart as SwiftUI does.
    pub system_spacing: bool,
    pub grouped_rows: bool,
    pub section_reorder: bool,
    pub localized: bool,
    pub wall_clock: bool,
    pub bundle_version: bool,
    pub button_metrics: bool,
    pub sheet_return: bool,
    pub modal_blur: bool,
    /// A `share` with an HTML version of its text.
    pub share_html: bool,
    pub root_settings: bool,
    pub watch_state: bool,
    /// An AppKit plan that opens a second window and persists root state: its
    /// windows tell each other about a save (`exact_shared_settings`, LLP 1172.009 E7).
    pub shared_settings: bool,
    pub timer_delays: bool,
    pub mac_store: Option<PathBuf>,
    pub mac_store_package: Option<mac_store::Package>,
    /// Names of app calls routed to the native store.
    pub mac_store_sources: Vec<String>,
}

pub(super) fn keyed_translation(plan: &exact_plan::Plan) -> bool {
    use exact_core_plan::BindingKey;
    use exact_plan::RegionKind;
    plan.theme.is_empty()
        && plan.nodes.iter().enumerate().any(|(i, node)| {
            let Some(arm) = node.arm else { return false };
            if node.parent.is_some()
                || node.node_type != exact_schema::NodeType::View as u8
                || !node.handlers.is_empty()
                || !node.bindings.iter().any(|id| {
                    let b = plan.binding(id);
                    b.is_style(exact_schema::StyleId::Translate)
                        && exact_core_plan::literal_value(plan, &b).is_none()
                })
            {
                return false;
            }
            let parent = Some(exact_plan::NodesId(i as u32));
            let arms = std::iter::successors(Some(arm), |&a| plan.region(plan.arm(a).region).arm);
            arms.map(|a| plan.region(plan.arm(a).region).kind)
                .find(|kind| *kind != RegionKind::When)
                == Some(RegionKind::Each)
                && !plan.nodes.iter().any(|n| n.parent == parent)
                && !plan.regions.iter().any(|r| r.parent == parent)
        })
}

impl CoreArchivePlan {
    /// Read the stacking requirement from the same selection the engine will open.
    pub fn emit_links(
        &mut self,
        plan: &exact_plan::Plan,
        tier2: bool,
        scene_admission: Option<bool>,
        gaps: &mut exact_core_link::ProductGaps,
    ) -> std::result::Result<String, String> {
        use exact_core_plan::AdmissionHost::{AppKit, UIKit};
        let (links, mask) = exact_core_link::emit_apple_with_sites(
            plan,
            self.images,
            tier2,
            if self.appkit_host { AppKit } else { UIKit },
            scene_admission,
            self.development,
            gaps,
        )?;
        self.invokers = exact_core_plan::native_tables::uses_invokers(plan);
        self.paint_order = mask & exact_core_plan::PAINT_ORDER != 0;
        Ok(links)
    }

    /// Whether a macOS archive built with `links` reads its links from the plan it opens.
    fn mac_dynamic(&self, links: Option<&str>) -> bool {
        self.appkit_host && self.development && links.is_none()
    }

    /// The minimal generated session omits styled text, identifier and window entry points.
    /// Swift link selection and the archive's Rust flags must agree on this ABI.
    pub fn uses_no_std(&self) -> bool {
        !self.development
            && !self.host_requires_std
            && !self.paint_order
            && !self.bundle_version
            && !self.root_settings
            && !self.button_metrics
            && !self.images
            && !self.worlds
            && !self.tier2
            && !self.gestures
            && !self.ibex_carrier
            && !self.app_modules
            && !self.clipboard_writer
            && self.mac_store.is_none()
            && self.catalogue == "rust"
            && self.piece == "session"
    }
}

/// Build the exact `cargo rustc` arguments for a single Apple Core-product staticlib
/// archive (`session`, `shown`, `inputs`, or `transport`), shared by iOS and macOS (`P11`).
pub fn core_archive_recipe(
    directory: &str,
    plan: &CoreArchivePlan,
    links_path: Option<&str>,
) -> Result<Vec<String>> {
    admit(plan.development, &plan.catalogue, &plan.piece)?;
    let screen = plan.wakelock || plan.orientationlock;
    reject_if!(links_path.is_none() && !plan.mac_dynamic(links_path) && (plan.playback.needs_own_app() || plan.hatches || screen || plan.sounds || plan.shortcut_rows || plan.field_decorations || plan.inline_atoms) =>
        "Generate per-app links for media playback, hatches, shortcuts, field decorations, atom faces, sounds, wakelock or orientationlock.".into());
    let mut args = recipe_for_plan(directory, plan, links_path);
    if plan.debug_info {
        args.extend(strings(&[
            "--config",
            "profile.release.debug=\"line-tables-only\"",
        ]));
    }
    Ok(args)
}

/// The parts of the engine that a plan selects, whether or not its app has a collection.
/// Both archives take them from here. [`host_cfgs`] holds the flags of the ordinary archive
/// alone: the engine behind a collection has such a part in any case, or the app's check
/// refuses it beside a collection.
pub(super) fn plan_cfgs(plan: &CoreArchivePlan) -> impl Iterator<Item = &'static str> {
    let mac = plan.appkit_host;
    cfgs([
        (plan.select_control, "exact_select_control"),
        (plan.button_hints, "exact_advisory"),
        (plan.press_detail, "exact_press_detail"),
        (plan.localized, "exact_localized"),
        (plan.bundle_version, "exact_bundle_version"),
        (plan.literal_colours, "exact_no_scene_colours"),
        (mac, "exact_host_appkit"),
        (mac && plan.interest, "exact_interest"),
        (plan.popover_side, "exact_popover_side"),
        (plan.text_popover, "exact_text_popover"),
        (plan.background_layers, "exact_background_layers"),
        (plan.geometry_observers, "exact_geometry_observers"),
        (mac && plan.mac_paragraph_menus, "exact_mac_paragraph_menus"),
        (mac && plan.mac_focus, "exact_mac_focus"),
        (mac && plan.mac_characters, "exact_mac_characters"),
        (mac && plan.mac_table, "exact_mac_table"),
        (mac && plan.mac_type_select, "exact_mac_type_select"),
        (plan.list_selection, "exact_list_selection"),
    ])
}

fn host_cfgs(
    plan: &CoreArchivePlan,
    links_path: Option<&str>,
) -> impl Iterator<Item = &'static str> {
    let inputs = plan.piece == "inputs";
    let calls = inputs && (plan.ibex_carrier || plan.mac_store.is_some());
    let mac = plan.appkit_host;
    cfgs([
        (!mac && plan.development, IOS_DEVELOPMENT),
        (plan.mac_store.is_some(), "exact_mac_store"),
        (plan.mac_dynamic(links_path), DYNAMIC),
        (
            plan.development && links_path.is_some(),
            "exact_core_development",
        ),
        (
            mac && plan.development && links_path.is_none(),
            "exact_names_issuers",
        ),
        (mac && plan.shared_settings, SHARED_SETTINGS),
        (plan.markdown_runs, "exact_apple_markdown"),
        (plan.share_html, "exact_share_html"),
        (plan.selection_events, "exact_selection_events"),
        (plan.composition, "exact_composition"),
        (plan.sizing_titles, "exact_sizing_titles"),
        (mac && plan.selection_events, "exact_mac_selection"),
        (mac && plan.mac_file_drops, "exact_mac_file_drops"),
        (mac && plan.mac_paste, "exact_mac_paste"),
        (mac && plan.mac_paste_html, "exact_mac_paste_html"),
        (mac && plan.mac_split_resize, "exact_mac_split_resize"),
        (mac && plan.mac_replacements, "exact_mac_replacements"),
        (mac && plan.mac_text_export, "exact_mac_text_export"),
        (mac && plan.mac_export_check, "exact_mac_export_check"),
        (mac && plan.mac_reader, "exact_mac_reader"),
        (mac && plan.reader_links, "exact_reader_links"),
        (mac && inputs && plan.app_modules, "exact_mac_modules"),
        (
            mac && calls && plan.data_actor.is_empty(),
            "exact_mac_calls",
        ),
    ])
}

/// Compile one Apple Core-product staticlib archive for `plan` (e.g. `aarch64-apple-darwin`
/// on macOS) and return the path Cargo emitted (`LLP 1252` D1.2, `P11`). A macOS development
/// archive without `links_source` opens any plan (`LLP 1252` D1.3).
pub fn build_target_core_archive(
    out: &Path,
    plan: &CoreArchivePlan,
    links_source: Option<&str>,
) -> Result<PathBuf> {
    let (_, library) = admit(plan.development, &plan.catalogue, &plan.piece)?;
    fs::create_dir_all(out)?;
    let (cargo, args) = archive_command(out, plan, links_source)?;
    run_archive(cargo, &args, library)
}

/// What to say before the first compile of a macOS host, which is silent for minutes.
pub(super) fn first_host(plan: &CoreArchivePlan, directory: &Path) -> Option<&'static str> {
    (plan.appkit_host && !directory.exists()).then_some(match plan.tier2 {
        true => "exact: compiling a macOS host that shapes this app's text. This takes a few minutes the first time",
        false => "exact: compiling a macOS host. This takes a few minutes the first time",
    })
}

pub(super) fn archive_command(
    out: &Path,
    plan: &CoreArchivePlan,
    links_source: Option<&str>,
) -> Result<(Command, Vec<String>)> {
    let generated = links_source
        .map(|source| core_links(out, source))
        .transpose()?;
    let directory = match plan.mac_dynamic(links_source) {
        true => out.join(DYNAMIC_DIRECTORY),
        false => core_directory(out, plan.tier2),
    };
    if let Some(first) = first_host(plan, &directory) {
        eprintln!("{first}");
    }
    let mut args = core_archive_recipe(archive_path(&directory)?, plan, generated.as_deref())?;
    let mut cargo = catalogue::device_cargo(&root(), &directory, &mut args)?;
    if let Some(store) = &plan.mac_store {
        if let Some(package) = &plan.mac_store_package {
            package.link(out, plan, &mut cargo, &mut args)?;
        }
        cargo
            .env("EXACT_MAC_STORE", store)
            .env("EXACT_MAC_STORE_SOURCES", plan.mac_store_sources.join("\n"));
    }
    if let Some(deploy) = &plan.deployment_target {
        cargo.env("MACOSX_DEPLOYMENT_TARGET", deploy);
    }
    Ok((cargo, args))
}

pub(super) fn run_archive(cargo: Command, args: &[String], library: &str) -> Result<PathBuf> {
    let messages = catalogue::run_recipe_command(&root(), cargo, "cargo", args)?;
    artifact_archive(&messages, library)
        .ok_or_else(|| Failure::Internal(format!("Cargo reported no {library} archive")))
}

// Escapes can hide a matching name or reason from the plain-text filter.
pub(super) fn artifacts<'a>(
    messages: &'a str,
    needle: &'a str,
) -> impl Iterator<Item = serde_json::Value> + 'a {
    messages
        .lines()
        .filter(move |line| {
            line.contains('\\') || line.contains(needle) && line.contains("\"compiler-artifact\"")
        })
        .filter_map(|line| serde_json::from_str::<serde_json::Value>(line).ok())
        .filter(|row| row["reason"] == "compiler-artifact")
}

pub(super) fn archives<'a>(
    messages: &'a str,
    library: &'a str,
) -> impl Iterator<Item = PathBuf> + 'a {
    artifacts(messages, library)
        .filter(move |row| row["target"]["name"] == library)
        .filter_map(static_archive)
}

pub(super) fn static_archive(row: serde_json::Value) -> Option<PathBuf> {
    row["filenames"]
        .as_array()?
        .iter()
        .filter_map(|path| path.as_str())
        .map(Path::new)
        .find(|path| path.extension().is_some_and(|ext| ext == "a"))
        .map(Path::to_path_buf)
}

/// The chosen static library, where Cargo's own messages say it wrote it.
pub(super) fn artifact_archive(messages: &str, library: &str) -> Option<PathBuf> {
    archives(messages, library).last()
}
