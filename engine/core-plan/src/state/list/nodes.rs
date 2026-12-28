use super::*;
use crate::vocab::PropId;
use exact_core::layout_seam::LayoutKind;
use exact_core::style_ir::StylePropId as P;

fn style(p: P, v: Value) -> (Field, Option<Value>) {
    (Field::Style(p, true), Some(v))
}

fn column(id: PropId, v: Value) -> (Field, Option<Value>) {
    let kind = crate::carried_kind(id as u16).unwrap();
    (Field::Column(id as u16, kind), Some(v))
}

fn spacer_fields(size: f64, across: bool) -> Vec<(Field, Option<Value>)> {
    // A horizontal list stretches its spacers, or leaves them without a height.
    let [width, height] = if across {
        [Value::Number(size), Value::str("auto")]
    } else {
        [Value::str("100%"), Value::Number(size)]
    };
    vec![
        style(P::WIDTH, width),
        style(P::SHRINK, Value::Number(0.)),
        style(P::HEIGHT, height),
        column(PropId::AccessibilityElementsHidden, Value::Bool(true)),
    ]
}

pub(super) fn fields(list: &List, child: Child) -> Vec<(Field, Option<Value>)> {
    // A row fills a vertical list. In a horizontal one it takes the width of its content, or of
    // the port when it asks for all of it, and stands as the item of a flex row stands on the web.
    let across = list.options.across();
    let (width, direction) = match across {
        true if !list.options.percentage_height => ("auto", "row"),
        true => ("100%", "row"),
        false => ("100%", "column"),
    };
    let width = style(P::WIDTH, Value::str(width));
    let shrink = style(P::SHRINK, Value::Number(0.));
    match child {
        Child::Space(_, height) => spacer_fields(height, across),
        Child::Row(i) => vec![
            width,
            shrink,
            style(P::DISPLAY, Value::str("flex")),
            style(P::FLEX_DIRECTION, Value::str(direction)),
            style(P::MIN_WIDTH, Value::Number(0.)),
            style(P::BOX_SIZING, Value::str("border-box")),
            #[cfg(all(target_os = "ios", exact_list_selection))]
            style(
                P::PAD_INLINE_START,
                Value::Number(if list.editing { 44. } else { 0. }),
            ),
            column(PropId::ListItemKey, Value::str(&list.row(i).identity)),
            column(PropId::AccessibilityPosInSet, Value::Number((i + 1) as f64)),
            column(
                PropId::AccessibilitySetSize,
                Value::Number(list.len() as f64),
            ),
            (Field::Role, Some(Value::str("listitem"))),
        ],
    }
}

pub(super) fn view(list: &List, child: Child, children: Vec<Node<Value>>) -> Node<Value> {
    let mut wrapper = container(list.key(child), fields(list, child), children);
    if matches!(child, Child::Row(_)) && list.options.percentage_height && !list.options.across() {
        wrapper.kind = LayoutKind::VirtualRow;
    }
    wrapper
}

/// The space of rows that are not in the scene.
pub(super) fn spacer(key: String, height: f64) -> Node<Value> {
    container(key, spacer_fields(height, false), Vec::new())
}

fn container(
    key: String,
    fields: Vec<(Field, Option<Value>)>,
    children: Vec<Node<Value>>,
) -> Node<Value> {
    Node {
        row: exact_core_regions::Row {
            key,
            text: None,
            test_id: None,
        },
        declaration: crate::lists::VIEW,
        kind: LayoutKind::Container,
        fields,
        children,
    }
}
