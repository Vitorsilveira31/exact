//! A test's wait for what another thread sends.
use std::{
    future::Future,
    pin::pin,
    sync::Arc,
    task::{Context, Poll, Wake, Waker},
    thread::{self, Thread},
    time::{Duration, Instant},
};

struct Parked(Thread);

impl Wake for Parked {
    fn wake(self: Arc<Self>) {
        self.0.unpark();
    }
}

/// The value of `future`, or nothing after eight seconds.
///
/// A `glib::MainContext` made for one wait is no substitute: GLib before 2.86 lets the sender's
/// wake write to the context after this thread has freed it.
pub fn wait<T>(future: impl Future<Output = T>) -> Option<T> {
    let end = Instant::now() + Duration::from_secs(8);
    let waker = Waker::from(Arc::new(Parked(thread::current())));
    let mut future = pin!(future);
    loop {
        if let Poll::Ready(value) = future.as_mut().poll(&mut Context::from_waker(&waker)) {
            return Some(value);
        }
        let left = end.saturating_duration_since(Instant::now());
        if left.is_zero() {
            return None;
        }
        thread::park_timeout(left);
    }
}

#[test]
fn seeded_a_sender_may_still_wake_a_wait_that_has_ended() {
    use futures_util::StreamExt;
    let (send, mut values) = futures_channel::mpsc::unbounded();
    let (next, turns) = std::sync::mpsc::channel();
    let sender = thread::spawn(move || {
        for turn in turns {
            send.unbounded_send(turn).unwrap();
        }
    });
    for turn in 0..20_000 {
        next.send(turn).unwrap();
        assert_eq!(wait(values.next()), Some(Some(turn)));
    }
    drop(next);
    sender.join().unwrap();
}
