//! What the events of a plan ask of the page.
use super::*;

pub(crate) fn kinds(plan: &Plan) -> Vec<EventKind> {
    let mut kinds: Vec<_> = plan.handlers.iter().map(|handler| handler.event).collect();
    // The `error` of a folder input is a plain listener. The event runtime knows only a player's.
    if kinds.contains(&EventKind::Error)
        && !(plan.nodes.iter()).any(|node| {
            handles(plan, &node, EventKind::Error) && !exact_core_plan::file_input(plan, &node)
        })
    {
        kinds.retain(|kind| *kind != EventKind::Error);
    }
    kinds
}
/// The names of the media events that the document sends to `node`. The events of a native view
/// and of a canvas come from their modules, and `error` of a file input from the picker's script.
pub(crate) fn media(plan: &Plan, node: &NodesRow) -> Vec<&'static str> {
    use exact_kernel_style::NodeType::{Canvas, NativeView};
    if [NativeView as u8, Canvas as u8].contains(&node.node_type)
        || exact_core_plan::file_input(plan, node)
    {
        return vec![];
    }
    node.handlers
        .iter()
        .filter_map(|id| admit_for(plan.handler(id).event, true).ok())
        .filter(|row| row.attachment == Attachment::Media)
        .map(|row| row.dom)
        .collect()
}

/// Whether a field sends the presses on its atoms. The compiler admits them on a `text` and a
/// `textarea`.
pub(crate) fn presses_field(plan: &Plan) -> bool {
    let input = exact_kernel_style::NodeType::TextInput as u8;
    let press = EventKind::Atompress;
    plan.handlers.iter().any(|h| h.event == press)
        && (plan.nodes.iter()).any(|node| node.node_type == input && handles(plan, &node, press))
}

/// Whether the plan has a `select multiple`. One on another route counts: a page can open that
/// route in place, with the event runtime it has.
pub(crate) fn chooses_several(plan: &Plan) -> bool {
    use exact_kernel_style::PropId;
    let holds = |node: &NodesRow, id: PropId, word: Option<&str>| {
        node.bindings.iter().map(|b| plan.binding(b)).any(|b| {
            b.kind == exact_plan::BindingKind::Prop
                && b.id == id as u16
                && word.is_none_or(|word| mentions(plan, &b, word))
        })
    };
    plan.nodes.iter().any(|node| {
        holds(&node, PropId::Multiple, None) && holds(&node, PropId::Type, Some("select"))
    })
}

pub(crate) fn dataset(binding: &BindingsRow) -> bool {
    binding.kind == exact_plan::BindingKind::Prop
        && binding.id == exact_kernel_style::PropId::Dataset as u16
}

pub(crate) fn dataset_mentions(plan: &Plan, binding: &BindingsRow, word: &str) -> bool {
    dataset(binding) && mentions(plan, binding, word)
}

pub(crate) fn mentions(plan: &Plan, binding: &BindingsRow, word: &str) -> bool {
    exact_plan::bytecode::instructions(plan.code(binding.expr)).any(|ins| {
        ins.is_ok_and(|i| {
            i.op == exact_plan::Opcode::Str && plan.str(exact_plan::StrId(i.args[0] as u32)) == word
        })
    })
}

pub(crate) fn layout_pan(plan: &Plan) -> bool {
    let has = |kind| plan.handlers.iter().any(|h| h.event == kind);
    has(EventKind::Pan)
        || (has(EventKind::Panrelease)
            && plan.nodes.iter().any(|node| {
                handles(plan, &node, EventKind::Panrelease)
                    && !exact_core_plan::presentation::has_gesture(plan, &node)
            }))
}

/// Whether a condition turns a layout pan on and off.
pub(crate) fn pan_switch(plan: &Plan) -> bool {
    (plan.strings.iter()).any(|s| s == contract_lower::dataset::PAN_KEY)
}

/// Whether a layout pan starts only near one side of its box.
pub(crate) fn pan_start(plan: &Plan) -> bool {
    (plan.strings.iter()).any(|s| s == contract_lower::dataset::PAN_START_KEY)
}

pub(crate) fn drags(kinds: &[EventKind]) -> bool {
    kinds.contains(&EventKind::Dragenter) || kinds.contains(&EventKind::Dragleave)
}

/// Whether an action takes the record of a file drag or its drop.
pub(crate) fn drag_record(plan: &Plan) -> bool {
    plan.handlers.iter().any(|h| {
        (h.event == EventKind::Drop || drags(&[h.event]))
            && plan.action(h.action).params.len > h.args.len
    })
}

/// Whether an action takes the box under the pointer.
pub(crate) fn hover_record(plan: &Plan) -> bool {
    plan.takes_event_record(EventKind::Hover, 1)
}

pub(crate) fn keyboard(kind: EventKind) -> bool {
    matches!(
        kind,
        EventKind::Key | EventKind::Keyup | EventKind::Keycapture
    )
}

/// Capture before activation can move the handler. A child may have its own role.
pub(crate) fn hold_point(offsets: bool) -> String {
    optional(offsets, || {
        let point = press_point!("h");
        format!(
            "if(e.detail){{const h=e.target.closest?.('[data-exact-point]');if(h)e._point={point};}}"
        )
    })
}

/// `source` keeps the click that the reader made, which a new event cannot repeat in full.
pub(crate) fn replay_click(mouse: bool, offsets: bool, source: bool) -> &'static str {
    match (mouse, offsets, source) {
        (_, true, true) => {
            "dispatchEvent(Object.assign(new MouseEvent('click',e),{_point:e._point,_source:e}))"
        }
        (_, true, false) => {
            "dispatchEvent(Object.assign(new MouseEvent('click',e),{_point:e._point}))"
        }
        (_, false, true) => "dispatchEvent(Object.assign(new MouseEvent('click',e),{_source:e}))",
        (true, false, false) => "dispatchEvent(new MouseEvent('click',e))",
        (false, false, false) => "click()",
    }
}

pub(crate) fn reads_click_source(plan: &Plan) -> bool {
    plan.optional_fields("MouseEvent")
        .any(|field| field != "defaultPrevented")
}

/// The fields of an event record that only an app that reads them has, each after a comma.
pub(crate) fn optional_fields(plan: &Plan, record: &str) -> String {
    let source = choose(record == "MouseEvent", "(e._source??e)", "e");
    let fields = plan.optional_fields(record).filter_map(|field| {
        Some(match field {
            // The templates of the pointer payload write these.
            "isPrimary" | "characterRange" => return None,
            "samples" => concat!(
                ",cancelled||e.type==='contextmenu'?[]:",
                "(s=> (s?.length?s:[e]).map(p=>[p.clientX-box.left-node.clientLeft,",
                "p.clientY-box.top-node.clientTop,p.timeStamp]))",
                "(e.type==='pointermove'&&e.getCoalescedEvents?.())"
            )
            .into(),
            "target" if record == "KeyboardEvent" => ",e.target.id??''".into(),
            // A label is an element of its own, which the author cannot name.
            "target" => format!(",{source}.target.closest?.('[id]')?.id??''"),
            "defaultPrevented" => ",e.defaultPrevented".into(),
            // Some browsers send a plain `MouseEvent` for a click.
            "pointerType" => format!(",{source}.pointerType??(e.detail?'mouse':'')"),
            "width" | "height" => format!(",e.{field}??1"),
            "movementX" | "movementY" => format!(",e.{field}"),
            modifier => format!(",{source}.{modifier}"),
        })
    });
    fields.collect()
}

pub(crate) fn menu_record(plan: &Plan, handler: &HandlersRow) -> bool {
    handler.event == EventKind::Contextmenu
        && plan.action(handler.action).params.len > handler.args.len
}

pub(crate) fn key_record(plan: &Plan, handler: &HandlersRow) -> bool {
    keyboard(handler.event) && plan.action(handler.action).params.len > handler.args.len + 1
}

pub(crate) fn modal_keys(plan: &Plan) -> bool {
    plan.handlers.iter().any(|h| keyboard(h.event))
        && plan.bindings.iter().any(|b| {
            b.kind == exact_plan::BindingKind::Prop
                && b.id == exact_kernel_style::PropId::SemanticTag as u16
                && mentions(plan, &b, "dialog")
        })
}

pub(crate) fn root_capture(plan: &Plan) -> bool {
    let capture = EventKind::Keycapture;
    plan.handlers.iter().any(|h| h.event == capture)
        && plan
            .nodes
            .iter()
            .any(|n| n.parent.is_none() && handles(plan, &n, capture))
}

pub(crate) const ROOT_CAPTURE: &str = "if(row.event[1]==='Capture')n._keyCapture=run;";

pub(crate) fn hover(plan: &Plan) -> bool {
    plan.handlers.iter().any(|h| h.event == EventKind::Hover)
}
