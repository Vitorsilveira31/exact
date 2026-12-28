//! The pointer events and the selections that a host takes from its native widgets.
use super::*;
use exact_engine_api::{Contact, ContactEdge, TextSelection};

impl<const DATA: bool, const EDITS: bool, const ROUTES: bool, const SELECT: u32>
    CoreEngine<DATA, EDITS, ROUTES, SELECT>
{
    /// The handler of this event, and its record. A press that the system or the app ended is a
    /// `pointerup` where nothing hears `pointercancel`.
    pub(super) fn contact_event(
        &self,
        node: u32,
        contact: &Contact,
    ) -> Option<(SlotId, EventKind, Value)> {
        let (session, id) = self.mounted_node(node)?;
        let reader = session.reader();
        let edge = contact.edge;
        if !edge.ends() && (self.view.slot_disabled(&reader, id) || self.slot_inert(&reader, id)) {
            return None;
        }
        let kinds: &[EventKind] = match edge {
            ContactEdge::Down => &[EventKind::Pointerdown],
            ContactEdge::Move | ContactEdge::Over => &[EventKind::Pointermove],
            ContactEdge::Up => &[EventKind::Pointerup],
            ContactEdge::Cancel => &[EventKind::Pointercancel, EventKind::Pointerup],
        };
        let kind = *kinds.iter().find(|k| session.handler(id, **k).is_some())?;
        let held = matches!(edge, ContactEdge::Down | ContactEdge::Move);
        // A move changes no button (https://www.w3.org/TR/pointerevents3/#the-button-property).
        let button = if kind == EventKind::Pointermove {
            -1.
        } else {
            0.
        };
        let offset = Self::release_offset(&self.view, session, node, contact.at);
        let record = pointer_record(
            (["mouse", "touch", "pen"][contact.pointer as usize], 1.),
            offset,
            contact.at.client.map(f64::from),
            button,
            f64::from(u8::from(held)),
            contact.pressure.into(),
            contact.at.modifiers,
            session.pointer_facts(
                id,
                contact.moved.map(f64::from),
                offset,
                contact.at.modifiers,
            ),
        );
        Some((id, kind, record))
    }

    /// Tell an element of the shown scene about the pointer.
    pub fn contact(&mut self, node: u32, contact: &Contact) -> Result<bool, String> {
        let event = self.contact_event(node, contact);
        self.tell_shown(event)
    }

    /// The `selectionchange` handler of a paragraph, and its `Selection`.
    pub(super) fn selection_event(
        &self,
        node: u32,
        selection: &TextSelection,
    ) -> Option<(SlotId, EventKind, Value)> {
        let (session, id) = self.mounted_node(node)?;
        let kind = EventKind::Selectionchange;
        session.handler(id, kind)?;
        let start = f64::from(selection.start);
        let length = selection.text.encode_utf16().count() as f64;
        let lines = selection.lines.iter();
        let lines = lines.map(|line| exact_core_plan::geometry_record(Some(line.map(f64::from))));
        let record = Value::record(vec![
            Value::str(&selection.text),
            Value::Number(start),
            Value::Number(start + length),
            Value::list(lines.collect()),
        ]);
        Some((id, kind, record))
    }

    /// Tell a paragraph of the shown scene what is selected in it.
    pub fn select_text(&mut self, node: u32, selection: &TextSelection) -> Result<bool, String> {
        let event = self.selection_event(node, selection);
        self.tell_shown(event)
    }

    fn tell_shown(&mut self, event: Option<(SlotId, EventKind, Value)>) -> Result<bool, String> {
        let Some((id, kind, record)) = event else {
            return Ok(false);
        };
        let sample = self.sample_turn_clock();
        let session = self.session.as_mut().expect("mounted target");
        let changed = session
            .dispatch_at_args(id, kind, &[record], sample)
            .map_err(|e| format!("{kind:?} dispatch failed: {e:?}"))?;
        #[cfg(not(exact_native))]
        self.after_companion_event(&changed);
        #[cfg(exact_native)]
        {
            let windows = self.project_changes(&changed, false);
            self.apply_changes(windows);
        }
        Ok(true)
    }
}
