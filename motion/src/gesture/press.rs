//! When a drag takes the press under it (`LLP 1215.003`).

use super::{
    GestureEventKind, GestureProgramEvent, GestureRuntime, PointerPhase, PointerSample, ProgramId,
};
use crate::{Property, Value};

/// How far a finger or a release moves before it is no longer an unsteady tap, in logical px.
/// A drag begins earlier, at the platform's slop.
const PRESS_TRAVEL: f64 = 10.0;

/// Follows the contacts of one session for a host that must cancel presses itself.
#[derive(Debug, Default)]
pub struct PressClaim {
    contacts: Vec<(u32, [f64; 2])>,
    /// Where each running drag caught its element.
    caught: Vec<(ProgramId, Property, Value)>,
}

impl PressClaim {
    /// Whether `sample`, which produced `events`, takes the press under its drag. A swipe
    /// with `cancel-press=knee` takes it at the knee. Any other swipe takes it only when it
    /// commits, which its host sees as a commit.
    pub fn step(
        &mut self,
        sample: &PointerSample,
        events: &[GestureProgramEvent],
        runtime: &GestureRuntime,
    ) -> bool {
        let at = [sample.x, sample.y];
        let contact = self.contacts.iter().position(|c| c.0 == sample.pointer_id);
        let far = contact.is_some_and(|i| {
            let from = self.contacts[i].1;
            f64::hypot(at[0] - from[0], at[1] - from[1]) >= PRESS_TRAVEL
        });
        if let (Some(i), true) = (contact, sample.phase != PointerPhase::Move) {
            self.contacts.swap_remove(i);
        }
        if sample.phase == PointerPhase::Down {
            self.contacts.push((sample.pointer_id, at));
            // A gesture that was removed during its drag reports no end.
            self.caught.retain(|c| runtime.drag_takes_press(c.0));
        }
        let mut takes = false;
        for event in events {
            match *event {
                GestureProgramEvent::Lifecycle {
                    program_id: id,
                    property,
                    kind,
                    committed_target,
                    ..
                } if runtime.drag_takes_press(id) => {
                    let caught = self
                        .caught
                        .iter()
                        .find(|c| (c.0, c.1) == (id, property))
                        .map(|c| c.2);
                    let flicked = committed_target.zip(caught).is_some_and(|(to, from)| {
                        f64::hypot(to.x - from.x, to.y - from.y) >= PRESS_TRAVEL
                    });
                    takes |= kind != GestureEventKind::Cancelled && (far || flicked);
                    if kind != GestureEventKind::Changed {
                        self.caught.retain(|c| c.0 != id);
                    }
                }
                // The first value of a drag is where it caught the element. A photo reports its
                // moves only here.
                GestureProgramEvent::Present {
                    program_id: id,
                    property,
                    value,
                    ..
                } if runtime.drag_takes_press(id) => {
                    takes |= far;
                    if !self.caught.iter().any(|c| (c.0, c.1) == (id, property)) {
                        self.caught.push((id, property, value));
                    }
                }
                GestureProgramEvent::Present {
                    program_id: id,
                    property: Property::Translate,
                    value,
                    ..
                } => takes |= runtime.knee_takes_press(id, value.x),
                _ => {}
            }
        }
        takes
    }
}

/// The press under a swipe with `cancel-press=knee`, for a host that otherwise ends a press as
/// soon as a drag begins. A new contact starts with the default.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub enum KneePress {
    /// No drag has begun.
    #[default]
    Unmoved,
    /// Only swipes that leave the press to their knee have begun, and none has reached it.
    Waits,
    /// The press is over for this contact, also when the drag turns back.
    Taken,
}

impl KneePress {
    /// Applies what one sample or deadline of the contact produced.
    pub fn step(&mut self, events: &[GestureProgramEvent], runtime: &GestureRuntime) {
        for event in events {
            let taken = match *event {
                GestureProgramEvent::Lifecycle {
                    program_id,
                    kind: GestureEventKind::Began,
                    ..
                } => !runtime.press_ends_at_knee(program_id),
                GestureProgramEvent::Present {
                    program_id, value, ..
                } => runtime.knee_takes_press(program_id, value.x),
                GestureProgramEvent::Commit(_) => true,
                _ => continue,
            };
            if taken {
                *self = Self::Taken;
            } else if *self == Self::Unmoved {
                *self = Self::Waits;
            }
        }
    }
}
