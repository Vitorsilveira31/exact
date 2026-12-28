//! Swipe distances from the mouse and the layout width of the element.
use super::{GestureRuntime, RegisteredProgram};
use crate::gesture::program::{GestureProgram, ReleaseRule, SingleProgram, TransferBounds};

impl GestureRuntime {
    // A mouse can cross the whole card in one event. Count the part beyond
    // slop for the winning swipe without feeding another sample to the arena.
    #[cfg(exact_mac_swipes)]
    pub(super) fn begin_mouse_swipe(
        &mut self,
        mut event: super::GestureEvent,
        engine: &mut super::Engine,
        out: &mut Vec<super::GestureProgramEvent>,
    ) -> Result<(), super::GestureError> {
        use super::GestureEventKind;
        if event.kind != GestureEventKind::Began {
            return Ok(());
        }
        let Some(RegisteredProgram::Single {
            program,
            active: Some(hold),
            ..
        }) = self
            .by_gesture
            .get(&event.gesture_id)
            .and_then(|pid| self.programs.get_mut(pid))
        else {
            return Ok(());
        };
        if program.is_swipe() {
            hold.began_input[0] -= self.arena.swipe_overflow(event.gesture_id);
            event.kind = GestureEventKind::Changed;
            self.apply_arena_event(event, engine, out)?;
        }
        Ok(())
    }

    /// Give the layout width of `node`, before a contact begins on it. A knee in percent keeps
    /// the distance of that width while a contact belongs to its recognizer.
    pub fn measure(&mut self, node: u64, width: f64) {
        for registered in self.programs.values_mut() {
            if let RegisteredProgram::Single {
                gesture_id,
                program,
                ..
            } = registered
            {
                if program.node == node && !self.arena.holds_contact(*gesture_id) {
                    program.measure(width);
                }
            }
        }
    }
}

impl SingleProgram {
    /// Take the knee of a swipe from the layout width that the element has now.
    fn measure(&mut self, width: f64) {
        let (
            Some(percent),
            ReleaseRule::CommitThreshold {
                direction,
                committed_target,
                ..
            },
            TransferBounds::RubberBand { resistance, .. },
        ) = (self.knee_percent, &self.release, self.bounds)
        else {
            return;
        };
        if !(width.is_finite() && width > 0.0) {
            return;
        }
        let swipe = GestureProgram::swipe(
            self.node,
            *direction,
            percent * width / 100.0,
            resistance,
            *committed_target,
        );
        if let GestureProgram::Single(swipe) = swipe {
            self.bounds = swipe.bounds;
            self.release = swipe.release;
            for (cue, at) in self.haptics.iter_mut().zip(swipe.haptics) {
                (cue.value, cue.hysteresis) = (at.value, at.hysteresis);
            }
        }
    }
}
