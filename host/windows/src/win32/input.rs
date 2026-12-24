//! Keep input ordered while a live field gets ahead of presentation.
#[cfg(all(windows, feature = "warp"))]
use super::alarm::{channel as fifo, Receiver as Read, Sender as Write};
#[cfg(not(all(windows, feature = "warp")))]
use std::sync::mpsc::{sync_channel as fifo, Receiver as Read, SyncSender as Write};
use std::{
    sync::{
        atomic::{AtomicUsize, Ordering},
        mpsc::{RecvError, RecvTimeoutError, TryRecvError, TrySendError},
        Arc,
    },
    time::Duration,
};

const EDITS: usize = 4096;

// The ring holds pointers. Only occupied slots own a full message.
type Queued<T> = Box<(T, Slot)>;
struct Slot(Arc<AtomicUsize>);

impl Drop for Slot {
    fn drop(&mut self) {
        self.0.fetch_add(1, Ordering::Relaxed);
    }
}

pub(super) type Sender<T> = Arc<Post<T>>;
pub(super) struct Post<T> {
    tx: Write<Queued<T>>,
    ordinary: Arc<AtomicUsize>,
    edits: Arc<AtomicUsize>,
    small_edit: fn(&T) -> bool,
}
pub(super) struct Receiver<T>(Read<Queued<T>>);

pub(super) fn channel<T>(capacity: usize, small_edit: fn(&T) -> bool) -> (Sender<T>, Receiver<T>) {
    let (tx, rx) = fifo(capacity + EDITS);
    let post = Post {
        tx,
        ordinary: Arc::new(AtomicUsize::new(capacity)),
        edits: Arc::new(AtomicUsize::new(EDITS)),
        small_edit,
    };
    (Arc::new(post), Receiver(rx))
}

impl<T> Post<T> {
    pub(super) fn try_send(&self, value: T) -> Result<(), TrySendError<T>> {
        let slots = if (self.small_edit)(&value) {
            &self.edits
        } else {
            &self.ordinary
        };
        // The channel publishes the message. Only the count is shared here.
        if slots
            .try_update(Ordering::Relaxed, Ordering::Relaxed, |n| n.checked_sub(1))
            .is_err()
        {
            return Err(TrySendError::Full(value));
        }
        self.tx
            .try_send(Box::new((value, Slot(slots.clone()))))
            .map_err(|error| match error {
                TrySendError::Full(item) => TrySendError::Full(item.0),
                TrySendError::Disconnected(item) => TrySendError::Disconnected(item.0),
            })
    }
}

impl<T> Receiver<T> {
    pub(super) fn try_recv(&self) -> Result<T, TryRecvError> {
        self.0.try_recv().map(|item| item.0)
    }

    pub(super) fn recv(&self) -> Result<T, RecvError> {
        self.0.recv().map(|item| item.0)
    }

    pub(super) fn recv_timeout(&self, wait: Duration) -> Result<T, RecvTimeoutError> {
        self.0.recv_timeout(wait).map(|item| item.0)
    }
}
