use super::*;

#[cfg(exact_host_appkit)]
#[test]
fn mac_accelerating_return_covers_two_steps_past_the_last_report() {
    for (edge, direction) in [(0., 1.), (904., -1.)] {
        let mut s = dense_mac_list();
        let id = s.target("window").unwrap();
        let at = |distance: f64| edge + direction * distance;
        for distance in [328., 252., 181.] {
            settle(&mut s, id, at(distance));
        }
        let approach = mounted_rows(&s, id);
        // The clip slows into the edge, then crosses the same positions
        // in reverse. AppKit can skip every report closer than 119.
        for (distance, future) in [(119., 252.), (181., 328.), (252., 408.)] {
            settle(&mut s, id, at(distance));
            let rows = mounted_rows(&s, id);
            if distance == 119. {
                let (lo, hi) = s.window_quiet_interval(id).unwrap();
                assert!(lo <= edge && edge <= hi);
                // Keep the farthest loaded row without adding more behind it.
                if direction > 0. {
                    assert_eq!(rows.last(), approach.last());
                } else {
                    assert_eq!(rows.first(), approach.first());
                }
            }
            let start = at(future) as usize;
            for i in start / 5..(start + 96).div_ceil(5) {
                assert!(
                    rows.contains(&i),
                    "missing row {i} at {future} after {distance}"
                );
            }
            assert!(rows.len() <= 77, "grew past four viewports");
        }
        // Acceleration grows the buffer as well as advancing it. Divide
        // the growth across these two refills and reach full lead by 408.
        for (distance, limit) in [(328., 23), (408., 26)] {
            let before = mounted_rows(&s, id);
            settle(&mut s, id, at(distance));
            let rows = mounted_rows(&s, id);
            let entered = rows.iter().filter(|i| !before.contains(i)).count();
            assert!(entered <= limit, "added {entered} rows at {distance}");
        }
        let start = at(648.) as usize;
        let rows = mounted_rows(&s, id);
        for i in start / 5..(start + 96).div_ceil(5) {
            assert!(rows.contains(&i), "missing row {i} after acceleration");
        }
        settle(&mut s, id, at(418.));
        assert!(mounted_rows(&s, id).len() <= 59);
    }
}

#[cfg(exact_host_appkit)]
#[test]
fn mac_quiet_turn_preserves_loaded_rows_past_a_viewport_from_the_edge() {
    let mut s = dense_mac_list();
    let id = s.target("window").unwrap();
    settle(&mut s, id, 0.);
    for (edge, direction) in [(0., 1.), (904., -1.)] {
        let at = |distance: f64| edge + direction * distance;
        for distance in [707., 587., 467., 347., 227., 107.] {
            settle(&mut s, id, at(distance));
        }
        let before = mounted_rows(&s, id);
        let (lo, hi) = s.window_quiet_interval(id).unwrap();
        assert!(lo <= edge && edge <= hi);
        // The edge was quiet. The first full step back looks like four
        // points, and two more steps can arrive before the next reply.
        settle(&mut s, id, at(111.));
        let rows = mounted_rows(&s, id);
        for distance in [222., 333.] {
            let start = at(distance) as usize;
            for i in start / 5..(start + 96).div_ceil(5) {
                assert!(before.contains(&i), "approach missed row {i}");
                assert!(rows.contains(&i), "dropped row {i} on departure");
            }
        }
        assert!(rows.iter().all(|i| before.contains(i)), "mounted new rows");
        settle(&mut s, id, at(121.));
        assert!(mounted_rows(&s, id).len() <= 59, "release on a slow step");
    }
}

#[cfg(exact_host_appkit)]
#[test]
fn mac_second_turn_keeps_the_edge_ready_in_both_directions() {
    let mut s = dense_mac_list();
    let id = s.target("window").unwrap();
    settle(&mut s, id, 0.);
    for (edge, direction, row) in [(0., 1., "row-0"), (904., -1., "row-199")] {
        let at = |distance: f64| edge + direction * distance;
        for distance in [686., 566., 446., 326., 206., 86.] {
            settle(&mut s, id, at(distance));
        }
        let slot = s.target(row).unwrap();
        let (lo, hi) = s.window_quiet_interval(id).unwrap();
        assert!(lo <= edge && edge <= hi);
        // The clip reached the edge without a report, turned, and can
        // return again before another worker reply.
        settle(&mut s, id, at(112.));
        assert_eq!(s.target(row), Some(slot), "lost {row} on the turn");
        let (lo, hi) = s.window_quiet_interval(id).unwrap();
        assert!(lo <= edge && edge <= hi);
        let rows = mounted_rows(&s, id);
        assert_eq!(
            rows.len(),
            71,
            "keep the forward lead and only the edge behind"
        );
        settle(&mut s, id, at(124.));
        assert!(s.target(row).is_none(), "release the edge on a slow step");
        // AppKit skipped the second visit to the edge. The short
        // reported step can be followed by another full-speed step.
        let next = at(244.) as usize;
        let rows = mounted_rows(&s, id);
        for i in next / 5..(next + 96).div_ceil(5) {
            assert!(rows.contains(&i), "missing row {i} on departure");
        }

        // A shorter approach has enough space for the forward lead
        // but would need a larger window to hold the edge as well.
        for distance in [182., 86.] {
            settle(&mut s, id, at(distance));
        }
        assert!(s.target(row).is_some());
        settle(&mut s, id, at(112.));
        assert!(s.target(row).is_none(), "do not grow to keep the edge");
        assert_eq!(mounted_rows(&s, id).len(), 68);
    }
}

#[cfg(exact_host_appkit)]
#[test]
fn mac_reversal_keeps_the_loaded_return_rows_within_the_window_budget() {
    let mut s = boot(
        r#"component App
  view
    list listStyle="none" virtualized=true estimated-item-height=24 height=96 width=120 testId="window"
      for i in range(100) key=i
        view height=24 testId=`row-${i}`
"#,
    );
    let id = s.target("window").unwrap();
    let rows = |s: &Session| -> Vec<_> {
        s.list(id)
            .unwrap()
            .mounted
            .iter()
            .filter_map(|m| matches!(m.child, Child::Row(_)).then_some(m.slot.unwrap()))
            .collect()
    };
    settle(&mut s, id, 0.);
    assert_eq!(rows(&s).len(), 8, "opening the list must stay cheap");
    for (edge, direction) in [(0., 1.), (2304., -1.)] {
        settle(&mut s, id, edge + direction * 120.);
        settle(&mut s, id, edge + direction * 96.);
        let live = rows(&s);
        assert_eq!(live.len(), 12);
        for distance in [72., 48., 24., 0., 24., 48., 72., 96.] {
            let at = edge + direction * distance;
            settle(&mut s, id, at);
            assert_eq!(rows(&s), live, "row churn at {at}");
            let (lo, hi) = s.window_quiet_interval(id).unwrap();
            assert!(lo <= at && at <= hi);
        }
        settle(&mut s, id, edge + direction * 120.);
        assert_eq!(rows(&s).len(), 12);
        assert_ne!(rows(&s), live);

        // A faster approach has half a viewport more lead. Only the clipped
        // quarter can be used at 120, and never more than a viewport at 24.
        settle(&mut s, id, edge + direction * 216.);
        let approach = rows(&s);
        settle(&mut s, id, edge + direction * 120.);
        let near = rows(&s);
        assert_eq!(near.len(), 14);
        assert!(near.iter().filter(|r| approach.contains(r)).count() >= 9);
        settle(&mut s, id, edge + direction * 24.);
        let closer = rows(&s);
        assert_eq!(closer.len(), 13);
        assert!(closer.iter().all(|r| near.contains(r)));

        // A fast turn inside the quiet interval can look like a small
        // step away from the last report. Reuse the outgoing rows on
        // that first step, before the next report shows the full speed.
        settle(&mut s, id, edge + direction * 216.);
        settle(&mut s, id, edge + direction * 120.);
        let inbound = rows(&s);
        assert_eq!(inbound.len(), 14);
        let (lo, hi) = s.window_quiet_interval(id).unwrap();
        assert!(lo <= edge && edge <= hi);
        settle(&mut s, id, edge + direction * 144.);
        let outbound = rows(&s);
        assert_eq!(outbound.len(), inbound.len(), "dropped the fast buffer");
        assert_eq!(outbound.iter().filter(|r| inbound.contains(r)).count(), 12);
        settle(&mut s, id, edge + direction * 216.);
        let cruising = rows(&s);
        assert_eq!(cruising.len(), 14);
        assert_eq!(cruising.iter().filter(|r| outbound.contains(r)).count(), 11);
        settle(&mut s, id, edge + direction * 240.);
        assert_eq!(rows(&s).len(), 12, "a slow step in the middle stays small");

        // A much longer inbound fling must not carry its whole lead out.
        settle(&mut s, id, edge + direction * 288.);
        settle(&mut s, id, edge + direction * 120.);
        assert!(rows(&s).len() > 14);
        settle(&mut s, id, edge + direction * 144.);
        assert_eq!(rows(&s).len(), 14, "carry at most half an extra viewport");

        // After a compact jump, the requested lead can exceed the mounted span.
        settle(&mut s, id, edge + direction * 672.);
        settle(&mut s, id, edge + direction * 120.);
        settle(&mut s, id, edge + direction * 48.);
        assert_eq!(rows(&s).len(), 10);
        settle(&mut s, id, edge + direction * 96.);
        assert_eq!(rows(&s).len(), 13, "only the new step may grow the window");
    }
    settle(&mut s, id, 0.);
    assert!(s.window_quiet_interval(id).is_none());
    assert!(rows(&s).len() < 8, "keep distant jumps compact");
}
