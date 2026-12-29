use crate::code::{action_command, any_instruction, native_action_entries, Scan};
use crate::sites::BindingKey;
use alloc::{collections::BTreeSet, string::String, vec::Vec};
use exact_plan::{BindingKind, Code, EventKind, MutationMode, Opcode, Plan, Stdlib, StrId};
use exact_schema::{NodeType, PropId, StyleId};

/// Inspect the command name and argument count, including compiled action bodies.
pub fn any_command(plan: &Plan, mut pred: impl FnMut(&str, u64) -> bool) -> bool {
    any_instruction(plan, |ins| {
        ins.op == Opcode::Command && pred(plan.str(StrId(ins.args[0] as u32)), ins.args[1])
    })
}

/// Whether the plan calls the named command with any number of arguments.
pub fn calls_command(plan: &Plan, name: &str) -> bool {
    command_with(plan, name, |_| true)
}

// A command always names a pooled string. If even the number of strings
// exceeds the bytecode length, prefer reading the code directly.
fn possible_name(plan: &Plan, matches: impl Fn(&str) -> bool) -> bool {
    plan.strings.len() > plan.code_len() || plan.strings.iter().any(matches)
}

fn command_with(plan: &Plan, wanted: &str, arity: impl Fn(u64) -> bool) -> bool {
    possible_name(plan, |word| word == wanted)
        && any_command(plan, |name, n| name == wanted && arity(n))
}

/// Whether an action moves a video or an audio with `fastSeek`, or an audio binds `currentTime`.
pub fn uses_media_seek(plan: &Plan) -> bool {
    calls_command(plan, "fastSeek") || crate::native_tables::moves_audio(plan)
}

/// Whether an action writes a file of what a canvas shows with `captureScreenshot`.
pub fn uses_canvas_capture(plan: &Plan) -> bool {
    calls_command(plan, "captureScreenshot")
}

/// Whether an action opens the picker of an input with `showPicker`.
pub fn uses_show_picker(plan: &Plan) -> bool {
    calls_command(plan, "showPicker")
}

/// Whether an action skips the transitions of its update with `motion(transition="none")`.
pub fn uses_motion_transaction(plan: &Plan) -> bool {
    calls_command(plan, "motion")
}

/// Whether an action awaits the motion of a named element.
pub fn uses_motion_results(plan: &Plan) -> bool {
    let result = |name: &str| name.starts_with(exact_plan::MOTION_THEN);
    possible_name(plan, result) && any_command(plan, |name, _| result(name))
}

/// Whether an Android host links the key route and the elements that take keys.
pub fn routes_keys(p: &Plan) -> bool {
    use EventKind::{Key, Keycapture, Keyup};
    if crate::key_surfaces(p, &[Key, Keyup]).next().is_some() || calls_command(p, "stopPropagation")
    {
        return true;
    }
    let mut index = crate::ComponentCache::default();
    let mounts: crate::Mounts<'_> = crate::Mounts::new(p, &mut index);
    crate::text_fields(p).any(|field| {
        [Key, Keyup, Keycapture]
            .into_iter()
            .any(|event| crate::handles(p, &field, event))
            || (mounts.ancestors(&field).into_iter())
                .any(|id| crate::handles(p, &p.node(id), Keycapture))
    })
}

/// Whether an Android page has more for Tab to reach than its text fields.
pub fn has_focus_stops(p: &Plan) -> bool {
    p.nodes.iter().any(|node| {
        node.node_type == NodeType::Pressable as u8
            || crate::code::has_press_action(p, &node)
            || crate::sites::button(p, &node)
            || crate::sites::form_control(p, &node).is_some()
    }) || routes_keys(p)
}

/// What an Android `iframe` reports. The page host has bit `n + 1` of its flags for row `n`.
pub const FRAME_EVENTS: [EventKind; 5] = [
    EventKind::Load,
    EventKind::Navigate,
    EventKind::Currententrychange,
    EventKind::Navigatesuccess,
    EventKind::Navigateerror,
];

/// Whether the name and argument count are those of a command to the page of an `iframe`.
pub fn frame_command(name: &str, arity: usize) -> bool {
    matches!(
        (name, arity),
        (
            "navigate" | "traverseHistory" | "reload" | "replyMessage",
            2
        ) | ("stopLoading" | "clearStorageData", 1)
    )
}

/// Whether the name and argument count are those of a command to a document that the app holds.
/// Lowering gives a post to an `iframe` a third argument.
pub fn document_command(name: &str, arity: usize) -> bool {
    matches!(
        (name, arity),
        ("postMessage", 3) | ("reload", 2) | ("openFind", 1)
    )
}

pub fn document_commands_required(plan: &Plan) -> bool {
    any_command(plan, |name, n| document_command(name, n as usize))
}

/// Whether an action opens the system's Find bar over a document.
pub fn opens_find(plan: &Plan) -> bool {
    calls_command(plan, "openFind")
}

pub fn uses_range_frame(plan: &Plan) -> bool {
    calls(plan, Stdlib::RangeFrame)
}

pub fn uses_scroll_metrics(plan: &Plan) -> bool {
    calls(plan, Stdlib::ScrollMetrics)
}

/// Whether an action asks which elements are under a point.
pub fn reads_points(plan: &Plan) -> bool {
    calls(plan, Stdlib::ElementFromPoint) || calls(plan, Stdlib::ElementsFromPoint)
}

fn calls(plan: &Plan, function: Stdlib) -> bool {
    any_instruction(plan, |ins| {
        ins.op == Opcode::Call && ins.args[0] == function as u64
    })
}

/// Whether every host can send `paste` to the field. AppKit gives password, search and address-list
/// inputs editors of their own, and a password stays out of an app's `ClipboardEvent`.
pub fn hears_paste(plan: &Plan, node: &exact_plan::NodesRow) -> bool {
    node.node_type == crate::vocab::NodeType::TextInput as u8
        && crate::node_bindings(plan, node).all(|b| {
            let single = exact_plan::Value::Bool(false);
            let mut plain =
                !b.is_prop(PropId::Multiple) || crate::literal_value(plan, &b) == Some(single);
            let closed = !b.is_prop(PropId::Type)
                || crate::closed_string_words(plan, &b, |word| {
                    plain &= !["password", "search"]
                        .iter()
                        .any(|own| word.eq_ignore_ascii_case(own));
                });
            closed && plain
        })
}

/// Whether a handler reads the HTML of a paste. The compiler leaves the field out otherwise.
pub fn paste_html_required(plan: &Plan) -> bool {
    plan.types.iter().any(|t| {
        plan.str(t.name) == "ClipboardEvent"
            && (t.fields.iter()).any(|f| plan.str(plan.field(f).name) == "html")
    })
}

/// Whether an action can write `html=` for `share`, the fifth argument. A call with a `preview=`
/// after it counts too, because it always has the place of `html`.
pub fn share_html_required(plan: &Plan) -> bool {
    command_with(plan, "share", |n| n >= 5)
}

/// Whether an action writes `preview=` for `share`, the only call with a sixth argument.
pub fn share_preview_required(plan: &Plan) -> bool {
    command_with(plan, "share", |n| n == 6)
}

pub fn open_url_required(plan: &Plan) -> bool {
    command_with(plan, "openURL", |n| n == 1)
}

pub fn share_results_required(plan: &Plan) -> bool {
    plan.sources
        .iter()
        .any(|s| plan.str(s.name) == exact_plan::SHARE_SEND)
}

pub fn share_required(plan: &Plan) -> bool {
    share_results_required(plan) || calls_command(plan, "share")
}

/// Whether an action shows a file in another app (LLP 1069.012).
pub fn show_file_required(plan: &Plan) -> bool {
    calls_command(plan, "showFile")
}

/// Whether `plan` declares any native dialog / alertdialog / popover / commandfor bindings.
/// Shared between `engine/core-engine` (dialog row projection) and `engine/core-link`
/// (`--has-dialogs` product selection) (`P11`).
pub fn needs_dialogs(plan: &Plan) -> bool {
    plan.bindings
        .iter()
        .filter(|b| b.kind == BindingKind::Prop)
        .any(|b| {
            if b.id == PropId::Commandfor as u16
                || b.id == PropId::Popover as u16
                || b.id == PropId::Popovertarget as u16
                || b.id == PropId::ContextPopover as u16
            {
                return true;
            }
            let word = if b.id == PropId::AccessibilityRole as u16 {
                "alertdialog"
            } else if b.id == PropId::SemanticTag as u16 {
                "dialog"
            } else {
                return false;
            };
            let mut possible = false;
            let closed = crate::closed_words(plan, &b, |value| possible |= value == word);
            possible || !closed
        })
}

/// Whether a page can open as a sheet, as its route declares or as the page itself requests.
pub fn route_sheets(plan: &Plan) -> bool {
    use exact_plan::RoutePresentation::{ModalOnCompact, Sheet};
    let declared = |r: &exact_plan::RoutesRow| matches!(r.presentation, Sheet | ModalOnCompact);
    plan.routes.iter().any(declared)
        || plan.router.is_some()
            && plan.bindings.iter().any(|b| {
                let mut sheet = false;
                b.is_prop(PropId::NavigationPresentation)
                    && (!crate::closed_words(plan, &b, |word| sheet |= word == "modal") || sheet)
            })
}

/// Name the command or status field that requires a linked update checker.
pub fn delivery_check_key(plan: &Plan) -> Option<&'static str> {
    if calls_command(plan, crate::DELIVERY_CHECK) {
        return Some(crate::DELIVERY_CHECK_KEY);
    }
    plan.resources.iter().find(|row| {
        plan.str(row.source) == "exactDelivery" && plan.field_index(row.ty, "checkStatus").is_some()
    })?;
    Some("resource.exactDelivery")
}

pub fn root_font_command_required(plan: &Plan) -> bool {
    calls_command(plan, crate::support::ROOT_FONT_COMMAND)
}

/// Select the native dialog action carrier from executable plan rows.
pub fn dialog_commands_required(plan: &Plan) -> bool {
    modal_back_required(plan) || direct_dialog_commands_required(plan)
}

/// The carrier is also needed by imperative commands and buttons that acquire a target on press.
pub fn direct_dialog_commands_required(plan: &Plan) -> bool {
    #[cfg(exact_invokers)]
    if !plan.regions.is_empty()
        && crate::native_tables::listeners(plan, EventKind::Press).any(|(_, node)| {
            crate::sites::node_bindings(plan, &node)
                .any(|b| b.is_prop(PropId::Popovertarget) || b.is_prop(PropId::Commandfor))
        })
    {
        return true;
    }
    let candidate = |name: &str| {
        matches!(
            name,
            "showModal" | "showPopover" | "togglePopover" | "hidePopover" | "close"
        )
    };
    plan.strings.iter().any(candidate)
        && any_command(plan, |name, argc| {
            candidate(name) && (name != "close" || argc != 0)
        })
}

/// Whether the plan has a dialog with `bind` (LLP 1259.003).
pub fn binds_dialog(plan: &Plan) -> bool {
    plan.handlers.iter().any(|h| closes_bound_dialog(plan, h))
}

/// Whether the handler clears the item of a dialog with `bind` (LLP 1259.003).
/// `contract_syntax::BOUND_DIALOG_CLOSE` names the action.
pub fn closes_bound_dialog(plan: &Plan, handler: &exact_plan::HandlersRow) -> bool {
    handler.event == EventKind::Close
        && plan
            .str(plan.action(handler.action).name)
            .contains("@__dialog_close_")
}

/// Whether the text of a binding can pass `test`. A computed text can.
fn may_be(plan: &Plan, b: &exact_plan::BindingsRow, test: &dyn Fn(&str) -> bool) -> bool {
    if let Some(word) = b.direct_text(plan) {
        return test(word);
    }
    let mut found = false;
    !crate::closed_string_words(plan, b, |s| found |= test(s)) || found
}

/// Whether `id` can name an `input type="search"`.
pub(crate) fn names_search(plan: &Plan, id: &str) -> bool {
    plan.nodes.iter().any(|node| {
        let has = |prop, test: &dyn Fn(&str) -> bool| {
            crate::sites::node_bindings(plan, &node)
                .any(|b| b.is_prop(prop) && may_be(plan, &b, test))
        };
        node.node_type == crate::vocab::NodeType::TextInput as u8
            && has(PropId::Type, &|s| s.eq_ignore_ascii_case("search"))
            && has(PropId::Id, &|s| s == id)
    })
}

/// Back can invoke a dialog without a host button press.
pub fn modal_back_required(plan: &Plan) -> bool {
    if !cfg!(exact_invokers) || !back_guards_required(plan) {
        return false;
    }
    let possible = |b: &_, test: &dyn Fn(&str) -> bool| may_be(plan, b, test);
    let matches_back = |id: &str| {
        !id.is_empty()
            && plan
                .bindings
                .iter()
                .any(|b| b.is_prop(PropId::NavigationBack) && possible(&b, &|name| name == id))
    };
    plan.nodes.iter().any(|node| {
        let bindings = || crate::sites::node_bindings(plan, &node);
        bindings().any(|b| b.is_prop(PropId::Commandfor))
            && !crate::sites::press_handler(plan, &node)
            && bindings().any(|b| {
                b.is_prop(PropId::Command)
                    && possible(&b, &|s| s.eq_ignore_ascii_case("show-modal"))
            })
            && bindings().any(|b| b.is_prop(PropId::Id) && possible(&b, &matches_back))
    })
}

/// Whether resources that ask this app's stream the same question share one provider call.
pub fn shares_stream(plan: &Plan, module: &exact_plan::ModulesRow) -> bool {
    module.live
        && plan.str(module.package).starts_with("local/")
        && (plan.str(module.substitute)).contains(r#""stream":{"kind":"latest-value""#)
}

/// A lossless reader must finish immediate changes before the next delivery.
pub fn lossless_stream(plan: &Plan, module: &exact_plan::ModulesRow) -> bool {
    // The compiler may put capacity before kind in the stream descriptor.
    module.live
        && plan
            .str(module.substitute)
            .rsplit_once(r#""stream":{"#)
            .and_then(|(_, tail)| tail.split_once('}'))
            .is_some_and(|(stream, _)| stream.contains(r#""kind":"lossless""#))
}

pub fn lossless_changes(plan: &Plan) -> bool {
    plan.timers.iter().any(|t| t.change && t.interval_ms == 0)
        && plan.modules.iter().any(|m| lossless_stream(plan, m))
}

pub fn shares_streams(plan: &Plan) -> bool {
    plan.modules
        .iter()
        .any(|module| shares_stream(plan, module))
}

/// Whether an app declares or commands short sounds (LLP 1096).
pub fn sounds_required(plan: &Plan) -> bool {
    !plan.sounds.is_empty()
        || any_command(plan, |name, _| exact_plan::SOUND_COMMANDS.contains(&name))
}

/// Select the native feedback carrier only when a native host can run a `haptic(kind)` call.
pub fn haptic_commands_required(plan: &Plan) -> bool {
    plan.strings.iter().any(|name| name == "haptic")
        && native_action_entries(plan)
            .any(|action| action_command(plan, action, |name, _| name == "haptic"))
}

/// Whether `plan` declares a virtualized list seek (`scrollIntoView` with 7 arguments).
pub fn list_seek_required(plan: &Plan) -> bool {
    command_with(plan, "scrollIntoView", |argc| argc == 7)
}

/// Select the Back reader from the route plan's authored bindings.
pub fn back_guards_required(plan: &Plan) -> bool {
    plan.router.is_some()
        && plan.bindings.iter().any(|b| {
            b.is_prop(PropId::NavigationBack)
                && crate::native_tables::literal_string(plan, b.expr).is_none_or(|s| !s.is_empty())
        })
}

/// Names of the plan's app sources: rows no `fetches` or `modules` row answers
/// and the engine does not own.
pub fn app_source_names(plan: &Plan) -> impl Iterator<Item = &str> {
    plan.sources.iter().map(|s| plan.str(s.name)).filter(|n| {
        plan.fetch_named(n).is_none()
            && plan.module_named(n).is_none()
            && !exact_plan::host_owned_source(n)
    })
}

/// Owned list of [`app_source_names`].
pub fn app_sources(plan: &Plan) -> Vec<String> {
    app_source_names(plan).map(String::from).collect()
}

/// Every name a `{secret:name}` header of the plan's requests uses. The account door keeps
/// these, so `exact:secrets` cannot take them.
pub fn secret_header_names(plan: &Plan) -> BTreeSet<String> {
    let mut names = BTreeSet::new();
    for row in &plan.fetches {
        for (_, value) in plan.fetch_parts(row.headers) {
            for rest in value.split("{secret:").skip(1) {
                if let Some((name, _)) = rest.split_once('}') {
                    names.insert(name.into());
                }
            }
        }
    }
    names
}

/// Whether `plan` declares any app source rows needing a call carrier.
pub fn has_app_sources(plan: &Plan) -> bool {
    app_source_names(plan).next().is_some()
}

fn uses_midi(plan: &Plan) -> bool {
    plan.resources
        .iter()
        .any(|r| plan.str(r.source) == "exactMIDI")
        || crate::native_tables::listeners(plan, EventKind::Midimessage)
            .next()
            .is_some()
        || any_command(plan, |name, _| {
            matches!(name, "sendMIDI" | "requestMIDIAccess")
        })
}

pub(crate) fn sends_activity(name: &str) -> bool {
    matches!(name, "startActivity" | "updateActivity" | "endActivity")
}

/// Whether the plan reads `exactActivities()`, or starts, updates or ends a Live Activity.
pub fn uses_activities(plan: &Plan) -> bool {
    let mut sources = plan.resources.iter().map(|row| plan.str(row.source));
    sources.any(|source| source == "exactActivities")
        || any_instruction(plan, |ins| {
            ins.op == Opcode::Send && sends_activity(plan.str(StrId(ins.args[1] as u32)))
        })
}

/// Whether an element shows the host's time: a `time`, or a `progress` between two instants.
pub fn shows_time(plan: &Plan) -> bool {
    plan.bindings.iter().any(|b| {
        b.kind == BindingKind::Prop
            && matches!(
                PropId::from_wire(b.id),
                Some(PropId::Datetime | PropId::Start | PropId::End)
            )
    })
}

/// True only when no input, reply or frame can ever make this plan report a due
/// time: a host may link it with no clock receiver.
pub fn never_wakes(plan: &Plan) -> bool {
    let fetched = |name| plan.fetch_named(name).is_some();
    let activity = |name| sends_activity(name) || name == exact_plan::COMMIT_TEXT_RANGE;
    let quiet_read =
        |name| fetched(name) || (exact_plan::runner_owned_source(name) && !activity(name));
    let actions_quiet = plan.actions.iter().all(|row| {
        Scan::instructions(&plan.code_at(row.body))
            .filter(|ins| ins.op == Opcode::Send)
            .map(|ins| plan.str(StrId(ins.args[1] as u32)))
            .all(|name| fetched(name) || activity(name))
    });
    plan.timers.is_empty()
        && !plan.has_live_sources()
        && !plan.has_timeouts()
        && plan.mutation_failures.is_empty()
        && plan
            .mutations
            .iter()
            .all(|r| r.then.is_none() && r.mode != MutationMode::Queue)
        && plan.module_events.is_empty()
        && plan.tools.is_empty()
        && plan.modules.is_empty()
        && plan.views.is_empty()
        && plan.hatches.is_empty()
        && plan
            .sources
            .iter()
            .all(|r| fetched(plan.str(r.name)) || exact_plan::host_owned_source(plan.str(r.name)))
        && plan
            .resources
            .iter()
            .all(|r| !r.reader && quiet_read(plan.str(r.source)))
        && actions_quiet
        && plan.bindings.iter().all(|r| match r.kind {
            BindingKind::Prop => !matches!(
                PropId::from_wire(r.id),
                Some(PropId::ReorderFor | PropId::Datetime | PropId::Start | PropId::End)
            ),
            BindingKind::Style => !matches!(
                StyleId::from_bit(u32::from(r.id)),
                Some(StyleId::Transition | StyleId::Animation)
            ),
        })
        && plan.sequences.is_empty()
        && !uses_midi(plan)
}

/// App resources read by Canvas surface expressions that do not observe pending state.
pub fn surface_resource_reads(plan: &Plan, codes: impl Iterator<Item = Code>) -> BTreeSet<String> {
    let mut reads = BTreeSet::new();
    let mut observes_pending = BTreeSet::new();
    let mut derives = BTreeSet::new();
    let mut bodies: Vec<_> = codes.collect();
    while let Some(code) = bodies.pop() {
        let (bytes, _) = plan.read_code_at(code);
        for ins in Scan::instructions(&bytes) {
            let at = ins.args[0] as usize;
            match ins.op {
                Opcode::LoadDerive if derives.insert(at) => {
                    if let Some(row) = plan.derives.get(at) {
                        bodies.push(row.body);
                    }
                }
                Opcode::LoadResource => {
                    reads.insert(at);
                }
                Opcode::PendingResource | Opcode::CurrentResource => {
                    observes_pending.insert(at);
                }
                _ => {}
            }
        }
    }
    reads
        .difference(&observes_pending)
        .filter_map(|at| plan.resources.get(*at))
        .filter(|row| plan.resource_each(row).is_none())
        .map(|row| plan.str(row.name).into())
        .collect()
}
