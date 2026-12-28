//! Every contact of a world that opted in to multi-touch, each in the slot it keeps
//! from its down to its release. The platform's pointer numbers stay here.
use super::{AndroidEvent, AndroidInputAdapter};
use exact_android_shell::{strays_farther, Phase, PointerSample};
use exact_game_core::{ContactSlot, PointerPhase};
use exact_game_host::HostTime;

const _: () = assert!(ContactSlot::ALL.len() == exact_game_mount::CONTACTS as usize);

#[derive(Clone, Copy, Debug)]
pub(super) struct Contact {
    id: i32,
    points: [f32; 2],
    /// Where it went down.
    anchor: [f32; 2],
}

pub(super) type Contacts = [Option<Contact>; ContactSlot::ALL.len()];

impl AndroidInputAdapter {
    pub(super) fn contact(&mut self, sample: PointerSample) {
        self.set_density(sample.density);
        let at = HostTime(sample.at_ns);
        let points = [sample.x_px / self.density, sample.y_px / self.density];
        let finite = points.into_iter().all(f32::is_finite);
        let same = |held: &Option<Contact>| held.is_some_and(|held| held.id == sample.id);
        let held = self.contacts.iter().position(same);
        match (sample.phase, held) {
            (Phase::Down, _) => {
                // A gesture's first down has no other pointer beside it, and the platform
                // gives a pointer's number to a later one.
                if sample.primary {
                    self.cancel_contacts(at);
                } else if let Some(slot) = held {
                    self.end_contact(slot, at, PointerPhase::Cancel, None);
                }
                if !(0..32).contains(&sample.id) || !self.admits_downs() || !finite {
                    return;
                }
                let free = self.contacts.iter().position(Option::is_none);
                let Some(slot) = free.filter(|_| self.has_room_for_new_hold()) else {
                    self.dropped_downs += 1;
                    return;
                };
                self.contacts[slot] = Some(Contact {
                    id: sample.id,
                    points,
                    anchor: points,
                });
                self.push_contact(slot, at, PointerPhase::Down, points);
            }
            (Phase::Move, Some(slot)) if finite => self.move_contact(slot, at, points),
            (Phase::Up, Some(slot)) => {
                self.end_contact(slot, at, PointerPhase::Up, finite.then_some(points));
            }
            (Phase::Cancel, Some(slot)) => {
                self.end_contact(slot, at, PointerPhase::Cancel, finite.then_some(points));
            }
            _ => {}
        }
    }

    pub(super) fn cancel_contacts(&mut self, at: HostTime) {
        for slot in 0..self.contacts.len() {
            self.end_contact(slot, at, PointerPhase::Cancel, None);
        }
    }

    /// Ends the slot's contact, at its last points unless the release gives others. Its
    /// down reserved the room.
    fn end_contact(
        &mut self,
        slot: usize,
        at: HostTime,
        phase: PointerPhase,
        points: Option<[f32; 2]>,
    ) {
        if let Some(contact) = self.contacts[slot].take() {
            self.push_contact(slot, at, phase, points.unwrap_or(contact.points));
        }
    }

    /// Keeps each contact's latest move and, before it, its farthest from the down while
    /// that is farther, as `replaced_moves` does. The moves of other contacts may lie
    /// between the two; a down or a release may not.
    fn move_contact(&mut self, slot: usize, at: HostTime, points: [f32; 2]) {
        let full = self.spare() == 0;
        let Some(contact) = &mut self.contacts[slot] else {
            return;
        };
        contact.points = points;
        let anchor = contact.anchor;
        let mut run = self
            .pending
            .iter()
            .enumerate()
            .rev()
            .map_while(|(index, event)| match event {
                AndroidEvent::Contact {
                    phase: PointerPhase::Move,
                    slot,
                    points,
                    ..
                } => Some((index, *slot, *points)),
                _ => None,
            })
            .filter(|(_, of, _)| of.index() == slot);
        let replaced = match (run.next(), run.next()) {
            (None, _) if full => return,
            (None, _) => [None, None],
            (Some((latest, _, kept)), None) => {
                let keep = !full && strays_farther(anchor, kept, points);
                [(!keep).then_some(latest), None]
            }
            (Some((latest, ..)), Some((farthest, _, kept))) => {
                let keep = strays_farther(anchor, kept, points);
                [Some(latest), (!keep).then_some(farthest)]
            }
        };
        for index in replaced.into_iter().flatten() {
            self.pending.remove(index);
        }
        self.push_contact(slot, at, PointerPhase::Move, points);
    }

    fn push_contact(&mut self, slot: usize, at: HostTime, phase: PointerPhase, points: [f32; 2]) {
        self.pending.push(AndroidEvent::Contact {
            at,
            slot: ContactSlot::ALL[slot],
            phase,
            points,
        });
    }
}

#[cfg(test)]
mod tests;
