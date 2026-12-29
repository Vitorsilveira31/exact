//! A data source that can ask its session to read its live queries again.
use crate::{Adapter, Nothing, SourceHost};
use exact_data_seam::{DataSource, Native};
use exact_engine_api::Reply;
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::Arc;

/// An [`Adapter`] whose source can wake its host through [`Native::waker`].
///
/// Wakes join into one until the next query starts. A wake during that query counts
/// again, because its answer may already be old. Once this drops, a wake does nothing.
pub struct Waking<D: DataSource> {
    adapter: Adapter<D>,
    native: Option<Native>,
    woken: Arc<AtomicBool>,
}

impl<D: DataSource> Waking<D> {
    /// `wake` runs on the thread that wakes the source, so it must only post.
    pub fn new(data: D, wake: impl Fn() + Send + Sync + 'static) -> Self {
        let native = data.native();
        let woken = Arc::new(AtomicBool::new(false));
        if let Some(native) = &native {
            let woken = woken.clone();
            native.on_changed(Some(Arc::new(move |_| {
                if !woken.swap(true, Ordering::AcqRel) {
                    wake();
                }
            })));
        }
        Self {
            adapter: Adapter(data),
            native,
            woken,
        }
    }

    /// As [`Adapter::answer`].
    pub fn answer(&mut self, source: &str, args: &[u8]) -> Reply {
        self.answer_with(source, args, &mut Nothing)
    }

    /// As [`Adapter::answer_with`].
    pub fn answer_with(&mut self, source: &str, args: &[u8], host: &mut dyn SourceHost) -> Reply {
        self.woken.store(false, Ordering::Release);
        self.adapter.answer_with(source, args, host)
    }
}

impl<D: DataSource> Drop for Waking<D> {
    fn drop(&mut self) {
        if let Some(native) = &self.native {
            native.on_changed(None);
        }
    }
}
