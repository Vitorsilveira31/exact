//! The last refused update, for an app that reads it (LLP 1172.014 E8).

use crate::{State, Updates};
use exact_delivery::{ActiveRelease, Refusal, RefusedReason, ReleaseId, Result};

impl State {
    pub(crate) fn refused(&mut self, last: Option<Refusal>) {
        // A full disk is itself a refusal, which the app can still read in this launch.
        let kept = self.session.store().set_refused(last);
        self.unsaved = last.filter(|_| kept.is_err());
    }

    /// Records what a step of taking `id` came to. Activating the release that `before` names
    /// selects nothing new, so an earlier refusal stays.
    pub(crate) fn settled(
        &mut self,
        id: ReleaseId,
        step: &Result<()>,
        before: Option<ActiveRelease>,
    ) {
        match (step, before) {
            (Err(error), _) => self.refused(Some(Refusal::new(error, id.sequence))),
            (Ok(()), Some(before)) if before != ActiveRelease::Staged(id) => self.refused(None),
            _ => {}
        }
    }
}

impl Updates {
    /// The last refusal as `<reason> <sequence>`, with an empty reason and 0 if there is none.
    pub fn refused(&self) -> String {
        let state = self.state();
        let kept = || state.session.store().refused().ok().flatten();
        let last = state.unsaved.or_else(kept);
        last.map_or(" 0".to_owned(), |last| {
            format!("{} {}", last.reason.as_str(), last.sequence)
        })
    }

    /// Records a failure of the host itself: a request, a body that is too long or a file.
    pub fn report(&self, reason: RefusedReason) {
        let mut state = self.state();
        let (reason, sequence) = match (state.staged, reason) {
            (Some(id), _) => (reason, id.sequence),
            // Metadata that is too long has no signature to check.
            (None, RefusedReason::Content) => (RefusedReason::Signature, 0),
            (None, _) => (reason, 0),
        };
        state.refused(Some(Refusal { reason, sequence }));
    }
}
