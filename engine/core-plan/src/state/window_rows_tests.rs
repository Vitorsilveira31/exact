use super::*;

#[test]
fn tabbed_window_without_tab_props_preserves_sibling_reuse() {
    let mut p = contract::compile(
        r#"component App:
  state open = false
  action toggle:
    open = !open
  view:
    main navigationKey="none" navigationBack="back" position="relative":
      row role="tablist":
        button role="tab" aria-selected=true aria-controls="panel-main" press=toggle:
          text "Main"
      if open:
        text "drawer" testId="drawer"
      column:
        for i in range(20) key=i:
          text `side ${i}`
      column position="static" role="tabpanel" id="panel-main":
        column navigationKey="none":
          list virtualized=true height=96 width=120 estimated-item-height=24 testId="port":
            for i in range(40) key=i:
              view height=24 role="group":
                text `row ${i}`
"#,
    )
    .unwrap();
    // Looking up a role should read only its bytecode page.
    p.code_mut().resize(128 * 1024, 0);
    const TABLES: u128 = crate::DYNAMIC.inspection_tables::<{ u32::MAX }>();
    let input = crate::PlanInput::decode::<TABLES>(&p.encode()).unwrap();
    let p = input.plan();
    assert!(p.is_code_paged());
    let links = crate::Links {
        regions: Some(crate::TAB_REGIONS),
        columns: Some(&crate::TAB_COLUMNS),
        ..crate::DYNAMIC
    };
    let mut sessions = pair(p, links);
    assert!(!p.is_code_materialized());
    refill(&mut sessions, 0.);
    // First turn after boot's panel-opening pass seeds sibling parts; later turns reuse them.
    action(&mut sessions, 0);
    let saved = action(&mut sessions, 0);
    assert!(
        saved >= 20,
        "non-tab window should not disable sibling reuse, saved {saved}"
    );
    let saved = action(&mut sessions, 0);
    assert!(
        saved >= 20,
        "subsequent turns should keep reusing siblings, saved {saved}"
    );
}

#[test]
fn window_row_with_multiple_reactive_checks_skips_unchanged_hover_rows() {
    let p = contract::compile(
        r##"component App:
  state hovered = 0
  action next:
    hovered = (hovered + 1) % 6
  view:
    column width=300 height=264:
      text "Header" height=24
      list virtualized=true height=240 width=300 estimated-item-height=24 testId="port":
        for i in range(60) key=i:
          row height=24 background-color=(i == hovered ? "#222222" : "#111111"):
            text `item ${i}` color=(i == hovered ? "#ffffff" : "#888888")
            if i == hovered:
              text "active" testId=`act-${i}`
"##,
    )
    .unwrap();
    let mut s = boot_selected(&p, 1, Default::default(), "/", 0., crate::DYNAMIC).unwrap();
    let port = s.target("port").unwrap();
    let _ = s.report_window(port, 0.).unwrap();
    if let Some(rev) = s.take_revision() {
        s.acknowledge(rev.epoch).unwrap();
    }
    for next_idx in [1usize, 2, 3] {
        let before = s.state.as_ref().unwrap().evaluations;
        s.action(ActionsId(0), &[]).unwrap();
        if let Some(rev) = s.take_revision() {
            s.acknowledge(rev.epoch).unwrap();
        }
        let evaluated = s.state.as_ref().unwrap().evaluations - before;
        // Only the old hovered row (3 nodes) and new hovered row (4 nodes) render.
        assert!(
            evaluated <= 8,
            "unchanged mounted rows should skip re-render, evaluated {evaluated} nodes"
        );
        assert!(s.target(&format!("act-{next_idx}")).is_some());
        assert!(s.target(&format!("act-{}", next_idx - 1)).is_none());
    }
}

#[test]
fn a_binding_inside_a_window_row_condition_reads_the_inner_item() {
    let p = contract::compile(
        r#"component App:
  state selected = 1
  action select:
    selected = 2
  view:
    column:
      for group in [0] key=group:
        list virtualized=true width=120 height=96 estimated-item-height=24 testId="port":
          for i in range(40) key=i:
            view height=24:
              if i >= 0:
                text (i == selected ? "on" : "off") testId=`flag-${i}`
"#,
    )
    .unwrap();
    let mut s = crate::boot(&p, 1, Constraints::new(960 * 64, 600 * 64)).unwrap();
    s.report_window(s.target("port").unwrap(), 0.).unwrap();
    let first = s.target("flag-1").unwrap();
    let next = s.target("flag-2").unwrap();
    assert_eq!(s.reader().get(first).unwrap().text, "on");
    s.action(ActionsId(0), &[]).unwrap();
    assert_eq!(s.reader().get(first).unwrap().text, "off");
    assert_eq!(s.reader().get(next).unwrap().text, "on");
}

#[test]
fn a_window_row_can_start_reading_its_outer_item_without_changing_text() {
    let p = contract::compile(
        r#"component App:
  state show = false
  state name = "old"
  action reveal:
    show = true
  action rename:
    name = "new"
  view:
    column:
      for group, index in [name] key=index:
        list virtualized=true width=120 height=96 estimated-item-height=24 testId="port":
          for i in range(40) key=i:
            text (show ? group : "old") height=24 testId=`flag-${i}`
"#,
    )
    .unwrap();
    let mut s = crate::boot(&p, 1, Constraints::new(960 * 64, 600 * 64)).unwrap();
    let first = s.target("flag-0").unwrap();
    assert_eq!(s.reader().get(first).unwrap().text, "old");
    s.action(ActionsId(0), &[]).unwrap();
    s.action(ActionsId(1), &[]).unwrap();
    assert_eq!(s.reader().get(first).unwrap().text, "new");
}

#[test]
fn a_window_fill_can_select_a_sibling_panel() {
    let p = contract::compile_at_tier(
        r#"component App:
  view:
    column navigationKey="none" navigationBack="back" position="relative":
      row role="tablist":
        button height=24 role="tab" aria-controls="panel-a" aria-label="A"
        button height=24 role="tab" aria-controls="panel-b" aria-label="B"
      list virtualized=true listStyle="none" width=120 height=96 estimated-item-height=24 testId="port":
        for i in range(100) key=i:
          view height=24:
            Wrapper():
              text `item ${i}` aria-controls="panel-b" aria-selected=true
            Wrapper()
      column position="static" role="tabpanel" id="panel-a":
        view navigationKey="none" height=12 testId="first"
      column position="static" role="tabpanel" id="panel-b":
        view navigationKey="none" height=12 testId="second"
component Wrapper:
  slot
  view:
    view:
      children
"#,
        contract::ComponentTier::Frames,
    )
    .unwrap();
    assert_eq!(p.component_slots.len(), 1);
    let links = crate::Links {
        regions: Some(crate::TAB_REGIONS),
        columns: Some(&crate::TAB_COLUMNS),
        ..FRAMES
    };
    let s = boot_selected(&p, 1, Constraints::new(240 * 64, 480 * 64), "/", 0., links).unwrap();
    assert!(s.target("first").is_none());
    assert!(s.target("second").is_some());
    let region = s.state.as_ref().unwrap().region.as_ref().unwrap();
    let program = crate::lists::cells::authored(region.program::<{ u32::MAX }>());
    assert!(crate::tabs::window_link(program).is_some());
}
