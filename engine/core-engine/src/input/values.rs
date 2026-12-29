//! The event that a field action sends, and the values that go with it.
use super::*;

pub(crate) fn mouse_hover(bounds: Option<[f32; 4]>) -> [Value; 2] {
    let mut record: Vec<_> = bounds
        .unwrap_or_default()
        .into_iter()
        .map(|v| Value::Number(v.into()))
        .collect();
    record.push(Value::str("mouse"));
    [Value::Bool(bounds.is_some()), Value::record(record)]
}

/// The Contract record `MarkdownSelection`. A host without pills has no selected atom.
#[cfg(feature = "contact-input")]
pub(crate) fn markdown_selection(selection: &exact_engine_api::MarkdownSelection) -> Value {
    Value::record(vec![
        Value::str(&selection.formats),
        Value::Bool(selection.mixed),
        Value::str(&selection.link),
        Value::str(&selection.unavailable),
        Value::str(""),
    ])
}

pub(crate) fn field_kind(action: &FieldAction) -> EventKind {
    use exact_engine_api::FieldAction::*;
    match action {
        Focus(_) => EventKind::Focus,
        Hover(_) => EventKind::Hover,
        #[cfg(feature = "contact-input")]
        Contact(contact) => match contact.edge {
            exact_engine_api::ContactEdge::Down => EventKind::Pointerdown,
            exact_engine_api::ContactEdge::Move | exact_engine_api::ContactEdge::Over => {
                EventKind::Pointermove
            }
            exact_engine_api::ContactEdge::Up => EventKind::Pointerup,
            exact_engine_api::ContactEdge::Cancel => EventKind::Pointercancel,
        },
        #[cfg(feature = "contact-input")]
        Select(_) => EventKind::Selectionchange,
        #[cfg(feature = "context-input")]
        ContextMenu => EventKind::Contextmenu,
        #[cfg(feature = "intersections")]
        Intersect { .. } => EventKind::Intersect,
        #[cfg(feature = "intersections")]
        Resize => EventKind::Resize,
        Dialog(input) if input.command.is_none() => EventKind::Cancel,
        Dialog(_) => EventKind::Press,
        Control(ControlEdit::Adjust { commit: false, .. }) => EventKind::Input,
        Files(None) => EventKind::Cancel,
        Files(Some(wire)) if wire.is_empty() => EventKind::Error,
        Change(_) | Control(_) | Choose(_) | Files(_) => EventKind::Change,
        Blur(_) => EventKind::Blur,
        Submit => EventKind::Submit,
        #[cfg(feature = "contact-input")]
        Formats(_) => EventKind::Select,
    }
}
