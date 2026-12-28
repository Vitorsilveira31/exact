//! Reports from the players of a UIKit or an Android host.
use super::*;

impl<const DATA: bool, const EDITS: bool, const ROUTES: bool, const SELECT: u32>
    CoreEngine<DATA, EDITS, ROUTES, SELECT>
{
    /// Whether the app takes `event` from this mounted player.
    pub fn hears_player(&self, node: u32, generation: u32, event: EventKind) -> bool {
        self.shown_node(node, generation)
            .is_some_and(|(session, id)| session.handler(id, event).is_some())
    }

    /// `source` is what the player had loaded. An earlier event in the queue can replace it.
    /// A floating window outlives a change of the source, so its events carry an error's name.
    /// `number` holds the bits of a time, a length or a speed.
    pub(super) fn dispatch_media(
        &mut self,
        target: Target,
        event: EventKind,
        number: u64,
        source: &str,
        writes: &mut Vec<Write>,
    ) -> Verdict {
        let session = self.session.as_ref().expect("mounted target");
        let Some(id) = session
            .shown_target(&self.view.numbers, target.node, target.generation)
            .filter(|&id| session.handler(id, event).is_some())
        else {
            return Verdict::Dropped;
        };
        let picture = matches!(
            event,
            EventKind::Enterpictureinpicture
                | EventKind::Leavepictureinpicture
                | EventKind::Pictureinpictureerror
        );
        if !matches!(
            self.view.sites.site(session.core(), id),
            Some((Kind::Video, _))
        ) || !picture && self.document_source(id).as_deref() != Some(source)
        {
            return Verdict::Dropped;
        }
        let payload = match event {
            EventKind::Error => Some(Value::str("error")),
            EventKind::Pictureinpictureerror => Some(Value::str(source)),
            EventKind::Playing
            | EventKind::Timeupdate
            | EventKind::Durationchange
            | EventKind::Ratechange => {
                let number = f64::from_bits(number);
                if !number.is_finite() || number < 0. {
                    return Verdict::AppRefused;
                }
                Some(Value::Number(number))
            }
            _ => None,
        };
        self.deliver_action(id, event, payload, writes)
    }
}
