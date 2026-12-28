//! Several windows in one session: each edit visits only its own port.
use super::*;

/// One local write or one changed cell subscribed to by the last port reaches exactly
/// that port, including the publication and acknowledgement of the edit.
#[test]
fn a_window_edit_visits_only_its_port() {
    for ports in [2, 16] {
        let p = contract::compile(&format!(r#"component App
  state label = "old"
  action change
    label = "new"
  view
    column position="relative"
      button press=change aria-label="Change" testId="change" height=12
      column position="relative"
        for group in range({ports}) key=group
          list listStyle="none" virtualized=true estimated-item-height=24 height=96 width=120 testId=`port-${{group}}`
            for i in range(32) key=i
              column height=24
                Row(group=group, i=i)
                if group == {ports} - 1
                  text label testId=`label-${{i}}` height=12
component Row
  props
    group: number
    i: number
  state count = 0
  action increment
    count = count + 1
  view
    column height=24
      button press=increment aria-label="Increment" testId=`add-${{group}}-${{i}}` height=12
        text `${{count}}` testId=`count-${{group}}-${{i}}` height=12
"#)).unwrap();
        for seed in [false, true] {
            let mut s = crate::boot(&p, 1, Constraints::new(120 * 64, 250 * 64)).unwrap();
            drain(&mut s);
            for group in 0..ports {
                let port = s.target(&format!("port-{group}")).unwrap();
                assert!(s.window_position(port).is_some());
            }
            let region = s.state.as_mut().unwrap().region.as_mut().unwrap();
            let windows = &mut region
                .program
                .downcast_mut::<forest::Payload>()
                .unwrap()
                .windows;
            windows.scan_ports = seed;
            let name = format!("add-{}-0", ports - 1);
            for (press, shown, value) in [
                (name.as_str(), format!("count-{}-0", ports - 1), "1"),
                ("change", "label-0".into(), "new"),
            ] {
                let node = s.target(press).unwrap();
                let before = s.core().table_work().read();
                let start = std::time::Instant::now();
                s.dispatch(node, EventKind::Press, None).unwrap();
                drain(&mut s);
                let after = s.core().table_work().read();
                let visits = after.ports_visited - before.ports_visited;
                eprintln!(
                    "{ports} ports seed={seed} {press}: {visits} port visits in {:?}",
                    start.elapsed()
                );
                if cfg!(debug_assertions) {
                    assert_eq!(visits, if seed { ports + 1 } else { 1 });
                }
                assert_eq!(
                    s.reader().get(s.target(&shown).unwrap()).unwrap().text,
                    value
                );
            }
        }
    }
}

#[test]
fn a_window_below_two_keyed_rows_keeps_its_port() {
    let p = contract::compile(
        r#"component App
  view
    column position="relative"
      for group in [1] key=group
        column position="relative"
          for section in [2] key=section
            list listStyle="none" virtualized=true estimated-item-height=24 height=96 width=120 testId="port"
              for i in range(100) key=i
                view height=24 testId=`item-${group}-${section}-${i}`
"#,
    )
    .unwrap();
    let mut s = crate::boot(&p, 1, Constraints::new(120 * 64, 250 * 64)).unwrap();
    let port = s.target("port").unwrap();
    assert_eq!(s.window_position(port), Some((0., 2304.)));
    assert!(s.target("item-1-2-0").is_some());
    assert!(s.target("item-1-2-99").is_none());
    settle(&mut s, port, 2304.);
    assert!(s.target("item-1-2-99").is_some());
    assert!(s.target("item-1-2-0").is_none());
}

#[test]
fn kept_windows_and_eager_regions_refuse_in_authored_order() {
    let window = r#"          list listStyle="none" virtualized=true estimated-item-height=24 height=96 width=120 testId="port"
            for i in range(32) key=(i / divisor)
              view height=24
"#;
    let eager = r#"          column testId="eager"
            for i in [3, 5] key=(i / divisor)
              view height=24
"#;
    for (first, second, name) in [(window, eager, "port"), (eager, window, "eager")] {
        let p = contract::compile(&format!(
            r#"component App
  state divisor = 1
  action zero
    divisor = 0
  view
    column position="relative"
      for group in [1] key=group
        column position="relative"
{first}{second}"#
        ))
        .unwrap();
        let wanted = p
            .regions
            .iter()
            .position(|r| {
                let Some(parent) = r.parent else { return false };
                if name == "port" {
                    crate::lists::enabled(&p, parent)
                } else {
                    p.node(parent).bindings.iter().any(|id| {
                        let b = p.binding(id);
                        b.id == exact_schema::PropId::TestId as u16
                            && crate::literal_value(&p, &b) == Some(Value::str(name))
                    })
                }
            })
            .unwrap() as u32;
        let mut s = crate::boot(&p, 1, Constraints::new(120 * 64, 250 * 64)).unwrap();
        drain(&mut s);
        let epoch = s.reader().epoch();
        let refused = s.action(ActionsId(0), &[]).unwrap_err();
        assert!(
            matches!(refused, ActionError::Trap(Trap::Reader {
            site: ReadSite::Region(region), ref cause,
        }) if region == wanted && matches!(**cause, Trap::NonFiniteKey { .. })),
            "{name}: {refused:?}"
        );
        assert_eq!(s.reader().epoch(), epoch);
        assert!(s.take_revision().is_none());
    }
}

#[test]
fn opening_a_window_charges_its_mounted_occurrences() {
    let p = contract::compile(
        r#"component App
  state shown = false
  state name = ""
  action show(id: string)
    shown = true
    name = id
  action rename(id: string)
    name = id
  view
    column
      if shown
        list listStyle="none" virtualized=true estimated-item-height=24 height=96 width=120 testId="port"
          for i in range(100) key=i
            view height=24 testId=name
"#,
    )
    .unwrap();
    let mut s = crate::boot(&p, 1, Constraints::new(120 * 64, 250 * 64)).unwrap();
    drain(&mut s);
    let epoch = s.reader().epoch();
    let refused = s
        .action(ActionsId(0), &[Value::str(&"x".repeat(5 * 1024 * 1024))])
        .unwrap_err();
    assert!(
        matches!(refused, ActionError::Trap(Trap::Reader { ref cause, .. })
        if matches!(**cause, Trap::ValueTooLarge { .. })),
        "{refused:?}"
    );
    assert!(s.target("port").is_none());
    assert_eq!(s.reader().epoch(), epoch);
    assert!(s.take_revision().is_none());
    s.action(ActionsId(0), &[Value::str("small")]).unwrap();
    let port = s.target("port").unwrap();
    let position = s.window_position(port).unwrap();
    let three_mib = Value::str(&"y".repeat(3 * 1024 * 1024));
    s.action(ActionsId(1), &[three_mib]).unwrap();
    drain(&mut s);
    let epoch = s.reader().epoch();
    assert!(s
        .action(ActionsId(1), &[Value::str(&"x".repeat(5 * 1024 * 1024))])
        .is_err());
    assert_eq!(s.reader().epoch(), epoch);
    assert_eq!(s.window_position(port), Some(position));
    assert!(s.take_revision().is_none());
}

#[test]
fn a_retained_window_edit_charges_both_windows_to_the_same_region() {
    let p = contract::compile(
        r#"component App
  state shown = true
  state name = "small"
  action rename(id: string)
    name = id
  view
    column
      if shown
        list listStyle="none" virtualized=true estimated-item-height=24 height=96 width=120 testId="first"
          for i in range(100) key=i
            view height=24 testId=`first-${i}-${name}`
        list listStyle="none" virtualized=true estimated-item-height=24 height=96 width=120 testId="second"
          for i in range(100) key=i
            view height=24 testId=`second-${i}-${name}`
"#,
    )
    .unwrap();
    let mut s = crate::boot(&p, 1, Constraints::new(120 * 64, 250 * 64)).unwrap();
    drain(&mut s);
    let epoch = s.reader().epoch();
    let before = ["first", "second"].map(|name| {
        let port = s.target(name).unwrap();
        let row = s.target(&format!("{name}-15-small")).unwrap();
        (port, row, s.window_position(port).unwrap())
    });
    let refused = s
        .action(ActionsId(0), &[Value::str(&"x".repeat(3 * 1024 * 1024))])
        .unwrap_err();
    assert!(
        matches!(refused, ActionError::Trap(ref trap)
        if matches!(trap, Trap::ValueTooLarge { .. })
            || matches!(trap, Trap::Reader { cause, .. } if matches!(**cause, Trap::ValueTooLarge { .. }))),
        "{refused:?}"
    );
    assert_eq!(
        s.action_with(ActionsId(0), &[Value::str("aborted")], |_, _| Err(
            CoreFault::BudgetExceeded
        )),
        Err(ActionError::Core(CoreVerdict::Refused(
            exact_core::RefusalCause::Fault(CoreFault::BudgetExceeded)
        )))
    );
    assert_eq!(s.reader().epoch(), epoch);
    assert!(s.take_revision().is_none());
    let name = p
        .slots
        .iter()
        .position(|slot| p.str(slot.name) == "name")
        .unwrap();
    assert_eq!(
        s.slot(exact_plan::SlotsId(name as u32)),
        Some(&Value::str("small"))
    );
    for (name, (port, row, position)) in ["first", "second"].into_iter().zip(before) {
        assert_eq!(s.target(name), Some(port));
        assert_eq!(s.target(&format!("{name}-15-small")), Some(row));
        assert_eq!(s.window_position(port), Some(position));
    }
    s.action(ActionsId(0), &[Value::str("next")]).unwrap();
    assert!(s.target("first-15-next").is_some());
    assert!(s.target("second-15-next").is_some());
}

#[test]
fn kept_windows_refuse_in_the_current_group_order() {
    let p = contract::compile(
        r#"component App:
  state groups = [2, 1]
  state broken = false
  action reverse:
    groups = [1, 2]
  action fail:
    broken = true
  view:
    column position="relative":
      for group in groups key=group:
        column position="relative":
          list listStyle="none" virtualized=true estimated-item-height=24 height=96 width=120 testId=`a-${group}`:
            for i in range(32) key=(i / ((broken && group == 2) ? 0 : 1)):
              view height=24
          list listStyle="none" virtualized=true estimated-item-height=24 height=96 width=120 testId=`b-${group}`:
            for i in range(32) key=(i / ((broken && group == 1) ? 0 : 1)):
              view height=24
"#,
    )
    .unwrap();
    let lists: Vec<_> = p
        .regions
        .iter()
        .enumerate()
        .filter_map(|(i, r)| {
            r.parent
                .filter(|&parent| crate::lists::enabled(&p, parent))
                .map(|_| i as u32)
        })
        .collect();
    assert_eq!(lists.len(), 2);
    let mut s = crate::boot(&p, 1, Constraints::new(120 * 64, 250 * 64)).unwrap();
    drain(&mut s);
    for (reverse, expected) in [(false, lists[0]), (true, lists[1])] {
        if reverse {
            s.action(ActionsId(0), &[]).unwrap();
            drain(&mut s);
        }
        let epoch = s.reader().epoch();
        let refused = s.action(ActionsId(1), &[]).unwrap_err();
        assert!(
            matches!(refused, ActionError::Trap(Trap::Reader {
            site: ReadSite::Region(region), ref cause
        }) if region == expected && matches!(**cause, Trap::NonFiniteKey { .. })),
            "{refused:?}"
        );
        assert_eq!(s.reader().epoch(), epoch);
        assert!(s.take_revision().is_none());
    }
}

/// A single reveal adds one subscriber to a cell already read by the other ports.
/// Opening one more port installs one slot and one path even when every old port stays.
#[test]
fn subscriber_and_registry_changes_touch_only_changed_ports() {
    for ports in [2, 16] {
        let p = contract::compile(&format!(
            r#"component App
  state label = "old"
  state opened = false
  action open
    opened = true
  action rename
    label = "new"
  view
    column position="relative"
      column position="relative"
        for group in range({total}) key=group
          column position="relative"
            if group < {ports} || opened
              list listStyle="none" virtualized=true estimated-item-height=24 height=96 width=120 testId=`port-${{group}}`
                for i in range(32) key=i
                  Row(group=group, i=i, label=label)

component Row
  props
    group: number
    i: number
    label: string
  state revealed = false
  action reveal
    revealed = true
  view
    column height=24
      button press=reveal aria-label="Reveal" testId=`reveal-${{group}}-${{i}}` height=12
      if group != {last} || revealed
        text label testId=`label-${{group}}-${{i}}` height=12
"#,
            total = ports + 1,
            last = ports - 1
        ))
        .unwrap();
        for seed in [false, true] {
            sample_port_edits(&p, ports, seed);
        }
    }
}

fn sample_port_edits(p: &Plan, ports: usize, seed: bool) {
    let mut s = crate::boot(p, 1, Constraints::new(120 * 64, 250 * 64)).unwrap();
    drain(&mut s);
    s.state
        .as_mut()
        .unwrap()
        .region
        .as_mut()
        .unwrap()
        .program
        .downcast_mut::<forest::Payload>()
        .unwrap()
        .windows
        .copy_port_indexes = seed;
    let id = s.target(&format!("reveal-{}-0", ports - 1)).unwrap();
    let shown = format!("label-{}-0", ports - 1);
    assert!(s.target(&shown).is_none());
    let target = |s: &Session, group| s.target(&format!("port-{group}"));
    let held: Vec<_> = (0..ports).map(|i| target(&s, i).unwrap()).collect();
    let label_cell = p
        .slots
        .iter()
        .position(|slot| slot.owner.is_none() && p.str(slot.name) == "label")
        .unwrap();
    let key = forest::slot_key(held[0]);
    let entries = |s: &Session| s.windows().unwrap().index_entries(held[0], label_cell);
    let (before_entries, prior) = entries(&s);
    assert!(target(&s, ports).is_none());
    let before = s.core().table_work().read();
    let timer = std::time::Instant::now();
    s.dispatch(id, EventKind::Press, None).unwrap();
    drain(&mut s);
    let after = s.core().table_work().read();
    let added = after.port_subscriber_entries - before.port_subscriber_entries;
    let (after_entries, readers) = entries(&s);
    assert_eq!(before_entries, after_entries);
    assert_eq!(prior.shares_leaf(&readers, key), !seed);
    eprintln!(
        "{ports} ports seed={seed}: {added} subscriber entries in {:?}",
        timer.elapsed()
    );
    if cfg!(debug_assertions) {
        assert_eq!(added == 1, !seed);
        assert_eq!(added, if seed { ports as u64 } else { 1 });
        assert_eq!(after.port_registry_entries, before.port_registry_entries);
    }
    let label = |s: &Session| s.reader().get(s.target(&shown).unwrap()).unwrap().text;
    assert_eq!(label(&s), "old");
    s.action(ActionsId(1), &[]).unwrap();
    assert_eq!(label(&s), "new");
    drain(&mut s);

    let before = s.core().table_work().read();
    let (before_entries, prior) = entries(&s);
    let timer = std::time::Instant::now();
    s.action(ActionsId(0), &[]).unwrap();
    drain(&mut s);
    let after = s.core().table_work().read();
    let touched = after.port_registry_entries - before.port_registry_entries;
    let (after_entries, readers) = entries(&s);
    assert_eq!(prior.shares_leaf(&readers, key), !seed);
    for (before, after) in before_entries.into_iter().zip(after_entries) {
        assert_eq!(before == after, !seed);
    }
    eprintln!(
        "{ports} ports seed={seed}: {touched} registry entries in {:?}",
        timer.elapsed()
    );
    if cfg!(debug_assertions) {
        assert_eq!(touched == 2, !seed);
        assert_eq!(touched, if seed { 2 * (ports as u64 + 1) } else { 2 });
    }
    let port = target(&s, ports).unwrap();
    assert_eq!(s.window_position(port), Some((0., 672.)));
    for (i, id) in held.into_iter().enumerate() {
        assert_eq!(target(&s, i), Some(id));
        assert_eq!(s.window_position(id), Some((0., 672.)));
    }
}
