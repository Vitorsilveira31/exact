//! What an app can read of an update that the installation refused (LLP 1172.014 E8).
use super::*;
pub(super) use exact_delivery::RefusedReason;
use exact_delivery::{Error, Refusal};

#[derive(Debug)]
pub(super) struct Failure {
    /// For the development log. It can name a path or an address.
    pub detail: String,
    /// `None` if nothing refused the update, as when the window closed.
    pub refusal: Option<Refusal>,
}

impl From<String> for Failure {
    fn from(detail: String) -> Self {
        let refusal = None;
        Self { detail, refusal }
    }
}

impl Failure {
    pub fn new(reason: RefusedReason, sequence: u64, detail: impl std::fmt::Display) -> Self {
        Self {
            detail: detail.to_string(),
            refusal: Some(Refusal { reason, sequence }),
        }
    }

    /// The refusal of a release whose sequence is known.
    pub fn of(sequence: u64) -> impl Fn(Error) -> Self {
        move |error| Self {
            refusal: Some(Refusal::new(&error, sequence)),
            detail: error.to_string(),
        }
    }

    pub fn record(&self, store: &Delivery) {
        if self.refusal.is_some() {
            keep(store, self.refusal);
        }
    }
}

/// Keeps `last` for the app, or clears it once an update is selected.
pub(super) fn keep(store: &Delivery, last: Option<Refusal>) {
    if let Err(e) = store.set_refused(last) {
        eprintln!("Cannot record the refused Linux update. {e}");
    }
}

pub(super) fn facts(session: &HostSession) -> (String, u64) {
    let last = session.store().refused().unwrap_or_else(|e| {
        eprintln!("Cannot read the refused Linux update. {e}");
        None
    });
    last.map_or_else(Default::default, |last| {
        (last.reason.as_str().into(), last.sequence)
    })
}
