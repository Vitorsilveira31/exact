//! Interruptible deadlines for the optional presenter (LLP 1197 D1).
#[path = "../src/win32/alarm.rs"]
mod alarm;
#[cfg(feature = "fields")]
#[path = "../src/win32/input.rs"]
mod input;
use std::time::Duration;

#[cfg(feature = "fields")]
#[test]
fn seeded_field_burst_preserves_the_release_and_each_input_in_order() {
    use std::sync::mpsc::{RecvTimeoutError, TrySendError::*};
    let (field, inputs) = input::channel(2, |&(_, edit)| edit);
    let window = field.clone();
    window.try_send((0, false)).unwrap();
    for i in 1..=4096 {
        assert_eq!(field.try_send((i, true)), Ok(()), "edit {i}");
    }
    assert_eq!(field.try_send((4097, true)), Err(Full((4097, true))));
    window.try_send((4097, false)).unwrap();
    assert_eq!(window.try_send((4098, false)), Err(Full((4098, false))));

    assert_eq!(inputs.try_recv(), Ok((0, false)));
    assert_eq!(field.try_send((4098, true)), Err(Full((4098, true))));
    window.try_send((4098, false)).unwrap();
    assert_eq!(inputs.recv_timeout(Duration::ZERO), Ok((1, true)));
    field.try_send((4099, true)).unwrap();
    assert_eq!(field.try_send((4100, true)), Err(Full((4100, true))));
    for i in 2..=4096 {
        assert_eq!(inputs.try_recv(), Ok((i, true)));
    }
    assert_eq!(inputs.recv(), Ok((4097, false)));
    assert_eq!(inputs.recv(), Ok((4098, false)));
    assert_eq!(inputs.recv(), Ok((4099, true)));
    assert_eq!(
        inputs.recv_timeout(Duration::ZERO),
        Err(RecvTimeoutError::Timeout)
    );
    drop(inputs);
    for i in 0..3 {
        assert_eq!(window.try_send((i, false)), Err(Disconnected((i, false))));
    }
}

#[cfg(feature = "fields")]
#[test]
fn seeded_credits_are_local_to_each_window_and_shared_by_its_producers() {
    let (a, pending) = input::channel(1, |_| false);
    let (b, idle) = input::channel(1, |_| false);
    let senders = (0..4)
        .map(|i| {
            let tx = a.clone();
            std::thread::spawn(move || tx.try_send(i).ok().map(|_| i))
        })
        .collect::<Vec<_>>();
    let sent = senders
        .into_iter()
        .filter_map(|t| t.join().unwrap())
        .collect::<Vec<_>>();
    assert_eq!(sent.len(), 1);
    b.try_send(42).unwrap();
    assert_eq!(idle.try_recv(), Ok(42));
    drop(a);
    assert_eq!(pending.recv(), Ok(sent[0]));
    assert!(pending.recv().is_err());
}

#[test]
fn seeded_early_or_absolute_due_time() {
    for (nanos, expected) in [(0, -1), (1, -1), (100, -1), (101, -2), (8_000_001, -80_001)] {
        let due = alarm::relative(Duration::from_nanos(nanos));
        assert_eq!(due, expected);
        // An absolute wait goes into the past. Truncation can fire early.
        assert_ne!(due, due.abs());
        if nanos % 100 != 0 {
            assert_ne!(due, -(nanos as i64 / 100));
        }
    }
    assert_eq!(alarm::relative(Duration::MAX), -i64::MAX);
}

#[cfg(windows)]
#[test]
fn seeded_missing_input_or_stale_signal() {
    use std::sync::mpsc::RecvTimeoutError::{Disconnected, Timeout};
    let (tx, rx) = alarm::channel(2);
    tx.try_send(1).unwrap();
    assert_eq!(rx.recv_timeout(Duration::ZERO), Ok(1));
    assert_eq!(rx.recv_timeout(Duration::from_millis(2)), Err(Timeout));
    // Older systems may have declined a high-resolution handle.
    let precise = rx.precise();
    let (independent, idle) = alarm::channel(1);
    independent.try_send(4).unwrap();
    assert_eq!(
        independent.try_send(5),
        Err(std::sync::mpsc::TrySendError::Full(5))
    );
    assert_eq!(idle.try_recv(), Ok(4));
    assert_eq!(idle.try_recv(), Err(std::sync::mpsc::TryRecvError::Empty));
    assert!(!idle.precise());
    let other = tx.clone();
    let worker = std::thread::spawn(move || {
        std::thread::sleep(Duration::from_millis(25));
        other.try_send(2).unwrap();
        other.try_send(3).unwrap();
    });
    assert_eq!(rx.recv_timeout(Duration::from_secs(2)), Ok(2));
    assert_eq!(rx.recv().unwrap(), 3);
    worker.join().unwrap();
    assert_eq!(rx.recv_timeout(Duration::from_millis(3)), Err(Timeout));
    let closer = std::thread::spawn(move || {
        std::thread::sleep(Duration::from_millis(15));
        drop(tx);
    });
    assert_eq!(rx.recv_timeout(Duration::from_secs(2)), Err(Disconnected));
    closer.join().unwrap();
    assert_eq!(rx.precise(), precise);
}
