//! The report of a `pinch(...)` clause to the app (LLP 1215.003).
//!
//! A build without a `pinch` action gets an empty type, so no code handles its commit.

#[cfg(all(feature = "pinch", any(not(exact_core_product), exact_pinch)))]
mod report {
    use crate::gesture::GestureEventKind::{Cancelled, Ended};
    use crate::gesture::{GestureEvent, GesturePayload};

    /// The fingers of a pinch, while it lasts and at its end.
    #[derive(Debug, Clone, Copy, PartialEq)]
    pub struct PinchCommit {
        /// Distance between the fingers relative to the start (`> 0.0`). It is 1 when the pinch
        /// was taken away.
        pub scale: f64,
        /// Horizontal midpoint of the fingers, in the coordinates of the samples.
        pub x: f64,
        /// Vertical midpoint of the fingers, in the coordinates of the samples.
        pub y: f64,
        /// Whether the pinch is over (`pinchrelease`).
        pub ended: bool,
    }

    impl PinchCommit {
        pub(in crate::gesture) fn of(ev: &GestureEvent) -> Option<Self> {
            let GesturePayload::Pinch { focal, scale, .. } = ev.payload else {
                return None;
            };
            Some(Self {
                scale: if ev.kind == Cancelled { 1.0 } else { scale },
                x: focal[0],
                y: focal[1],
                ended: matches!(ev.kind, Ended | Cancelled),
            })
        }

        /// The scale and the midpoint, and whether the pinch is over.
        pub fn parts(&self) -> ([f64; 3], bool) {
            ([self.scale, self.x, self.y], self.ended)
        }
    }
}

#[cfg(not(all(feature = "pinch", any(not(exact_core_product), exact_pinch))))]
mod report {
    /// No clause reports a pinch in this build.
    #[derive(Debug, Clone, Copy, PartialEq)]
    pub enum PinchCommit {}

    impl PinchCommit {
        pub(in crate::gesture) fn of(_: &crate::gesture::GestureEvent) -> Option<Self> {
            None
        }

        /// The scale and the midpoint, and whether the pinch is over.
        pub fn parts(&self) -> ([f64; 3], bool) {
            match *self {}
        }
    }
}

pub use report::PinchCommit;

pub(super) fn report(ev: &super::GestureEvent, out: &mut Vec<super::GestureProgramEvent>) {
    if let Some(pinch) = PinchCommit::of(ev) {
        let kind = super::GestureCommitKind::Pinch(pinch);
        let node = ev.node;
        out.push(super::GestureProgramEvent::Commit(super::GestureCommit {
            node,
            kind,
        }));
    }
}
