use super::*;

#[test]
fn worker_timer_wake_survives_epoch_alignment_and_concurrent_events() {
    let plan = contract::compile(
        r#"component App:
  state ticks = 0
  state taps = 0
  state armed = false
  action arm:
    armed = true
  action tap:
    taps = taps + 1
  action tick:
    ticks = ticks + 1
  task poll when armed:
    every(100, tick)
  view:
    column:
      button press=arm:
        text "Arm"
      button press=tap:
        text "Tap"
      text `ticks:${ticks} taps:${taps}`
"#,
    )
    .unwrap()
    .encode();

    static HOST_MS: AtomicUsize = AtomicUsize::new(50_000);
    unsafe extern "C" fn host_clock_ms() -> f64 {
        HOST_MS.load(Ordering::Relaxed) as f64
    }

    unsafe {
        let session = grid_worker(&plan, 104, 17.0);
        let wake = attach_wake(session);
        let rev1 = wait_revision(session, &wake);
        assert!(exact_worker_live_clock(session, host_clock_ms));
        let id_ptr = exact_worker_shown_identity(session);
        assert!(!id_ptr.is_null());

        let buttons: Vec<_> = rev1
            .nodes
            .iter()
            .filter(|n| n.flags & exact_scene::flag::PRESSABLE != 0)
            .collect();
        assert_eq!(buttons.len(), 2);
        let arm_btn = buttons[0];
        let tap_btn = buttons[1];

        let mut queued = false;
        let arm_target = Target {
            revision: rev1.header.revision,
            node: arm_btn.node,
            generation: arm_btn.generation,
        };
        // Hold the worker inside the no-scene wake so the tap and timer
        // remain queued while main asks what to schedule next.
        let meta = (*session.cast::<WorkerSession>()).meta.clone();
        let hold = wake.count.lock().unwrap();
        let before = *hold;
        assert!(exact_worker_press(
            session,
            &arm_target,
            id_ptr,
            &mut queued
        ));
        let (guard, _) = meta
            .1
            .wait_timeout_while(meta.0.lock().unwrap(), Duration::from_secs(5), |m| {
                m.armed_deadline.is_none()
            })
            .unwrap();
        drop(guard);
        let (mut when, mut leeway) = (0.0, 0.0);
        let mut arm_ptr: *mut ArmedDeadline = ptr::null_mut();
        assert!(exact_worker_deadline(
            session,
            host_clock_ms(),
            &mut when,
            &mut leeway,
            &mut arm_ptr,
        ));
        assert!(
            !arm_ptr.is_null(),
            "no-revision arm turn must publish armed_deadline"
        );
        assert!(
            when >= 50_050.0 && when <= 50_200.0,
            "deadline must align with host clock epoch (~50_100 ms), got {when}"
        );

        // Queue a tap BEFORE firing the wake so an unrelated event runs ahead of the wake;
        // pending_signals must not be stolen by the tap event.
        let tap_target = Target {
            revision: rev1.header.revision,
            node: tap_btn.node,
            generation: tap_btn.generation,
        };
        assert!(exact_worker_press(
            session,
            &tap_target,
            id_ptr,
            &mut queued
        ));

        let wake_at = (when + 20.0).ceil();
        HOST_MS.store(wake_at as usize, Ordering::Relaxed);
        let fire = |arm| {
            let mut queued = false;
            assert!(exact_worker_wake(session, arm, wake_at, &mut queued));
            assert!(queued);
        };
        fire(arm_ptr);
        let duplicate = exact_worker_deadline(
            session,
            wake_at,
            ptr::null_mut(),
            ptr::null_mut(),
            ptr::null_mut(),
        );
        drop(hold);
        assert!(
            !duplicate,
            "an admitted timer must not be armed again behind the tap"
        );
        assert!(wake.wait_for_increment(before, Duration::from_secs(5)) > before);

        let rev = wait_revision(session, &wake);
        let texts = revision_texts(&rev);
        if texts.iter().any(|text| text == "ticks:0 taps:1") {
            // A tap committed before the clock advanced retires the old arm even
            // when the deadline stays put. Rearm on that revision as the host does.
            let mut next = ptr::null_mut();
            let mut at = 0.0;
            assert!(exact_worker_deadline(
                session,
                wake_at,
                &mut at,
                &mut leeway,
                &mut next,
            ));
            assert_eq!(at, when);
            assert!(!crate::captured::exact_armed_deadline_same(arm_ptr, next));
            fire(next);
            crate::captured::exact_armed_deadline_release(next);
        }
        crate::captured::exact_armed_deadline_release(arm_ptr);
        if !texts.iter().any(|text| text == "ticks:1 taps:1") {
            let next = wait_revision(session, &wake);
            assert!(revision_texts(&next)
                .iter()
                .any(|text| text == "ticks:1 taps:1"));
        }
        let mut err_len = 0;
        let err_ptr = exact_worker_error(session, &mut err_len);
        let err = std::str::from_utf8(slice::from_raw_parts(err_ptr, err_len)).unwrap();
        assert!(err.is_empty(), "expected no worker error, got: {err}");

        crate::captured::exact_shown_identity_release(id_ptr);
        exact_worker_free(session);
    }
}
