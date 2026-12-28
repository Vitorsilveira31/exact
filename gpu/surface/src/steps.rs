use crate::{Input, Phase, Pinch, Pointer, Wheel};

/// A frame takes contacts in order. Wheel and pinch steps of the same phase combine.
#[derive(Default)]
pub(crate) struct Steps {
    contacts: Vec<Pointer>,
    held: u16,
    hover: Option<Pointer>,
    wheel: Vec<Wheel>,
    pinch: Vec<Pinch>,
}
impl Steps {
    /// Keys and messages travel through the mount.
    pub(crate) fn add(&mut self, step: Input<'_>) {
        match step {
            Input::Pointer(p) if matches!(p.phase, Phase::Hover | Phase::Leave) => {
                self.hover = Some(p)
            }
            Input::Pointer(p) if p.contact < 16 => {
                // A busy frame can miss a move or a new press, never the end of an admitted press.
                let bit = 1 << p.contact;
                match p.phase {
                    Phase::Down if self.held & bit == 0 && self.contacts.len() < 240 => {
                        self.held |= bit
                    }
                    Phase::Move if self.held & bit != 0 && self.contacts.len() < 240 => {}
                    Phase::Up | Phase::Cancel if self.held & bit != 0 => self.held &= !bit,
                    _ => return,
                }
                self.contacts.push(p);
            }
            Input::Wheel(wheel) => add(&mut self.wheel, wheel),
            Input::Pinch(pinch) => add(&mut self.pinch, pinch),
            _ => {}
        }
    }
    pub(crate) fn take(&mut self) -> Vec<Input<'static>> {
        let hover = self.hover.take().map(Input::Pointer);
        let wheel = self.wheel.drain(..).map(Input::Wheel);
        let pinch = self.pinch.drain(..).map(Input::Pinch);
        self.contacts
            .drain(..)
            .map(Input::Pointer)
            .chain(hover)
            .chain(wheel)
            .chain(pinch)
            .collect()
    }
}

trait Step: Copy {
    fn phase(&self) -> Option<Phase>;
    /// The same step in the middle of a gesture.
    fn going_on(self) -> Self;
    /// Adds a later step of the same phase.
    fn join(&mut self, next: Self);
}
impl Step for Wheel {
    fn phase(&self) -> Option<Phase> {
        self.phase
    }
    fn going_on(mut self) -> Self {
        self.phase = Some(Phase::Move);
        self
    }
    fn join(&mut self, mut next: Self) {
        next.delta = [0, 1].map(|axis| self.delta[axis] + next.delta[axis]);
        *self = next;
    }
}
impl Step for Pinch {
    fn phase(&self) -> Option<Phase> {
        Some(self.phase)
    }
    fn going_on(mut self) -> Self {
        self.phase = Phase::Move;
        self
    }
    fn join(&mut self, mut next: Self) {
        next.scale *= self.scale;
        *self = next;
    }
}

/// Two gestures of a start, a middle and an end: a scroll with the momentum after it.
const APART: usize = 6;

/// Leaves at most [`APART`] steps, and one that has no phase.
fn add<T: Step>(steps: &mut Vec<T>, mut next: T) {
    let phased = next.phase().is_some();
    let last = |steps: &[T]| {
        steps
            .iter()
            .rposition(|step| step.phase().is_some() == phased)
    };
    if steps.len() >= APART
        && let Some(end) = last(steps)
        && next.phase() == Some(Phase::Down)
        && matches!(steps[end].phase(), Some(Phase::Up | Phase::Cancel))
    {
        // The surface has not heard the last gesture end, so this one goes on with it.
        let mut one = steps.remove(end).going_on();
        one.join(next.going_on());
        next = one;
    }
    match last(steps) {
        Some(at) if steps[at].phase() == next.phase() => steps[at].join(next),
        _ => steps.push(next),
    }
}
