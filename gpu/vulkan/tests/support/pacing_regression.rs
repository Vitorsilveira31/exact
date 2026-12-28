use super::*;

#[test]
fn a_regressing_native_target_during_rate_cap_counts_without_rebasing() {
    check_regression(false, false, |_| {});
}

#[test]
fn an_unusable_callback_does_not_hide_a_capped_timeline_regression() {
    check_regression(true, false, |_| {});
}

#[test]
#[should_panic(expected = "regression must count as an untaken callback")]
fn seeded_native_target_rebases_after_a_capped_callback() {
    check_regression(true, false, |sink| {
        sink.0.lock().unwrap().timeline.greatest = None;
    });
}

#[test]
fn restarting_updates_on_the_same_display_does_not_hide_a_regression() {
    check_regression(false, true, |_| {});
}

#[test]
#[should_panic(expected = "regression must count as an untaken callback")]
fn seeded_restart_forgets_the_greatest_target() {
    check_regression(false, true, |sink| {
        sink.0.lock().unwrap().timeline.greatest = None;
    });
}

/// Two displays, each callback half a millisecond after its frame started. The frame thread
/// gets every update, before its target. The first has the period of a 60 Hz display and
/// the others the display's own, also after a restart.
fn check_frame_times(offer: impl Fn(&UpdateSink, UpdateRequest, u64, i64)) {
    for interval in [16_666_667, 8_333_333] {
        let (mut executor, source, wake) = setup();
        executor.updates(true).unwrap();
        let sink = source.sink();
        for index in 0..5 {
            if index == 4 {
                executor.updates(false).unwrap();
                executor.updates(true).unwrap();
            }
            let started = SECOND + index * interval;
            let at = started + 500_000;
            source.at(at);
            offer(&sink, sink.requested().unwrap(), at, started as i64);
            let measured = if index == 0 { 16_666_667 } else { interval };
            let got = executor.wait(&wake, None, 0).unwrap();
            assert!(
                matches!(got, Wait::Update { target, period, .. }
                    if target == started + 16_666_667 && period == measured),
                "frame {index} of a display of {interval} ns: {got:?}"
            );
        }
        // A callback later than its own target is no update.
        let started = SECOND + 5 * interval;
        source.at(started + 16_666_667);
        offer(
            &sink,
            sink.requested().unwrap(),
            started + 16_666_667,
            started as i64,
        );
        assert!(matches!(executor.wait(&wake, None, 0).unwrap(), Wait::Rest));
    }
}

#[test]
fn a_frame_time_alone_paces_a_display_below_api_33() {
    check_frame_times(UpdateSink::frame_time);
}

#[test]
#[should_panic(expected = "frame 0 of a display of 16666667 ns: Rest")]
fn seeded_a_frame_time_taken_as_the_target_has_already_passed() {
    check_frame_times(|sink, request, at, started| {
        sink.timeline(request, at, (1, 0), |_| started, |_| started);
    });
}

#[test]
#[should_panic(expected = "period: 0")]
fn seeded_the_first_frame_time_has_no_period() {
    check_frame_times(|sink, request, at, started| {
        let target = started + 16_666_667;
        sink.timeline(request, at, (1, 0), |_| target, |_| target);
    });
}

fn check_regression(gap: bool, restart: bool, before_regression: impl FnOnce(&UpdateSink)) {
    let (mut executor, source, wake) = setup();
    executor.set_rate_cap(NonZeroU32::new(50).unwrap());
    executor.updates(true).unwrap();
    let sink = source.sink();
    let offer = |at, target: i64| {
        source.at(at);
        sink.timeline(
            sink.requested().unwrap(),
            at,
            (1, 0),
            |_| at as i64 + 1,
            |_| target * 1_000_000,
        );
    };
    offer(1, 100);
    assert!(matches!(
        executor.wait(&wake, None, 0).unwrap(),
        Wait::Update {
            target: 100_000_000,
            ..
        }
    ));
    offer(2, 110);
    let (untaken, pending) = {
        let state = sink.0.lock().unwrap();
        (state.untaken, state.pending)
    };
    assert_eq!(untaken, 0);
    assert!(pending.is_none());
    if gap {
        sink.timeline(sink.requested().unwrap(), 3, (0, 0), |_| 0, |_| 0);
        assert_eq!(sink.0.lock().unwrap().untaken, 1);
    }
    if restart {
        executor.updates(false).unwrap();
        executor.updates(true).unwrap();
        assert_eq!(source.0.borrow().ends, 1);
        let state = sink.0.lock().unwrap();
        assert_eq!((state.untaken, state.timeline.previous), (0, None));
    }
    before_regression(&sink);
    offer(4, 105);
    let (untaken, previous, pending) = {
        let state = sink.0.lock().unwrap();
        (state.untaken, state.timeline.previous, state.pending)
    };
    assert_eq!(
        untaken,
        1 + u8::from(gap),
        "regression must count as an untaken callback"
    );
    assert_eq!(previous, (!gap && !restart).then_some(110_000_000));
    assert!(pending.is_none());
    offer(5, 120);
    assert!(matches!(
        executor.wait(&wake, None, 0).unwrap(),
        Wait::Update {
            target: 120_000_000,
            period: 10_000_000,
            ..
        }
    ));
}
