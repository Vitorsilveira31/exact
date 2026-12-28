//! The sender's half for a reply that goes to an app file.
use std::path::Path;
use std::sync::Arc;

#[derive(Clone)]
pub(crate) struct Download {
    /// Where the app keeps `app:/data/`.
    pub folder: Arc<Path>,
    /// As the sender's own, for a transfer that may last while bytes move.
    pub start: super::Start,
}

#[cfg(all(test, target_os = "macos"))]
#[path = "download_tests.rs"]
pub(super) mod tests;
