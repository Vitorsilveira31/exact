use super::*;
use exact_android_shell::Input;
use exact_game_host::WallTime;
use Phase::{Cancel, Down, Move, Up};

fn focused() -> AndroidInputAdapter {
    let mut adapter = AndroidInputAdapter::new(2.0);
    adapter.set_resumed(true, HostTime(1), WallTime(1));
    adapter.set_window_focused(true, HostTime(2), WallTime(2));
    adapter.drain();
    adapter
}

/// A sample at `x` points. The gesture's first down is the one of pointer 0.
fn send(adapter: &mut AndroidInputAdapter, id: i32, phase: Phase, at_ns: u64, x: f32) {
    adapter.on_shell_input(Input::Pointer(PointerSample {
        id,
        phase,
        at_ns,
        x_px: x * 2.0,
        y_px: 0.0,
        density: 2.0,
        primary: id == 0 && phase == Down,
    }));
}

/// Each contact as its slot's index, its phase and its x in points.
fn drained(adapter: &mut AndroidInputAdapter) -> Vec<(usize, PointerPhase, f32)> {
    let contact = |event| match event {
        AndroidEvent::Contact {
            slot,
            phase,
            points,
            ..
        } => (slot.index(), phase, points[0]),
        other => panic!("{other:?}"),
    };
    adapter.drain().into_iter().map(contact).collect()
}

#[test]
fn a_finger_keeps_its_slot_and_a_later_finger_takes_a_free_one() {
    use PointerPhase as P;
    let mut a = focused();
    for id in 0..5 {
        send(&mut a, id, Down, 10, id as f32);
    }
    send(&mut a, 1, Up, 20, 1.5);
    send(&mut a, 4, Move, 21, 40.0);
    // The platform gives the lifted finger's number to the next one.
    send(&mut a, 1, Down, 22, 7.0);
    send(&mut a, 7, Down, 23, 8.0);
    send(&mut a, 7, Up, 24, f32::NAN);
    let downs = (0..5).map(|n| (n, P::Down, n as f32));
    let rest = [
        (1, P::Up, 1.5),
        (4, P::Move, 40.0),
        (1, P::Down, 7.0),
        (5, P::Down, 8.0),
        (5, P::Up, 8.0),
    ];
    assert_eq!(drained(&mut a), downs.chain(rest).collect::<Vec<_>>());
    assert_eq!(a.active_holds(), 5);

    // A system gesture takes every finger, each where it was.
    a.on_shell_input(Input::Cancel { at_ns: 30 });
    let ended = [(0, 0.0), (1, 7.0), (2, 2.0), (3, 3.0), (4, 40.0)];
    assert_eq!(drained(&mut a), ended.map(|(n, x)| (n, P::Cancel, x)));
    assert_eq!(a.active_holds(), 0);
}

#[test]
fn a_new_gesture_releases_the_fingers_whose_ends_were_lost() {
    use PointerPhase as P;
    let mut a = focused();
    send(&mut a, 0, Down, 10, 1.0);
    send(&mut a, 1, Down, 11, 2.0);
    a.drain();
    send(&mut a, 0, Down, 20, 3.0);
    assert_eq!(
        drained(&mut a),
        [(0, P::Cancel, 1.0), (1, P::Cancel, 2.0), (0, P::Down, 3.0)]
    );
    a.set_window_focused(false, HostTime(30), WallTime(30));
    assert_eq!(a.active_holds(), 0);
}

/// Fingers that all swing out and back between drains leave two moves each: the
/// farthest, which tells a drag from a tap, and the latest.
#[test]
fn each_finger_keeps_its_own_farthest_and_latest_move() {
    use PointerPhase as P;
    let mut a = focused();
    for id in 0..5 {
        send(&mut a, id, Down, 10, 0.0);
    }
    a.drain();
    for (step, x) in (0..64).map(|step| (step, if step == 40 { 30.0 } else { 1.0 })) {
        for id in 0..5 {
            send(&mut a, id, Move, 11 + step, x + id as f32);
        }
    }
    let moves = drained(&mut a);
    assert_eq!(moves.len(), 10);
    for n in 0..5 {
        let own: Vec<_> = moves.iter().filter(|m| m.0 == n).copied().collect();
        let x = n as f32;
        assert_eq!(own, [(n, P::Move, 30.0 + x), (n, P::Move, 1.0 + x)]);
    }
}

#[test]
fn a_finger_beyond_the_slots_is_counted_and_every_held_one_can_end() {
    let mut a = focused();
    let slots = ContactSlot::ALL.len();
    for id in 0..=slots as i32 {
        send(&mut a, id, Down, 10, 0.0);
    }
    assert_eq!(a.dropped_downs, 1);
    for id in (0..=slots as i32).rev() {
        send(&mut a, id, Cancel, 11, 0.0);
    }
    assert_eq!(drained(&mut a).len(), 2 * slots);
}

#[test]
fn a_cancelled_finger_ends_at_the_cancels_own_sample_when_that_is_valid() {
    use PointerPhase as P;
    let mut a = focused();
    send(&mut a, 0, Down, 10, 1.0);
    send(&mut a, 1, Down, 11, 2.0);
    a.drain();
    send(&mut a, 0, Cancel, 20, 9.0);
    send(&mut a, 1, Cancel, 20, f32::NAN);
    assert_eq!(drained(&mut a), [(0, P::Cancel, 9.0), (1, P::Cancel, 2.0)]);
}
