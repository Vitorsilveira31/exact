//! Which listening elements hold the element that VoiceOver reads (LLP 1172.015 E3).
use super::*;

impl<const DATA: bool, const EDITS: bool, const ROUTES: bool, const SELECT: u32>
    CoreEngine<DATA, EDITS, ROUTES, SELECT>
{
    /// The cursor is on `target`, or outside this session when `value` is `none`. Each listener
    /// that it left hears `false` before each one that it entered hears `true`. A listener around
    /// both elements hears nothing.
    pub(super) fn move_access_focus(
        &mut self,
        target: Target,
        value: &str,
        writes: &mut Vec<Write>,
    ) -> Verdict {
        let kind = EventKind::Accessibilityfocuschange;
        let mut now = Vec::new();
        // A stop report has no target. Its carrier may already have left the scene.
        let focused = if value == "none" {
            None
        } else {
            let Some((session, id)) = self.shown_node(target.node, target.generation) else {
                return Verdict::Dropped;
            };
            session.reader().ancestor(id, |slot| {
                if session.handler(slot, kind).is_some() {
                    now.push(slot);
                }
                false
            });
            Some(id)
        };
        let mut held = core::mem::take(&mut self.receiver.access_focus).into_vec();
        let common = held
            .iter()
            .zip(now.iter().rev())
            .take_while(|(a, b)| a == b)
            .count();
        let mut verdict = Verdict::Dropped;
        // Only advance past a change once the action succeeds. The next report can retry it.
        while held.len() > common {
            let slot = *held.last().unwrap();
            if self.focus_listener_live(slot) {
                verdict = self.deliver_action(slot, kind, Some(Value::Bool(false)), writes);
                if verdict != Verdict::Accepted {
                    break;
                }
            }
            held.pop();
        }
        if let Some(id) = focused.filter(|_| held.len() == common) {
            for slot in now.into_iter().rev().skip(common) {
                // An earlier action may have unmounted the target or its listener.
                if !self.focus_listener_live(id) || !self.focus_listener_live(slot) {
                    break;
                }
                verdict = self.deliver_action(slot, kind, Some(Value::Bool(true)), writes);
                if verdict != Verdict::Accepted {
                    break;
                }
                held.push(slot);
            }
        }
        held.retain(|&slot| self.focus_listener_live(slot));
        self.receiver.access_focus = held.into_boxed_slice();
        verdict
    }
}
