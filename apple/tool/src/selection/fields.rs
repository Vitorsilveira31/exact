use super::{
    handles, is_header, literal_string, names_role, native, node_props, projects_bar,
    ComponentCache, Mounts, NodesId,
};
use exact_core_plan::{node_bindings, BindingKey};
use exact_kernel_style::style::sides::is_padding;
use exact_plan::{BindingsRow, EventKind, NodesRow, Plan};
use exact_schema::{ControlKind, NodeType, PropId, StyleId};

pub(crate) fn suggestions(plan: &Plan) -> bool {
    use exact_core_plan::{suggests, SuggestionKind};
    suggests(plan, SuggestionKind::Text)
        || suggests(plan, SuggestionKind::Date)
        || suggests(plan, SuggestionKind::Range)
}

/// Whether this Apple product needs date or time input.
pub fn date_picker(plan: &Plan, canvas: bool, all_controls: bool) -> bool {
    DatePickers::select(plan, canvas, all_controls).any()
}

#[derive(Clone, Copy, Debug, Default)]
pub(crate) struct DatePickers {
    pub day: bool,
    pub multiple: bool,
    pub time: bool,
    pub date_time: bool,
}

impl DatePickers {
    pub fn select(plan: &Plan, canvas: bool, all: bool) -> Self {
        Self {
            day: !canvas && (all || exact_apple_stamp::kinds::date_button(plan)),
            multiple: !canvas && (all || exact_core_plan::multiple_dates(plan)),
            time: !canvas && (all || native(plan, "Time")),
            date_time: !canvas && (all || native(plan, "DateTimeLocal")),
        }
    }
    /// The picker of a date with a time extends the time picker.
    pub fn wall_time(self) -> bool {
        self.time || self.date_time
    }
    pub fn button(self) -> bool {
        self.day || self.wall_time()
    }
    pub fn any(self) -> bool {
        self.button() || self.multiple
    }
}

pub(crate) fn caret_color(plan: &Plan) -> bool {
    plan.bindings
        .iter()
        .any(|b| b.is_style(StyleId::CaretColor))
}

pub(crate) fn field_insets(plan: &Plan) -> bool {
    content_insets(plan, |node| is_field(plan, node))
}

pub(super) fn content_insets(plan: &Plan, selected: impl Fn(&NodesRow) -> bool) -> bool {
    plan.nodes.iter().filter(selected).any(|node| {
        node_bindings(plan, &node)
            .any(|b| super::border_width(&b) || b.style_id().is_some_and(is_padding))
    })
}

fn field_property(plan: &Plan, prop: PropId, matches: impl Fn(&BindingsRow) -> bool) -> bool {
    inputs(plan).any(|node| node_props(plan, &node).any(|b| b.is_prop(prop) && matches(&b)))
}

pub(super) fn textareas(plan: &Plan) -> impl Iterator<Item = NodesRow> + '_ {
    inputs(plan).filter(|node| {
        exact_core_plan::vertical_input(plan, node)
            || node_bindings(plan, node).any(|b| {
                b.is_prop(PropId::SemanticTag)
                    && literal_string(plan, b.expr)
                        .is_none_or(|tag| tag.eq_ignore_ascii_case("textarea"))
            })
    })
}

pub fn textarea(plan: &Plan) -> bool {
    textareas(plan).next().is_some()
}

pub fn textarea_input(plan: &Plan) -> bool {
    textareas(plan).any(|node| {
        !exact_core_plan::vertical_input(plan, &node)
            && node.handlers.iter().any(|id| {
                let handler = plan.handler(id);
                handler.event == EventKind::Input
                    && (handles(plan, &node, EventKind::Selectionchange)
                        || plan.takes_record(std::iter::once(handler), 1, |_| true))
            })
    })
}

pub fn search_field(plan: &Plan) -> bool {
    field_property(plan, PropId::Type, |b| can_have_type(plan, b, "search"))
}

pub(crate) fn number_field(plan: &Plan) -> bool {
    field_property(plan, PropId::Type, |b| can_have_type(plan, b, "number"))
}

fn can_have_type(plan: &Plan, b: &BindingsRow, wanted: &str) -> bool {
    let mut found = false;
    let closed = exact_core_plan::closed_words(plan, b, |ty| {
        found |= ty.eq_ignore_ascii_case(wanted);
    });
    found || !closed
}

fn markdown_fields(plan: &Plan) -> impl Iterator<Item = exact_plan::NodesRow> + '_ {
    inputs(plan).filter(|node| {
        crate::admit::last_prop(plan, node, PropId::Markup)
            .is_some_and(|b| literal_string(plan, b.expr) != Some("none"))
    })
}

/// Both hosts draw tasks in read-only previews. Plain fields with atoms need only the reader.
pub fn markdown_editor(plan: &Plan) -> bool {
    markdown_fields(plan).next().is_some()
}

/// Only a dataset on a field can select the grapheme boundary check.
pub fn field_graphemes(plan: &Plan) -> bool {
    inputs(plan).any(|node| exact_core_plan::presentation::field_graphemes(plan, &node))
}

/// The field offers block moves with `-exact-block-handles`, which lowers to a reserved key.
pub fn block_handles(plan: &Plan) -> bool {
    plan.strings.iter().any(|s| s == "exact-block-handles")
}

/// A field offers block moves, or an action names one with a literal, as for the web.
pub fn block_moves(plan: &Plan) -> bool {
    block_handles(plan)
        || (plan.strings.iter()).any(|s| matches!(s, "moveBlockUp" | "moveBlockDown"))
            && exact_core_plan::any_command(plan, |name, _| name == "format")
}

/// A text area that grows with its content, or whose lines are not the control's own: one with
/// letter spacing, or in a plan with fonts that can have a line gap.
pub fn growing_textarea(plan: &Plan) -> bool {
    plan.bindings.iter().any(|b| {
        b.is_style(StyleId::FieldSizing) && literal_string(plan, b.expr) == Some("content")
    }) || textareas(plan)
        .any(|node| exact_core_link::plan_uses_custom_fonts(plan) || letter_spacing(plan, &node))
}

/// A one-line field with letter spacing of its own.
pub fn spaced_field(plan: &Plan) -> bool {
    line_fields(plan).any(|node| letter_spacing(plan, &node))
}

fn letter_spacing(plan: &Plan, node: &NodesRow) -> bool {
    node_bindings(plan, node).any(|b| b.is_style(StyleId::LetterSpacing))
}

pub(super) fn inputs(plan: &Plan) -> impl Iterator<Item = NodesRow> + '_ {
    plan.nodes.iter().filter(|node| is_field(plan, node))
}

/// Whether the host draws a text editor for `node`, and not a colour well.
fn is_field(plan: &Plan, node: &NodesRow) -> bool {
    node.node_type == NodeType::TextInput as u8
        && super::control_kind(plan, node) != Some(ControlKind::Color)
}

/// Whether a field has no value of the page, so its text belongs to the editor.
pub fn field_without_value(plan: &Plan) -> bool {
    inputs(plan).any(|node| !super::has_prop(plan, &node, PropId::Value))
}

/// A field that can refuse an edit: it is read-only, or it shows a value that nothing here changes.
pub(crate) fn field_refuses(plan: &Plan) -> bool {
    use exact_plan::{Opcode as Op, Value};
    if exact_core_link::plan_uses_vertical_input(plan) {
        return true;
    }
    // Contract lowers readonly to editable = !readonly.
    let editable = [Op::Bool as u8, 0, Op::Not as u8, Op::Return as u8];
    let edits = [
        EventKind::Input,
        EventKind::Change,
        EventKind::Compositionend,
    ];
    inputs(plan).any(|node| {
        let prop = |id| crate::admit::last_prop(plan, &node, id);
        if let Some(b) = prop(PropId::Editable) {
            return exact_core_plan::literal_value(plan, &b) != Some(Value::Bool(true))
                && plan.code_at(b.expr) != editable;
        }
        prop(PropId::Value).is_some_and(|b| !exact_plan::is_literal(plan, &plan.code_at(b.expr)))
            && !edits.into_iter().any(|event| handles(plan, &node, event))
    })
}

/// A field with a value and only an input handler already uses the ordinary editor.
pub(crate) fn field_policy(plan: &Plan) -> bool {
    let observes_focus =
        focus_listener(plan, EventKind::Focus) || focus_listener(plan, EventKind::Blur);
    inputs(plan).any(|node| {
        observes_focus
            || node.handlers.len != 1
            || !handles(plan, &node, EventKind::Input)
            || !super::has_prop(plan, &node, PropId::Value)
            || super::node_props(plan, &node).any(|b| {
                b.is_prop(PropId::Editable)
                    || b.is_prop(PropId::Type) && field_type_may_be_secure(plan, b.expr)
            })
    })
}

fn field_type_may_be_secure(plan: &Plan, expr: exact_plan::Code) -> bool {
    literal_string(plan, expr).is_none_or(|value| value.eq_ignore_ascii_case("password"))
}

pub(super) fn line_fields(plan: &Plan) -> impl Iterator<Item = NodesRow> + '_ {
    inputs(plan).filter(|node| {
        !exact_core_plan::vertical_input(plan, node)
            && !node_bindings(plan, node).any(|b| {
                b.is_prop(PropId::SemanticTag) && literal_string(plan, b.expr) == Some("textarea")
            })
    })
}

/// Whether a field of one line has neither a bezel nor a focus ring.
pub fn bare_field(plan: &Plan) -> bool {
    let bare = |b: BindingsRow| {
        b.is_style(exact_schema::StyleId::Appearance)
            && literal_string(plan, b.expr) == Some("none")
    };
    exact_core_plan::uses_focus_ring_override(plan)
        && line_fields(plan).any(|node| {
            exact_core_plan::suppress_focus_ring::<{ u32::MAX }>(plan, &node)
                && node_bindings(plan, &node).any(bare)
        })
}

/// Whether a field of one line can be a password field.
pub fn password_field(plan: &Plan) -> bool {
    line_fields(plan).any(|node| {
        node_bindings(plan, &node)
            .any(|b| b.is_prop(PropId::Type) && can_have_type(plan, &b, "password"))
    })
}

pub(crate) fn secure_field_text(plan: &Plan) -> bool {
    field_property(plan, PropId::Type, |b| {
        field_type_may_be_secure(plan, b.expr)
    })
}

fn focus_listener(plan: &Plan, event: EventKind) -> bool {
    use exact_plan::EventKind::{Blur, Focus, Focusin, Focusout};
    match event {
        Focus => super::listens(plan, Focusin),
        Blur => super::listens(plan, Focusout),
        _ => false,
    }
}

/// The scene selects individual fields once the containing groups are mounted.
pub(crate) fn field_handles(plan: &Plan, event: EventKind) -> bool {
    let observed = focus_listener(plan, event);
    inputs(plan).any(|node| observed || handles(plan, &node, event))
}

pub fn field_submit(plan: &Plan) -> bool {
    field_handles(plan, EventKind::Submit)
}

pub(crate) fn field_completion(plan: &Plan) -> bool {
    use EventKind::{Change, Input};
    inputs(plan).any(|node| handles(plan, &node, Input) && handles(plan, &node, Change))
}

fn in_alert(plan: &Plan, selected: impl Fn(&NodesRow) -> bool) -> bool {
    !alert_nodes(plan, selected).is_empty()
}

/// The selected nodes that an alert can present.
pub(crate) fn alert_nodes(plan: &Plan, selected: impl Fn(&NodesRow) -> bool) -> Vec<NodesId> {
    let mut cache = ComponentCache::default();
    let mounts = Mounts::new(plan, &mut cache);

    let alert = |id: NodesId| {
        node_props(plan, &plan.node(id)).any(|row| {
            row.id == PropId::AccessibilityRole as u16
                && names_role(plan, row.expr, &["alertdialog"])
        })
    };
    (0..)
        .map(NodesId)
        .zip(plan.nodes.iter())
        .filter(|(id, field)| {
            selected(field)
                && std::iter::once(*id)
                    .chain(mounts.ancestors(field))
                    .any(alert)
        })
        .map(|(id, _)| id)
        .collect()
}

pub(crate) fn unsupported_keyboard_contexts(plan: &Plan) -> Vec<NodesId> {
    if !super::keyboard_context(plan) {
        return Vec::new();
    }
    let selected = |node: &NodesRow| super::has_prop(plan, node, PropId::KeyboardContext);
    let alerts = alert_nodes(plan, selected);
    let mut cache = ComponentCache::default();
    let mounts = Mounts::new(plan, &mut cache);
    (0..)
        .map(NodesId)
        .zip(plan.nodes.iter())
        .filter(|(_, node)| selected(node))
        .filter(|(id, node)| {
            if super::native_kind(plan, node) != Some(exact_scene_images::Kind::Field)
                || alerts.contains(id)
            {
                return true;
            }
            let search = plan.router.is_some()
                && node_props(plan, node)
                    .any(|b| b.is_prop(PropId::Type) && can_have_type(plan, &b, "search"));
            search
                && mounts.ancestors(node).into_iter().any(|id| {
                    let parent = plan.node(id);
                    is_header(plan, &parent) && projects_bar(plan, &parent)
                        || super::bars::bottom_toolbar(plan, &parent)
                })
        })
        .map(|(id, _)| id)
        .collect()
}

pub fn prompt_fields(plan: &Plan) -> bool {
    in_alert(plan, |node| is_field(plan, node))
}

fn is_default(plan: &Plan, node: &NodesRow) -> bool {
    node_props(plan, node)
        .any(|b| b.is_prop(PropId::ReturnPresses) && b.direct_text(plan) == Some("default"))
}

fn has_role(plan: &Plan, node: &NodesRow) -> bool {
    node_props(plan, node).any(|b| b.is_prop(PropId::ButtonRole))
}

pub fn alert_default(plan: &Plan) -> bool {
    in_alert(plan, |node| is_default(plan, node))
}

/// Whether a header button takes Return or has a system role.
pub fn header_default(plan: &Plan) -> bool {
    if plan.router.is_none() {
        return false;
    }
    let mut cache = ComponentCache::default();
    let mut selected = false;
    Mounts::new(plan, &mut cache).visit_child_sites(|child, parent, _| {
        let node = plan.node(child);
        if !selected && (is_default(plan, &node) || has_role(plan, &node)) {
            let header = plan.node(parent);
            selected = is_header(plan, &header) && projects_bar(plan, &header);
        }
    });
    selected
}

#[cfg(test)]
mod tests {
    use super::caret_color;

    #[test]
    fn only_a_caret_colour_selects_the_code_that_tints_fields() {
        let selects = |attribute: &str| {
            let plan = contract::compile(&format!(
                "component App:\n  view:\n    textarea aria-label=\"Note\" {attribute}\n"
            ))
            .unwrap();
            (caret_color(&plan), super::super::appearance(&plan))
        };
        assert!(selects("caret-color=\"#123456\"").0);
        assert!(!selects("accent-color=\"#123456\"").0);
        // UIKit has no handle to resize a text view, so `none` selects nothing.
        assert_eq!(selects("resize=\"none\""), (false, false));
    }
}
