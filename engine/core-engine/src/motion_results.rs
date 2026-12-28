//! Runs the action of `motion("id", then=action)` once the host reports that the element has
//! finished the motion of that update (LLP 1172.012 E13).
use super::*;
use exact_scene::{Revision, Side};

pub(super) struct Motion {
    ticket: u32,
    node: u32,
    generation: u32,
    /// The last later revision that changed the element.
    changed: u64,
}

/// Whether a revision writes or removes a row of `node`.
struct Rewrites<'a> {
    revision: &'a Revision,
    node: u32,
    found: bool,
}

impl exact_scene::Visit for Rewrites<'_> {
    fn side<R: Side>(&mut self) {
        let mut rows = R::rows(self.revision).iter();
        self.found |= R::BY_NODE && rows.any(|row| row.key() == u64::from(self.node));
        let mut removals = self.revision.removals.iter();
        self.found |= R::BY_NODE
            && removals.any(|r| r.table == R::TABLE as u32 && r.key == u64::from(self.node));
    }
}

fn changes(revision: &Revision, node: u32) -> bool {
    let mut rows = Rewrites {
        revision,
        node,
        found: revision.nodes.iter().any(|row| row.node == node),
    };
    exact_scene::each_side(&mut rows);
    rows.found
}

impl<const DATA: bool, const EDITS: bool, const ROUTES: bool, const SELECT: u32>
    CoreEngine<DATA, EDITS, ROUTES, SELECT>
{
    /// Remember the tickets that this revision, or a turn without one, hands to the host.
    pub(super) fn await_motions(&mut self, tickets: Vec<(u32, u32)>) {
        let scene = self.view.scene.snapshot();
        let motions = tickets.into_iter().map(|(ticket, node)| Motion {
            ticket,
            node,
            generation: scene.item(node).map_or(0, |item| item.node.generation),
            changed: 0,
        });
        self.window.motions.extend(motions);
    }

    /// Note which awaited elements a new revision changes or removes.
    pub(super) fn note_motions(&mut self, revision: &Revision) {
        let scene = self.view.scene.snapshot();
        for motion in self.window.motions.iter_mut().filter(|m| m.node != 0) {
            let live = scene.item(motion.node).map(|item| item.node.generation);
            let gone = live != Some(motion.generation);
            if gone || changes(revision, motion.node) {
                motion.changed = revision.header.revision;
            }
            if gone {
                motion.node = 0;
            }
        }
    }

    /// Forget the tickets of a revision that the host refused. It never saw them.
    pub(super) fn drop_motions(&mut self, shown: Acknowledgement) {
        let flight = self.window.in_flight_host_commands.as_ref();
        for command in flight.filter(|f| f.0 == shown).map_or(&[][..], |f| &f.1) {
            if let HostCommand::AwaitMotion(ticket, _) = *command {
                self.window.motions.retain(|m| m.ticket != ticket);
                if let Some(session) = &mut self.session {
                    session.forget_motion(ticket);
                }
            }
        }
    }

    /// The host's `finished`, or `cancelled` for a motion that a later change took over. `seen` is
    /// the revision that the host showed. If a later one changed the element, the answer comes from
    /// before that change and nothing runs. A motion refuses any other outcome and still waits for
    /// its own. `None` leaves the answer to the reveals.
    pub(super) fn finish_motion(
        &mut self,
        seen: u64,
        ticket: u64,
        outcome: &str,
        writes: &mut Vec<Write>,
    ) -> Option<Verdict> {
        let ours = matches!(outcome, "finished" | "cancelled");
        let motions = &mut self.window.motions;
        let Some(at) = motions.iter().position(|m| u64::from(m.ticket) == ticket) else {
            return ours.then_some(Verdict::Dropped);
        };
        if !ours {
            return Some(Verdict::AppRefused);
        }
        let motion = motions.remove(at);
        if outcome == "finished" && motion.changed <= seen {
            return Some(self.run_result(ticket, outcome, writes));
        }
        if let Some(session) = &mut self.session {
            session.forget_motion(motion.ticket);
        }
        Some(Verdict::Dropped)
    }
}

#[cfg(all(test, exact_native))]
#[path = "motion_results_tests.rs"]
mod tests;
