use super::captured_inputs::CapturedInputs;
use super::SwiftFiles;
use exact_core_plan::open_url_required as uses_open_url;
use exact_plan::Plan;
use std::path::PathBuf;

/// Both Apple hosts link the excerpt decoder for commands and mutation-bound shares.
pub fn share_html_required(plan: &Plan) -> bool {
    exact_core_plan::share_html_required(plan)
        || exact_core_plan::share_results_required(plan)
            && exact_plan_analysis::arguments::sends_share_html(plan)
}

pub(super) fn uses_share(plan: &Plan) -> bool {
    exact_core_plan::share_required(plan)
}

pub(super) fn uses_show_picker(plan: &Plan) -> bool {
    exact_core_plan::any_command(plan, |name, _| name == "showPicker")
}

pub(super) const SCROLL_DRAG_END_REFUSAL: &str =
    "scrolldragend requires a standalone UIKit app. Use scrollend when movement stops.";
pub(super) const SNAP_CHANGE_REFUSAL: &str =
    "scrollsnapchange requires a standalone UIKit app. Use scroll and scrollend to track the final offset.";

type Refusal = (&'static str, &'static str);

/// The build, iOS check and resident preflight share the limits of each session.
pub(crate) fn command_refusal(plan: &Plan, canvas: bool, origin: bool) -> Option<Refusal> {
    select(plan, canvas, origin, false).err()
}

pub(super) fn select(
    plan: &Plan,
    canvas: bool,
    origin: bool,
    reloadable: bool,
) -> Result<Commands, Refusal> {
    let limited = canvas || origin;
    let captured = reloadable && !limited;
    let [mut select_text, mut replace_text, mut format, mut range] = [captured; 4];
    let mut directed = false;
    let mut query = false;
    let mut reply = false;
    exact_core_plan::any_command(plan, |name, n| {
        select_text |= name == "selectText";
        replace_text |= name == "setRangeText";
        format |= name == "format";
        range |= name == "setSelectionRange" && n == 3;
        directed |= name == "setSelectionRange" && n == 4;
        query |= name == "canOpenURL";
        reply |= name == "openURL" && n == 2;
        false
    });
    reject_if!(limited && query => (
        "command.canOpenURL",
        "canOpenURL requires a standalone UIKit app. Offer a web link here.",
    ));
    reject_if!(limited && reply => (
        "command.openURL.reply",
        "openURL(url, id) requires a standalone UIKit app. Offer a web link here.",
    ));
    reject_if!(directed => (
        "command.setSelectionRange.direction",
        "UIKit cannot set the selection direction. Call setSelectionRange(id, start, end).",
    ));
    let restart = exact_core_link::plan_restarts_session(plan);
    reject_if!(limited && restart => (
        "command.restartSession",
        "restartSession requires a standalone UIKit window. Close and reopen this window instead.",
    ));
    let share = captured || uses_share(plan);
    let motion_results = exact_core_plan::uses_motion_results(plan);
    reject_if!(limited && motion_results => (
        "command.motion.then",
        "Use a standalone UIKit app for `motion(…, then=…)` or run the action directly.",
    ));
    let reveal_results = !plan.reveal_actions().is_empty();
    let selection_results = range && (captured || !plan.selection_actions().is_empty());
    let url_results = captured || query || reply;
    let open_url = url_results || uses_open_url(plan);
    let flash =
        captured || exact_core_plan::any_command(plan, |name, _| name == "flashScrollIndicators");
    let show_picker = captured || uses_show_picker(plan);
    let field = reloadable || crate::selection::native(plan, "Field");
    reject_if!(selection_results && !field => (
        "command.setSelectionRange.then",
        "setSelectionRange with then= needs an `input` or a `textarea` in the app",
    ));
    let field_drain = field && (reloadable || exact_core_link::plan_uses_field_commands(plan));
    reject_if!(limited && exact_core_plan::snap_changes(plan) => (
        "handlers.event.scrollsnapchange",
        SNAP_CHANGE_REFUSAL,
    ));
    reject_if!(limited && crate::selection::scroll_drag_end(plan) => (
        "handlers.event.scrolldragend",
        SCROLL_DRAG_END_REFUSAL,
    ));
    reject_if!(limited && exact_core_plan::geometry_scroll_phase(plan) => (
        "resource.exactGeometry.scroll.phase",
        "Use a standalone iOS app for `scroll.phase` or omit the field.",
    ));
    reject_if!(limited && exact_core_plan::scroll_drags(plan) => (
        "handlers.event.scrolldragstart",
        "scrolldragstart requires a standalone UIKit app. Use scroll to follow movement.",
    ));
    macro_rules! captured_only {
        ($name:literal) => {
            (
                concat!("command.", $name),
                concat!($name, " requires the captured UIKit session"),
            )
        };
    }
    for (used, refusal) in [
        (select_text, captured_only!("selectText")),
        (replace_text, captured_only!("setRangeText")),
        (format, captured_only!("format")),
        (range, captured_only!("setSelectionRange")),
    ] {
        reject_if!(used && limited => refusal);
        reject_if!(used && !field_drain => (
            refusal.0,
            "Add an input or textarea so UIKit can deliver editor commands to a field.",
        ));
    }
    reject_if!(limited && share && (canvas || plan.account_call().is_none()) =>
        captured_only!("share"));
    reject_if!(limited && open_url => captured_only!("openURL"));
    reject_if!(limited && flash => captured_only!("flashScrollIndicators"));
    reject_if!(limited && show_picker => captured_only!("showPicker"));
    reject_if!(limited && reveal_results => (
        "command.scrollIntoView.then",
        "scrollIntoView with then= requires the captured UIKit session",
    ));
    let text_ranges = field && (captured || plan.uses_text_ranges());
    reject_if!(limited && text_ranges => (
        "send.commitTextRange",
        "A TextRange requires the captured UIKit session",
    ));
    let mut editor_sources = Vec::new();
    if replace_text || format || text_ranges {
        editor_sources.push("apple/selection/TextReplacement.swift");
    }
    editor_sources.extend((replace_text || format).then_some("apple/swift/ReplaceText.swift"));
    editor_sources.extend(select_text.then_some("apple/swift/SelectEditorText.swift"));
    editor_sources.extend(range.then_some("apple/swift/FieldRangeUIKit.swift"));
    if selection_results {
        editor_sources.push("apple/selection/SelectionResult.swift");
        editor_sources.push("apple/selection/AnswerSelection.swift");
    }
    if text_ranges {
        editor_sources.push("apple/selection/EditorText.swift");
        editor_sources.push("apple/selection/RangeCommits.swift");
    }
    Ok(Commands {
        field,
        field_drain,
        modal_blur: !limited && field_drain && (reloadable || modal_blur(plan)),
        editor_sources,
        share,
        copy_image: captured || exact_core_plan::copy_image_required(plan),
        share_results: captured || exact_core_plan::share_results_required(plan),
        share_html: captured || share_html_required(plan),
        share_preview: captured || exact_core_plan::share_preview_required(plan),
        reveal_results: captured || reveal_results,
        restart: captured || restart,
        motion_results: captured || motion_results,
        selection_results,
        text_ranges,
        open_url,
        url_results,
        flash,
        show_picker,
        player: exact_core_plan::any_command(plan, |name, _| {
            name == "fastSeek" || name.ends_with("PictureInPicture")
        }),
        documents: exact_core_link::reader::selected(plan)
            && exact_core_plan::document_commands_required(plan),
        key_surface: exact_core_link::plan_uses_field_commands(plan)
            && (crate::selection::key_box(plan) || crate::selection::key_canvas(plan)),
        ..Default::default()
    })
}

// An action prop can run another body in the same turn. Keep the handler
// when either command may cross that call. Core pairs the executed commands.
fn modal_blur(plan: &Plan) -> bool {
    use exact_plan::{bytecode::instructions_of, Opcode, StrId};
    let (mut prop, mut blur, mut modal) = (false, false, false);
    for action in plan.actions.iter() {
        let mut local_blur = false;
        for step in instructions_of(plan.code_at(action.body)).flatten() {
            match step.op {
                Opcode::CallActionProp => prop = true,
                Opcode::Command => match plan.str(StrId(step.args[0] as u32)) {
                    "blur" if step.args[1] == 0 => local_blur = true,
                    "showModal" if local_blur => return true,
                    "showModal" => modal = true,
                    _ => {}
                },
                _ => {}
            }
        }
        blur |= local_blur;
    }
    prop && blur && modal
}

pub(super) fn emit_drain(
    inputs: Option<CapturedInputs>,
    companion: bool,
    sources: &mut Vec<PathBuf>,
    header: &mut String,
    swift: &mut String,
) {
    // Command-only turns share the base session. Receipts belong to the publisher.
    let base = inputs.map_or("exact_session_", CapturedInputs::prefix);
    let publisher = inputs.map_or(base, |_| CapturedInputs::publisher(companion));
    emit_with_prefix(base, publisher, sources, header, swift);
}

fn emit_with_prefix(
    base: &str,
    publisher: &str,
    sources: &mut Vec<PathBuf>,
    header: &mut String,
    swift: &mut String,
) {
    sources.push(crate::root().join("apple/swift/FieldCommands.swift"));
    *header += &format!(
                "uint32_t {base}take_host_commands(void *, void *, void (*)(void *, uint32_t, uint32_t));\n\
                 uint32_t {publisher}acknowledge_host_commands(void *, const ExactSceneAcknowledgement *, void *, void (*)(void *, uint32_t, uint32_t));\n"
            );
    *swift += &format!(
        "let takeFieldCommands = {base}take_host_commands\n\
                 let acknowledgeFieldCommands = {publisher}acknowledge_host_commands\n"
    );
}

#[derive(Default)]
pub(super) struct Commands {
    pub origin: Option<&'static str>,
    pub companion: bool,
    pub field_drain: bool,
    pub modal_blur: bool,
    pub field: bool,
    pub editor_sources: Vec<&'static str>,
    pub share: bool,
    pub copy_image: bool,
    pub share_results: bool,
    pub share_html: bool,
    pub share_preview: bool,
    pub reveal: bool,
    pub reveal_results: bool,
    pub restart: bool,
    pub motion_results: bool,
    pub selection_results: bool,
    pub text_ranges: bool,
    pub scheme: bool,
    pub open_url: bool,
    pub url_results: bool,
    pub flash: bool,
    pub show_picker: bool,
    pub player: bool,
    /// An action has a command for a document in an `iframe`.
    pub documents: bool,
    /// A focus command can name a canvas or box that hears keys.
    pub key_surface: bool,
}

impl Commands {
    pub(super) fn requires_direct_session(&self) -> bool {
        self.share || self.open_url || self.flash || self.show_picker || self.restart
    }

    pub fn link_modal_blur(&self, dialogs: bool, sources: &mut Vec<PathBuf>) -> bool {
        let selected = dialogs && self.modal_blur;
        sources.swift(selected, "swift/ModalBlur");
        selected
    }
}

pub(super) fn emit(
    inputs: Option<CapturedInputs>,
    commands: Commands,
    sources: &mut Vec<PathBuf>,
    header: &mut String,
    swift: &mut String,
) {
    for path in commands.editor_sources {
        sources.push(crate::root().join(path));
    }
    if let Some(prefix) = commands
        .origin
        .filter(|_| commands.share || commands.reveal)
    {
        emit_with_prefix(prefix, prefix, sources, header, swift);
    } else if !commands.field_drain
        && (commands.share
            || commands.reveal
            || commands.restart
            || commands.motion_results
            || commands.scheme
            || commands.open_url
            || commands.flash
            || commands.show_picker
            || commands.player
            || commands.documents
            || commands.key_surface)
    {
        emit_drain(inputs, commands.companion, sources, header, swift);
    }
    if commands.scheme {
        swift.push_str(
            r#"extension SessionView {
  func applyWindowScheme(_ argument: UInt32) {
    if let style = UIUserInterfaceStyle(rawValue: Int(argument)),
      let window, window.overrideUserInterfaceStyle != style
    {
      window.overrideUserInterfaceStyle = style
    }
  }
}
"#,
        );
    }
    sources.swift(commands.open_url, "swift/OpenURL");
    sources.swift(commands.url_results, "url-result/URLResult");
    sources.swift(commands.flash, "scroll/IndicatorFlash");
    sources.swift(commands.show_picker, "controls/ShowPicker");
    sources.swift(
        commands.share || commands.copy_image,
        "clipboard/MountedPicture",
    );
    if commands.share {
        sources.push(crate::root().join("apple/swift/ShareRequest.swift"));
        sources.push(crate::root().join("apple/swift/Share.swift"));
        sources.swift(commands.share_results, "share-outcome/ShareAnswer");
        sources.swift(commands.share_results, "share-outcome/ActivityResult");
        sources.swift(commands.share_html, "excerpt/Excerpt");
        sources.swift(commands.share_html, "excerpt/Sheet");
        sources.swift(!commands.share_html, "excerpt/Plain");
        sources.swift(commands.share_preview, "share-preview/Preview");
        sources.swift(!commands.share_preview, "share-preview/None");
    }
    if commands.restart {
        swift.push_str(
            r#"func recordSession(_ sessions: inout [SessionView], _ index: Int, _ session: SessionView) {
  if index == sessions.count { sessions.append(session) } else { sessions[index] = session }
}
"#,
        );
    }
    sources.swift(commands.restart, "restart/Route");
    sources.swift(commands.restart, "restart/UIKitRestart");
    sources.swift(commands.motion_results, "motion/MotionResults");
    sources.swift(commands.motion_results, "motion/AnswerMotion");
    sources.swift(commands.reveal, "swift/Reveal");
    sources.swift(commands.reveal, "reveal/RevealOffset");
    let results = commands.reveal && commands.reveal_results;
    sources.swift(results, "scene/RevealResults");
    sources.swift(results, "swift/RevealFollowing");
}

#[cfg(test)]
#[path = "open_url_tests.rs"]
mod open_url_tests;

#[cfg(test)]
#[path = "command_tests.rs"]
mod command_tests;
