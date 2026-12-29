//! Pure shared macOS target admission check (`LLP 1258.003` D4.2/D4.3, `P11`).
//!
//! Invoked by both `exact build macos` (`build_app`) and `exact check macos` so target-specific
//! refusals share one single source of truth without spawning `cargo` or `swiftc`.

use crate::{build::select_for_plan, MacosAppConfig};
use exact_apple_tool::admit::format_refusal_guidance;
use exact_apple_tool::build::{account_origin, clipboard::clipboard_writer, native_views::local};
use exact_apple_tool::{reject_if, selection};
use exact_core_plan::{hosts_spinbutton, AdmissionSite, BindingKey};
use exact_diag::Range;
use exact_plan::Plan;
use std::collections::{BTreeMap, BTreeSet};
use std::path::Path;

pub const VIEWER_STANDALONE: &str =
    "Use file_handlers in a standalone Mac app or remove the handlers.";

/// Check the complete AppKit presentation, including uses outside the candidate subtree.
pub fn select_scroll_views(plan: &mut Plan, map: &contract::SourceMap) {
    let inspect = macos_checker(
        map.compiled_app_root(),
        Some(map),
        false,
        false,
        false,
        false,
    );
    map.select_native_scroll_views(plan, "macos", inspect);
}

/// The warning for an app whose `persist` states macOS neither saves nor reads.
pub fn unsaved(plan: &Plan) -> Option<&'static str> {
    (plan.app_id.is_empty() && plan.root_settings_required()).then_some(
        "macOS saves a `persist` state only for an app with an `app.id`. This app has none, so each launch starts from the declared value, and the app is not told. Give it one in app.json, as in `{ \"app\": { \"id\": \"com.example.notes\", \"name\": \"Notes\" } }`.",
    )
}

/// Prints that warning for a development app's first generation. A later one is a rebuild.
pub(crate) fn warn_unsaved(plan: &Plan, generation: Option<u64>) {
    if let Some(message) = unsaved(plan).filter(|_| generation.is_none_or(|id| id == 1)) {
        eprintln!("exact dev (macOS) warning: {message}");
    }
}

/// One structured macOS target admission refusal with actionable guidance.
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct MacosAdmissionRefusal {
    pub key: Option<String>,
    pub sites: BTreeSet<AdmissionSite>,
    pub message: String,
    pub guidance: Option<String>,
    pub gaps: Option<Box<exact_core_link::AppkitGaps>>,
    /// The place in `app.ts`, whose file is relative to the app.
    pub range: Option<Range>,
}

impl From<String> for MacosAdmissionRefusal {
    fn from(message: String) -> Self {
        Self {
            message,
            ..Default::default()
        }
    }
}

pub(super) fn keyed(key: impl Into<String>, message: impl Into<String>) -> MacosAdmissionRefusal {
    MacosAdmissionRefusal {
        key: Some(key.into()),
        message: message.into(),
        ..Default::default()
    }
}

pub fn admit_collection(compiled: &contract::CompiledCollection) -> Result<(), String> {
    collection_product(compiled).map(drop)
}

pub(crate) fn collection_product(
    compiled: &contract::CompiledCollection,
) -> Result<Option<account_origin::Account>, String> {
    let dir = compiled.map.compiled_app_root();
    let collection = &compiled.plan;
    let Some(account) = account_origin::select(dir, collection)? else {
        return exact_origin_start::check_installation_directory(collection, &compiled.directory)
            .map(|_| None)
            .map_err(|failure| format!("On macOS, {}", failure.message()));
    };
    let config = MacosAppConfig::load(dir)?;
    let plan = collection.plan();
    let selected = crate::select::select_with_modules(
        plan,
        &config,
        false,
        local::has_views(plan),
        local::has_calls(plan),
        true,
    );
    let name = &collection.declaration().name;
    reject_if!(dir.join("app.ibc").is_file() =>
        "Remove bundled `app.ibc` from the macOS account collection `{name}`.");
    reject_if!(selected.workspace
        || selected.keep_running
        || selected.accessory
        || crate::launches_documents(&contract::Manifest::read(dir)?.json) =>
        "The macOS account collection `{name}` supports plain windows. Remove workspaces and document windows. Leave keepRunning and accessory off.");
    reject_if!(selected.multi_window && selected.window_name =>
        "The windows of the macOS account collection `{name}` have no name to read. Remove `exactPage().name`.");
    reject_if!(dir.join("delivery.json").exists()
        || dir.join("app.ts").exists()
        || config.store
        || crate::build::app_has_worlds(dir)? =>
        "Remove delivery.json, app.ts, worlds, surfaces and host.macos.store from the macOS account collection `{name}`.");
    use exact_core_plan::{native_tables::literal_string, BindingKey};
    for binding in plan
        .bindings
        .iter()
        .filter(|b| b.is_prop(exact_schema::PropId::Target))
    {
        let placement = match literal_string(plan, binding.expr) {
            Some("_exact_tab") => "tab",
            Some("_exact_separate") => "separate",
            _ => continue,
        };
        return Err(format!(
            r#"The macOS account collection `{name}` cannot open `window="{placement}"`. Use an internal link with `target="_blank"` and no press handler."#
        ));
    }
    reject_if!(selected.hrefs =>
        "In the macOS account collection `{name}`, use an internal link with target=\"_blank\" and no press handler, or a button with openWindow.");
    reject_if!(selected.native_events
        || selected.host_commands
        || selected.custom_fonts
        || selected.archive_plan.ibex_carrier
        // `selected.nav_chrome` is also true for header buttons alone, which this app can show.
        || selection::navigation_chrome(plan)
        || selected.webview
        || selected.video
        || selected.audio
        || selected.menus
        || selected.viewport =>
        "The macOS account collection `{name}` supports plain text, input, buttons and lists. Remove native controls and events, custom fonts, host commands, app sources, navigation bars, embedded pages, audio, video, menus and viewport reads.");
    exact_core_link::admit_ios_account(plan)?;
    Ok(Some(account))
}

pub(super) fn granted(dir: &Path, name: &str) -> Result<bool, String> {
    Ok(contract::Manifest::read(dir)?.json["grants"]
        .as_array()
        .is_some_and(|grants| grants.iter().any(|g| g == name)))
}

/// Checks whether `plan` at `app_dir` is admitted for native macOS without invoking Cargo or Swift.
pub fn admit_plan(plan: &Plan, app_dir: &Path, is_origin: bool) -> AdmissionResult {
    check_macos_plan(plan, app_dir, None, is_origin, true)
}

/// Opening a list at its end needs the scene consumer of placement requests, which only a
/// standalone product with a captured session links (LLP 1172.002.001). Following later
/// appends needs no consumer.
pub(crate) fn check_list_placement(plan: &Plan, linked: bool) -> Result<(), MacosAdmissionRefusal> {
    if linked || !exact_core_plan::lists::starts_at_end(plan) {
        return Ok(());
    }
    Err(keyed(
        "list.window-policy",
        r#"Opening a list with scroll-start="end" requires a standalone AppKit product with list placement. Use scroll-start="start" in a shared host."#,
    ))
}

fn audio_level_refusal(plan: &Plan, is_origin: bool) -> Option<MacosAdmissionRefusal> {
    match exact_apple_tool::admit::reads_audio_level(plan) {
        Err(message) => Some(keyed("module.playbackLevel", message)),
        Ok(true) if is_origin => Some(keyed(
            "module.playbackLevel",
            "Build a standalone Mac app to read playbackLevel.",
        )),
        _ => None,
    }
}

// A computed id can resolve only at presentation. It admits a literal that names no other
// element, because the file input could have that id.
fn file_picker_targets(plan: &Plan) -> bool {
    use exact_apple_tool::admit::{inactive_site, last_prop};
    use exact_core_plan::BindingKey;
    use exact_plan::{NodesId, Opcode, StrId};
    let files: BTreeSet<_> = exact_core_plan::file_inputs(plan).map(|id| id.0).collect();
    let (mut ids, mut others, mut computed) = (BTreeSet::new(), BTreeSet::new(), false);
    for (i, node) in plan.nodes.iter().enumerate() {
        let id = NodesId(i as u32);
        let Some(binding) = last_prop(plan, &node, exact_schema::PropId::Id) else {
            continue;
        };
        if inactive_site(plan, id) {
            continue;
        }
        match (files.contains(&id.0), binding.direct_text(plan)) {
            (true, Some(name)) => _ = ids.insert(name),
            (true, None) => computed = true,
            (false, Some(name)) => _ = others.insert(name),
            (false, None) => {}
        }
    }
    if ids.is_empty() && !computed {
        return false;
    }
    let mut supported = true;
    plan.each_code(&mut |code| {
        let mut joins = BTreeSet::new();
        let mut literal = None;
        for ins in exact_plan::bytecode::instructions(&plan.code_at(code)) {
            let ins = ins.expect("validated instruction");
            if matches!(
                ins.op,
                Opcode::Jump | Opcode::JumpIfFalse | Opcode::JumpIfNone
            ) {
                joins.insert(ins.args[0] as usize);
            }
            if ins.op == Opcode::Command
                && !joins.contains(&ins.pc)
                && plan.str(StrId(ins.args[0] as u32)) == "showPicker"
                && literal.is_some_and(|name: &str| {
                    !ids.contains(name) && (!computed || others.contains(name))
                })
            {
                supported = false;
            }
            literal = (ins.op == Opcode::Str).then(|| plan.str(StrId(ins.args[0] as u32)));
        }
    });
    supported
}

pub(super) fn plan_refusals(
    plan: &Plan,
    app_dir: &Path,
    map: Option<&contract::SourceMap>,
    is_origin: bool,
    account: bool,
    release: bool,
) -> (Vec<MacosAdmissionRefusal>, bool) {
    use exact_apple_tool::admit::{
        date_time_picker_supported, inactive_site, last_prop, unkept_step, DATE_TIME_REPAIR,
        SPINBUTTON_REPAIR,
    };
    use exact_core_plan::native_tables::{literal_string, unsupported_field_type};
    use exact_scene::{Host, Role};
    use exact_schema::{NodeType, PropId};

    let mut refusals = std::collections::BTreeMap::new();
    if exact_core_plan::native_tables::popover_range(plan) {
        use exact_apple_stamp::popovers::unique_range_source;
        let valid = exact_core_plan::native_tables::range_sources(plan).is_some_and(|sources| {
            sources
                .into_iter()
                .all(|source| unique_range_source(plan, source))
        });
        if !valid {
            let key = "command.showPopover";
            refusals.insert(key.to_owned(), keyed(key, "For selectionStart and selectionEnd on showPopover, give a plain text input or textarea a unique constant id and name it as source. Otherwise omit both offsets."));
        }
    }
    let leaf = exact_core_plan::leaf_test(plan);
    let mut cache = Default::default();
    let mounts = std::cell::LazyCell::new(|| exact_core_plan::Mounts::new(plan, &mut cache));
    let enclosing_popover = |node: &exact_plan::NodesRow| {
        mounts
            .ancestors(node)
            .into_iter()
            .find(|&id| last_prop(plan, &plan.node(id), PropId::Popover).is_some())
    };
    // Follow only menus reachable from a status or context opener. A page
    // popover can have the same kinds of controls without AppKit tracking it.
    let native_menus = std::cell::LazyCell::new(|| {
        let mut roots = Vec::new();
        let mut targets = Vec::new();
        let mut children = BTreeMap::<_, Vec<_>>::new();
        for (i, node) in plan.nodes.iter().enumerate() {
            let id = exact_plan::NodesId(i as u32);
            if inactive_site(plan, id) {
                continue;
            }
            if last_prop(plan, &node, PropId::Popover).is_some() {
                if let Some(name) = last_prop(plan, &node, PropId::Id) {
                    roots.push((id, name));
                }
            }
            targets.extend(last_prop(plan, &node, PropId::ContextPopover));
            let Some(target) = last_prop(plan, &node, PropId::Popovertarget) else {
                continue;
            };
            if last_prop(plan, &node, PropId::MenuPlacement).is_some_and(|b| {
                exact_core_plan::native_tables::binding_uses_menu_placement(plan, &b, "status")
            }) {
                targets.push(target);
            } else if let Some(owner) = enclosing_popover(&node) {
                children.entry(owner).or_default().push(target);
            }
        }
        let mut menus = BTreeSet::new();
        while let Some(target) = targets.pop() {
            for (id, name) in &roots {
                if !menus.contains(id)
                    && exact_apple_stamp::popovers::may_target(plan, &target, name)
                {
                    menus.insert(*id);
                    targets.extend(children.remove(id).unwrap_or_default());
                }
            }
        }
        menus
    });
    for (i, node) in plan.nodes.iter().enumerate() {
        let id = exact_plan::NodesId(i as u32);
        if let Some(step) = unkept_step(plan, &node).filter(|_| !inactive_site(plan, id)) {
            let key = format!("host.macos.{}", step.key);
            let entry = refusals.entry(key.clone());
            let r = entry.or_insert_with(|| MacosAdmissionRefusal {
                guidance: Some(step.repair.into()),
                ..keyed(key, format!("AppKit {}", step.reason))
            });
            r.sites.insert(AdmissionSite::NodeBinding(id, step.binding));
        }
        let mut refuse = |key: String, message: String, repair: &str| {
            if !inactive_site(plan, id) {
                let entry = refusals.entry(key.clone());
                let r = entry.or_insert_with(|| MacosAdmissionRefusal {
                    guidance: Some(repair.into()),
                    ..keyed(key, message)
                });
                r.sites.insert(AdmissionSite::Node(id));
            }
        };
        if node.bindings.iter().any(|b| {
            plan.binding(b)
                .is_style(exact_schema::StyleId::ContentTransition)
        }) && (node.node_type != NodeType::Text as u8
            || !leaf(id)
            || !exact_apple_stamp::classify::numeric_label(&mounts, &node)
            || exact_core_plan::selectable_text::<{ u32::MAX }>(
                plan,
                id,
                exact_core_plan::AdmissionHost::AppKit,
            ))
        {
            refuse(
                "style.content_transition".into(),
                "AppKit rolls digits on a single text element.".into(),
                exact_apple_stamp::classify::NUMERIC_HINT,
            );
        }
        if is_origin
            && exact_core_plan::literal_text(plan, &node, PropId::NativeViewModuleName).is_some_and(
                |tag| {
                    tag == "route-panel"
                        || plan
                            .view_named(tag)
                            .is_some_and(|view| plan.str(view.package) == "local/desktop-window")
                },
            )
        {
            refuse(
                "host.macos.route-panel".into(),
                "route-panel requires a shared ExactApp.".into(),
                "Remove route-panel from this Origin app or build a standalone macOS app.",
            );
        }
        if node
            .handlers
            .iter()
            .any(|id| plan.takes_tap_position(&plan.handler(id)))
        {
            refuse(
                "handlers.event.dblclick".into(),
                "AppKit cannot deliver a TapEvent to dblclick.".into(),
                "Use press with MouseEvent.detail to detect a double click on macOS.",
            );
        }
        // Other elements are native views, which keep the mouse to themselves.
        let hears = [
            NodeType::View,
            NodeType::Pressable,
            NodeType::Text,
            NodeType::Image,
            NodeType::Svg,
        ];
        if exact_core_plan::handles(plan, &node, exact_plan::EventKind::Dblclick)
            && !hears.iter().any(|kind| *kind as u8 == node.node_type)
        {
            refuse(
                "host.macos.dblclick-target".into(),
                "AppKit does not send dblclick to this element.".into(),
                "Put dblclick on a button, a box, a text, an image or an SVG.",
            );
        }
        if is_origin && exact_core_plan::native_tables::is_audio(plan, &node) {
            refuse(
                "node.Audio".into(),
                "An Origin app cannot play audio elements.".into(),
                "Build a standalone Mac app to play audio.",
            );
        }
        let native = (node.node_type == NodeType::Control as u8)
            .then(|| exact_apple_tool::selection::control_kind(plan, &node))
            .and_then(|control| exact_scene::kind_of_schema(NodeType::Control, control));
        if native == Some(exact_scene::Kind::DateTimeLocal)
            && !date_time_picker_supported(plan, &node)
        {
            refuse(
                "host.macos.time-precision".into(),
                "AppKit inputs for a date and time use minute precision".into(),
                DATE_TIME_REPAIR,
            );
        }
        let unsupported = last_prop(plan, &node, PropId::Type).and_then(|b| {
            if native.is_some_and(|kind| !kind.appkit_supported()) {
                literal_string(plan, b.expr).map(|word| ("control", word))
            } else if node.node_type == NodeType::TextInput as u8 {
                unsupported_field_type(plan, &b)
                    .filter(|word| *word != "color")
                    .map(|word| ("field", word))
            } else {
                None
            }
        });
        if let Some((category, word)) = unsupported {
            refuse(
                format!("host.macos.unpresented-{category}.{word}"),
                format!("AppKit cannot present input type={word:?}"),
                "Use a text field or an app-owned native view for this control.",
            );
        }
        if last_prop(plan, &node, PropId::AccessibilityAction)
            .and_then(|b| literal_string(plan, b.expr))
            == Some(exact_schema::AccessibilityAction::MagicTap.name())
        {
            refuse(
                "host.macos.magic-tap".into(),
                "AppKit cannot handle Magic Tap.".into(),
                r#"Remove `-exact-accessibility-action="magic-tap"` and keep the visible button."#,
            );
        }
        let Some(binding) = last_prop(plan, &node, PropId::AccessibilityRole) else {
            continue;
        };
        let repair = "Choose a role presented by AppKit in scene/tables/scene.json.";
        let role = native
            .map(exact_scene::Kind::role)
            .or_else(|| hosts_spinbutton(plan, &node).then_some(Role::Spinbutton));
        let check = |word: &str| match Role::authored(word) {
            Ok(Some(Role::Menuitemcheckbox | Role::Menuitemradio))
                if last_prop(plan, &node, PropId::Popovertarget).is_none()
                    && last_prop(plan, &node, PropId::Commandfor).is_none()
                    && exact_core_plan::handles(plan, &node, exact_plan::EventKind::Press)
                    && enclosing_popover(&node).is_some_and(|id| native_menus.contains(&id)) =>
            {
                refuse(
                    format!("host.macos.persistent-{word}"),
                    format!("AppKit dismisses the native menu when a `{word}` action runs."),
                    r#"Give the row a popovertarget and popovertargetaction="hide", or use an ordinary popover="auto" with role="checkbox" controls."#,
                )
            }
            Ok(Some(Role::Spinbutton)) if role != Some(Role::Spinbutton) => refuse(
                "host.macos.unpresented-role.spinbutton".into(),
                "AppKit cannot adjust this `role=\"spinbutton\"`.".into(),
                SPINBUTTON_REPAIR,
            ),
            Ok(Some(r)) if !r.presented(Host::Appkit) && role != Some(r) => refuse(
                format!("host.macos.unpresented-role.{}", r.name()),
                format!("AppKit cannot present role={:?}", r.name()),
                repair,
            ),
            Err(why) => refuse("host.macos.invalid-role".into(), why, repair),
            _ => {}
        };
        if !exact_core_plan::closed_string_words(plan, &binding, check) {
            refuse(
                "host.macos.unproven-role".into(),
                "AppKit needs a closed set of role values.".into(),
                "Use a literal role or a choice between literal roles supported by AppKit.",
            );
        }
    }
    let (presenters, has_motion) = exact_core_link::appkit_presenter_refusals(plan, is_origin);
    let mut out: Vec<_> = presenters
        .into_iter()
        .map(|r| MacosAdmissionRefusal {
            sites: r.sites,
            guidance: Some(r.repair),
            ..keyed(r.key, r.message)
        })
        .collect();
    out.extend(
        contract::drags::appkit_refusals(plan)
            .into_iter()
            .map(|r| MacosAdmissionRefusal {
                sites: BTreeSet::from([AdmissionSite::Node(r.node)]),
                guidance: Some(r.hint.into()),
                ..keyed(format!("host.macos.{}", r.key), r.message)
            }),
    );
    if exact_core_link::plan_uses_vectors(plan) {
        let (_, issues) =
            exact_vector::lower::lower_catalogue(plan, None, exact_vector::Catalogue::Appkit);
        for issue in issues {
            let node = exact_plan::NodesId(issue.site);
            let site = issue.binding.map_or(AdmissionSite::Node(node), |id| {
                AdmissionSite::NodeBinding(node, id)
            });
            out.push(MacosAdmissionRefusal {
                sites: BTreeSet::from([site]),
                key: Some("host.macos.vector".into()),
                message: format!("macOS cannot draw this SVG ({}). {}", issue.what, issue.fix),
                guidance: Some(issue.fix),
                ..Default::default()
            });
        }
    }
    if exact_core_plan::any_command(plan, |name, _| name == "showPicker")
        && (is_origin || !file_picker_targets(plan))
    {
        out.push(keyed(
            "command.showPicker",
            "On macOS, use showPicker with the id of a file input in a standalone app. For other controls, show the control itself.",
        ));
    }
    if is_origin && crate::select::uses_page_zoom(plan) {
        out.push(keyed(
            format!("command.{}", exact_core_plan::PAGE_ZOOM_COMMAND),
            "Page zoom requires a standalone AppKit session with window commands",
        ));
    }
    if is_origin && !plan.selection_actions().is_empty() {
        out.push(keyed(
            "command.setSelectionRange.then",
            "setSelectionRange with then= requires a standalone Mac app",
        ));
    } else if !plan.selection_actions().is_empty() && !selection::native(plan, "Field") {
        out.push(keyed(
            "command.setSelectionRange.then",
            "setSelectionRange with then= needs an `input` or a `textarea` in the app",
        ));
    }
    if is_origin && exact_core_link::plan_restarts_session(plan) {
        out.push(keyed(
            "command.restartSession",
            "restartSession requires a standalone Mac window. Close and reopen this window instead.",
        ));
    }
    if is_origin && exact_core_plan::uses_motion_results(plan) {
        out.push(keyed(
            "command.motion.then",
            "Use a standalone Mac app for `motion(…, then=…)` or run the action directly.",
        ));
    }
    if is_origin && !plan.reveal_actions().is_empty() {
        out.push(keyed(
            "command.scrollIntoView.then",
            "scrollIntoView with then= requires a standalone Mac app",
        ));
    }
    out.extend(refusals.into_values());
    out.extend(audio_level_refusal(plan, is_origin));
    if exact_core_plan::any_command(plan, |name, _| name == "fastSeek") {
        let refusal = if !exact_core_link::plan_uses_video(plan)
            && !exact_core_plan::native_tables::uses_audio(plan)
        {
            Some("Give fastSeek the id of a video or an audio.")
        } else {
            is_origin.then_some("fastSeek requires a standalone Mac app. Bind currentTime instead.")
        };
        out.extend(refusal.map(|message| keyed("command.fastSeek", message)));
    }
    if is_origin && exact_apple_stamp::classify::unlinked_video_events(plan).is_some() {
        out.push(keyed(
            "handlers.player-unlinked",
            "Build a standalone Mac app to receive playback events from a video.",
        ));
    }
    if is_origin {
        for (_, key) in exact_core_plan::native_tables::video_parts(plan) {
            out.push(keyed(
                key,
                "Remove `startTime` and `endTime` from the video or build a standalone Mac app.",
            ));
        }
    }
    let shared = is_origin && exact_core_plan::native_tables::drives_picture(plan);
    let picture = exact_apple_tool::admit::picture_refusal(plan).or(shared.then_some((
        "command.requestPictureInPicture",
        "Build a standalone Mac app to float a video above other apps.",
    )));
    out.extend(picture.map(|(key, message)| keyed(key, message)));
    if exact_core_plan::text_export_required(plan)
        && (!granted(app_dir, "fs.write doc:/").unwrap_or(false) || is_origin)
    {
        out.push(keyed(
            "command.saveFile.text",
            "Export text with saveFile in a standalone Mac app with the fs.write doc:/ grant.",
        ));
    }
    if exact_core_plan::clipboard_writer_required(plan) {
        let command = if exact_core_plan::copy_image_required(plan) {
            "copyImage"
        } else {
            "copyText"
        };
        let result = if is_origin {
            Err(format!(
                "{command} requires a standalone AppKit product with the clipboard writer linked"
            ))
        } else {
            contract::Manifest::read(app_dir)
                .and_then(|m| clipboard_writer(plan, &m.json).map(|_| ()))
        };
        if let Err(message) = result {
            out.push(keyed(&format!("command.{command}"), message));
        }
    }
    // A manifest that does not read is no fault of a stream: the build refuses it by itself.
    let streams = crate::build::mapped_manifest(app_dir, map).ok();
    let streams = streams.and_then(|m| {
        exact_apple_tool::build::streams::rows(&m, plan, !is_origin, account, !release).err()
    });
    if let Some(error) = streams {
        let mut refusal = keyed("event_streams", error.message);
        if release {
            refusal
                .sites
                .extend(error.resource.map(AdmissionSite::Resource));
        }
        out.push(refusal);
    }
    if is_origin {
        out.extend(check_list_placement(plan, false).err());
    } else if let Err(message) =
        exact_core_link::check_decorations(plan, exact_core_plan::AdmissionHost::AppKit)
    {
        out.push(keyed("prop.decorations", message));
    }
    let atoms = if is_origin {
        exact_apple_stamp::classify::unlinked_atom_faces(plan)
    } else {
        exact_core_plan::needs_tier2_text(plan)
            .then(|| exact_apple_stamp::classify::tier2_atom_faces(plan))
            .flatten()
    };
    out.extend(atoms.map(|(key, message)| keyed(key, message)));
    out.extend(
        exact_core_link::check_atoms(plan)
            .err()
            .map(|message| keyed("prop.atomFaces", message)),
    );
    let rows = if crate::build::app_has_worlds(app_dir).unwrap_or(false) {
        contract::Manifest::read(app_dir).and_then(|manifest| {
            exact_apple_tool::build::check_worlds(app_dir, &manifest.json)
                .map(|(rows, _)| rows)
                .map_err(|finding| finding.message)
        })
    } else {
        Ok(Default::default())
    };
    let why = rows.map_or_else(
        |why| vec![why],
        |rows| exact_apple_tool::build::canvas_refusals(plan, &rows),
    );
    out.extend(why.into_iter().map(|message| keyed("surfaces", message)));
    for (required, key, missing, fix) in [
        (
            crate::select::mac_access_sets(plan),
            "host.macos.access-sets",
            "This macOS host cannot present tree, treeitem, aria-rowcount, aria-colcount or aria-rowindex",
            "Build a standalone AppKit app without a world or omit these roles and attributes.",
        ),
        (
            exact_core_plan::field_decorations(plan),
            "prop.decorations",
            "This macOS host has no field decoration reader",
            "Omit `decorations` or build a standalone AppKit app without a world.",
        ),
        (
            exact_core_plan::wakelock_required(plan),
            "prop.wakelock",
            "This macOS host has no screen wake reader",
            "Omit `wakelock` or build a standalone AppKit app without a world.",
        ),
        (
            exact_core_plan::sounds_required(plan),
            "table.sounds",
            "This macOS host has no sound player",
            "Omit the sounds or build a standalone AppKit app without a world.",
        ),
    ] {
        if !required {
            continue;
        }
        let message = match crate::build::app_has_worlds(app_dir) {
            Ok(false) if !is_origin => continue,
            Ok(_) => missing.into(),
            Err(error) => error,
        };
        out.push(MacosAdmissionRefusal {
            guidance: Some(fix.into()),
            ..keyed(key, message)
        });
    }
    (out, has_motion)
}

type AdmissionResult<T = ()> = Result<T, Vec<MacosAdmissionRefusal>>;

/// Check AppKit presentation even when shared engine diagnostics already explain a link refusal.
pub fn check_macos_plan(
    plan: &Plan,
    app_dir: &Path,
    map: Option<&contract::SourceMap>,
    is_origin: bool,
    check_links: bool,
) -> AdmissionResult {
    check_macos_product(plan, app_dir, map, is_origin, false, check_links, false)
}

/// The account selection comes from the collection before it becomes a plain plan.
pub fn check_macos_product(
    plan: &Plan,
    app_dir: &Path,
    map: Option<&contract::SourceMap>,
    is_origin: bool,
    account: bool,
    check_links: bool,
    release: bool,
) -> AdmissionResult {
    macos_checker(app_dir, map, is_origin, account, true, release)(plan, check_links)
}

/// Check what a build presents, without opening the files of `host.macos.resources`.
pub(crate) fn check_build_plan(
    plan: &Plan,
    app_dir: &Path,
    map: &contract::SourceMap,
    is_origin: bool,
    account: bool,
    release: bool,
) -> AdmissionResult {
    macos_checker(app_dir, Some(map), is_origin, account, false, release)(plan, true)
}

// Scroll selection changes only node kinds. Reuse the manifest and preflight
// for one plan, then check workspace roles and product links on each variant.
fn macos_checker<'a>(
    app_dir: &'a Path,
    map: Option<&'a contract::SourceMap>,
    is_origin: bool,
    account: bool,
    read_resources: bool,
    release: bool,
) -> impl Fn(&Plan, bool) -> AdmissionResult + 'a {
    let config = std::cell::LazyCell::new(move || MacosAppConfig::load_mapped(app_dir, map));
    let preflight = std::cell::OnceCell::<AdmissionResult<_>>::new();
    move |plan, check_links| {
        let refusal = |message, node: Option<_>| MacosAdmissionRefusal {
            sites: node.into_iter().map(AdmissionSite::Node).collect(),
            message,
            ..Default::default()
        };
        let general = |message| vec![refusal(message, None)];
        let config = config.as_ref().map_err(|r| vec![r.clone()])?;
        config.workspace_columns(plan).map_err(|r| vec![r])?;
        config
            .admit_document(plan, !is_origin)
            .map_err(|r| vec![r])?;

        let (mut refusals, has_motion_refusal) = preflight
            .get_or_init(|| {
                if read_resources {
                    crate::resources::plan(app_dir, true).map_err(general)?;
                }
                crate::launch::sources(app_dir, &config.launch).map_err(general)?;
                crate::reader::documents(plan, app_dir, is_origin).map_err(general)?;
                if is_origin && contract::Manifest::read(app_dir).map_err(general)?.maps_spotlight() {
                    return Err(general("app.spotlight needs a standalone Mac app. Remove the provider or build without collections.".into()));
                }
                local::check_macos(plan, app_dir).map_err(|errors| {
                    errors
                        .into_iter()
                        .map(|e| refusal(e.message, e.node))
                        .collect::<Vec<_>>()
                })?;
                // Give the playback remedy before the general refusal for calls in a collection.
                if is_origin {
                    if let Some(refusal) = audio_level_refusal(plan, true) {
                        return Err(vec![refusal]);
                    }
                }
                crate::calls::compile_mapped(plan, app_dir, map, config, is_origin, release)
                    .map_err(|refusal| vec![refusal])?;
                if config.store {
                    crate::calls::store_package(app_dir, config, false).map_err(general)?;
                }
                Ok(plan_refusals(
                    plan, app_dir, map, is_origin, account, release,
                ))
            })
            .clone()?;
        if check_links && !is_origin {
            let selected = select_for_plan(plan, config, false);
            let linked = crate::links_optional::list_placement_prefix(&selected).is_some();
            refusals.extend(check_list_placement(plan, linked).err());
            let mut gaps = Default::default();
            if let Err(err) = exact_core_link::admit_appkit_with_sites(
                plan,
                selected.archive_plan.images,
                selected.native_hints || has_motion_refusal,
                selected.scene_admission,
                &mut gaps,
            ) {
                refusals.push(link_refusal(plan, err, gaps));
            }
        }
        refusals.is_empty().then_some(()).ok_or(refusals)
    }
}

/// Refuse what the engine of the shared development host cannot run. That host boots any plan,
/// so its window would stay empty.
pub(super) fn development(plan: &Plan) -> AdmissionResult {
    let (links, host) = contract::target_links("macos", plan);
    let mut sites = BTreeMap::<_, BTreeSet<_>>::new();
    let admission = links.admit_on(host, plan, |site, key| {
        sites.entry(key.to_owned()).or_default().insert(site);
    });
    let mut gaps = exact_core_link::ProductGaps::default();
    let supported = admission.and_then(|admission| {
        let supported = exact_core_plan::require_supported::<{ u32::MAX }>(&admission);
        let missing = admission.missing;
        gaps.appkit = Some(Box::new(exact_core_link::AppkitGaps { missing, sites }));
        supported
    });
    supported.map_err(|error| vec![link_refusal(plan, error, gaps)])
}

/// The shared Apple guidance, except where AppKit accepts less than UIKit.
pub fn refusal_guidance<'a>(
    plan: &Plan,
    key: &str,
    sites: impl IntoIterator<Item = &'a AdmissionSite>,
) -> Option<String> {
    if key == "value.style.animation_timeline" {
        return Some("On macOS, name a horizontal swipe with `-exact-drag-timeline` and use that name in `animation-timeline`, or remove the timeline to play by time.".into());
    }
    exact_apple_tool::admit::refusal_guidance(plan, key, sites)
}

pub(super) fn link_refusal(
    plan: &Plan,
    raw: String,
    gaps: exact_core_link::ProductGaps,
) -> MacosAdmissionRefusal {
    let (key, _) = format_refusal_guidance(&raw);
    let guidance = key.as_deref().and_then(|key| {
        let sites = gaps.appkit.iter().filter_map(|gaps| gaps.sites.get(key));
        refusal_guidance(plan, key, sites.flatten())
    });
    let message = match &guidance {
        Some(hint) => format!("exact-core-link did not admit plan whole: {raw}; fix: {hint}"),
        None => format!("exact-core-link did not admit plan whole: {raw}"),
    };
    MacosAdmissionRefusal {
        key,
        message,
        guidance,
        gaps: gaps.appkit,
        ..Default::default()
    }
}

/// Resolve declarations outside the node tree from the same inputs as admission.
pub fn declaration_range(map: &contract::SourceMap, key: &str) -> Option<exact_diag::Range> {
    match key {
        "host.macos.collection" => exact_apple_tool::build::collection_declaration_range(map),
        "file_handlers"
        | "host.macos.workspace"
        | "host.macos.workspace.rows"
        | "host.macos.manifest" => {
            let (_, bytes) = map.admitted_manifest()?;
            let file = map.compiled_app_root().join("app.json");
            let text = std::str::from_utf8(bytes).ok()?;
            crate::workspace::manifest_range(&file.to_string_lossy(), text, key)
        }
        _ => None,
    }
}

#[test]
fn numeric_transition_requires_an_independent_label_on_both_hosts() {
    let native = contract::compile(
        "component App:\n  view:\n    button appearance=\"auto\":\n      text \"99\" -exact-content-transition=\"numeric\"\n",
    ).unwrap_err();
    let mut admissions = Vec::new();
    for element in [
        "text \"99\" role=\"button\" press=more",
        "button press=more:\n      text \"99\"",
        "text:\n      text \"99\"",
    ] {
        let plan = contract::compile(&format!(
            "component App:\n  state n = 0\n  action more:\n    n = n + 1\n  view:\n    {element} -exact-content-transition=\"numeric\"\n"
        )).unwrap();
        let ios = exact_apple_tool::selection::style_refusals(&plan);
        let (mac, _) = plan_refusals(&plan, Path::new("."), None, false, false, true);
        admissions.push((
            ios.iter().any(|(_, name)| *name == "content_transition"),
            mac.iter()
                .any(|r| r.key.as_deref() == Some("style.content_transition")),
        ));
    }
    assert_eq!(admissions, [(true, true); 3]);
    assert!(
        native.message.contains("-exact-content-transition") && native.message.contains("beside"),
        "{native}"
    );
}
