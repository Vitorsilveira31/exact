//! Compare each turn to the same session with reuse disabled before the turn.
//! Both sessions acknowledge each delta so a later turn can recycle slots.
use super::*;

const FRAMES: crate::Links = crate::Links {
    property_mask: crate::DYNAMIC.property_mask | crate::COMPONENTS,
    ..crate::DYNAMIC
};

fn pair(p: &Plan, links: crate::Links) -> [Session; 2] {
    let mut sessions =
        core::array::from_fn(|_| boot_selected(p, 1, Default::default(), "/", 0., links).unwrap());
    compare(&mut sessions);
    sessions
}

fn compare([fast, full]: &mut [Session; 2]) {
    compare_scene([fast, full]);
    // Invalidate the reads and bypass the sole keyed subject's row patch.
    let state = full.state.as_mut().unwrap();
    state.region.as_mut().unwrap().reads.invalidate();
    state.force_whole = true;
}

pub(super) fn compare_scene([fast, full]: [&mut Session; 2]) {
    let (a, b) = (fast.reader(), full.reader());
    assert_eq!(a.len(), b.len());
    assert_eq!(a.epoch(), b.epoch());
    assert_eq!(
        fast.windows().map(Windows::charges),
        full.windows().map(Windows::charges)
    );
    assert_eq!(fast.virtualized_list_slots(), full.virtualized_list_slots());
    for id in fast.virtualized_list_slots() {
        assert_eq!(fast.window_position(id), full.window_position(id));
        assert_eq!(fast.list_rows(id), full.list_rows(id));
        assert_eq!(fast.list_shift(id), full.list_shift(id));
        assert_eq!(
            fast.window_quiet_interval(id),
            full.window_quiet_interval(id)
        );
    }
    for i in 0..a.len() {
        let node = a.node_at(i).unwrap();
        assert_eq!(Some(&node), b.node_at(i).as_ref());
        assert_eq!(a.extended(node.id), b.extended(node.id));
        let (x, y) = (a.child_order(node.id), b.child_order(node.id));
        assert_eq!(x.len(), y.len());
        for j in 0..x.len() {
            assert_eq!(x.get(j), y.get(j));
        }
    }
    assert_eq!(fast.journal(), full.journal());
    #[cfg(debug_assertions)]
    {
        let [(kept, most), (whole, exact)] = [&*fast, &*full].map(retained);
        assert_eq!(kept, whole);
        // A refreshed list charges the root the most bytes that its text could take.
        let estimates = crate::lists::refreshes_rows(&fast.plan);
        assert!(
            most == exact || estimates && most > exact,
            "{most:?} {exact:?}"
        );
    }
    let take = |s: &mut Session| {
        s.take_revision().map(|r| {
            s.acknowledge(r.epoch).unwrap();
            (r.base, r.epoch, r.delta.encode().unwrap())
        })
    };
    assert_eq!(take(fast), take(full));
}

/// What a session retains, and apart from it the bytes that its root's sites charge.
#[cfg(debug_assertions)]
fn retained(s: &Session) -> (String, Option<usize>) {
    let text = s.retained();
    let Some((before, root)) = text.split_once("root ") else {
        return (text, None);
    };
    let (bytes, after) = root.split_once(' ').expect("the root's bytes");
    (format!("{before}{after}"), bytes.parse().ok())
}

/// The control visits every node. Check the difference as well as the encoded
/// delta so a full render on both sides cannot pass as reuse.
fn saved_nodes(sessions: &mut [Session; 2], mut turn: impl FnMut(&mut Session)) -> usize {
    let [fast, full] = sessions.each_mut().map(|s| {
        let before = s.state.as_ref().unwrap().evaluations;
        turn(s);
        s.state.as_ref().unwrap().evaluations - before
    });
    compare(sessions);
    full - fast
}

fn action(sessions: &mut [Session; 2], id: u32) -> usize {
    saved_nodes(sessions, |s| s.action(ActionsId(id), &[]).unwrap())
}

#[test]
fn a_toggle_skips_the_nested_list_but_its_own_reads_still_wake_it() {
    let p = contract::compile(
        r#"component App:
  state open = false
  state selected = some("A")
  state note = ""
  state values = [1, 2, 3]
  state muted = false
  state name = "start"
  derive shared = `value ${name}`
  action toggle:
    open = !open
  action choose:
    selected = some("B")
  action move:
    values = [3, 1, 4, 2]
  action mute:
    muted = !muted
  action rename:
    name = "next"
  action clear:
    selected = none
  action edit:
    note = "changed"
  view:
    view:
      if open:
        text shared testId="drawer"
      match selected:
        some(label):
          text note
          column inert=muted:
            for value, index in values key=value:
              if value > 0:
                button press=toggle testId=`button-${value}` tabindex=(muted ? -1 : 0):
                  text `${label} ${shared} ${index}`
        none:
          text "empty"
      if muted:
        text shared
"#,
    )
    .unwrap();
    let mut sessions = pair(&p, crate::DYNAMIC);
    let before = sessions
        .each_ref()
        .map(|s| s.state.as_ref().unwrap().evaluations);
    action(&mut sessions, 0);
    let [fast, full] =
        core::array::from_fn(|i| sessions[i].state.as_ref().unwrap().evaluations - before[i]);
    assert_eq!(fast, 1);
    assert_eq!(full, 9, "the control must visit the entire nested list");
    // Editing the note leaves the match binding, column and all three buttons intact.
    assert_eq!(action(&mut sessions, 6), 8);
    for id in [1, 2, 3, 4, 0, 3, 5, 0, 1, 0].into_iter().chain([0; 24]) {
        action(&mut sessions, id);
    }
    for s in &mut sessions {
        let target = s.target("button-3").unwrap();
        s.dispatch(target, EventKind::Press, None).unwrap();
    }
    compare(&mut sessions);
}

#[test]
fn captured_props_and_local_slots_survive_only_while_their_arm_is_mounted() {
    let p = contract::compile_at_tier(
        r#"component App:
  state open = false
  state visible = true
  state title = "first"
  action toggle:
    open = !open
  action hide:
    visible = !visible
  action rename:
    title = "second"
  view:
    view:
      if open:
        text "open"
      if visible:
        Counter(title=title)
      Counter(title="other")
component Counter(title: string):
  state count = 0
  action hit:
    count = count + 1
  view:
    button press=hit testId=title:
      text `${title} ${count}`
"#,
        contract::ComponentTier::Frames,
    )
    .unwrap();
    assert!(!p.component_defs.is_empty());
    let mut sessions = pair(&p, FRAMES);
    for id in [0, 2, 0, 1, 0, 1, 0] {
        action(&mut sessions, id);
        for s in &mut sessions {
            if let Some(target) = s.target("second").or_else(|| s.target("first")) {
                s.dispatch(target, EventKind::Press, None).unwrap();
            }
        }
        compare(&mut sessions);
    }
}

#[test]
fn a_newly_waiting_panel_reads_the_retained_tab_selection() {
    let p = contract::compile(
        r#"component App:
  state open = false
  state shown = false
  action toggle:
    open = !open
  action reveal:
    shown = !shown
  view:
    main navigationKey="none" navigationBack="back" position="relative":
      if open:
        text "drawer"
      row role="tablist":
        button role="tab" aria-selected=true aria-controls="panel" press=toggle:
          text "choose"
      if shown:
        column position="static" role="tabpanel" id="panel":
          column navigationKey="none":
            text "contents" testId="inside"
"#,
    )
    .unwrap();
    let mut sessions = pair(
        &p,
        crate::Links {
            regions: Some(crate::TAB_REGIONS),
            columns: Some(&crate::TAB_COLUMNS),
            ..crate::DYNAMIC
        },
    );
    for id in [0, 1, 0, 0, 0] {
        action(&mut sessions, id);
    }
    assert!(sessions[0].target("inside").is_some());
    for id in [1, 0, 1, 0] {
        action(&mut sessions, id);
    }
}

#[test]
fn a_refused_turn_keeps_the_prior_reads_and_handler_addresses() {
    let p = contract::compile(
        r#"component App:
  state open = false
  state divisor = 1
  action toggle:
    open = !open
  action fail:
    divisor = 0
  view:
    column:
      if open:
        button press=toggle testId="dismiss":
          text "close"
      for i in [1, 2] key=(i / divisor):
        text `${i}`
"#,
    )
    .unwrap();
    let mut sessions = pair(&p, crate::DYNAMIC);
    action(&mut sessions, 0);
    let errors = sessions
        .each_mut()
        .map(|s| format!("{:?}", s.action(ActionsId(1), &[]).unwrap_err()));
    assert_eq!(errors[0], errors[1]);
    assert!(errors[0].contains("NonFiniteKey"));
    compare(&mut sessions);
    for s in &mut sessions {
        let result = s.action_with(ActionsId(0), &[], |_, _| Err(CoreFault::BudgetExceeded));
        assert!(matches!(result, Err(ActionError::Core(_))));
    }
    compare(&mut sessions);
    for s in &mut sessions {
        let target = s.target("dismiss").unwrap();
        s.dispatch(target, EventKind::Press, None).unwrap();
    }
    compare(&mut sessions);
}

#[test]
fn a_resource_reply_wakes_a_list_after_repeated_skips() {
    let p = contract::compile(
        r#"type Row = {
  id: number,
  title: string,
}
source rows() as shape Row[]:
  url "https://rows.example/rows"
component App:
  resource list = rows() as shape Row[] else empty()
  state open = false
  action toggle:
    open = !open
  action again:
    refresh list
  view:
    column:
      if open:
        text "drawer"
      for item in list key=item.id:
        text item.title testId="row"
"#,
    )
    .unwrap();
    let mut sessions = pair(
        &p,
        crate::Links {
            fetches: Some(exact_core_fetch::FETCHES),
            ..crate::DYNAMIC
        },
    );
    for title in ["first", "next"] {
        if title == "next" {
            action(&mut sessions, 1);
        }
        for s in &mut sessions {
            let cap = s.take_http().pop().unwrap().capability;
            let body = format!(r#"[{{"id":1,"title":"{title}"}}]"#);
            let value = s.decode_http(cap, body.as_bytes());
            s.settle_answer(cap, value).unwrap();
            assert_eq!(
                s.reader().get(s.target("row").unwrap()).unwrap().text,
                title
            );
        }
        compare(&mut sessions);
        action(&mut sessions, 0);
        action(&mut sessions, 0);
    }
}

#[test]
fn edits_on_both_sides_of_a_retained_range_use_absolute_positions() {
    let p = contract::compile(
        r#"component App:
  state open = false
  state items = [1, 2, 1]
  action toggle:
    open = !open
  action reorder:
    items = [2, 1, 3, 1]
    open = !open
  view:
    column:
      if open:
        text "before"
      for n in range(256) key=n:
        text `${n}`
      for item, i in items key=item:
        text `${i} ${item}`
      if open:
        text "after"
"#,
    )
    .unwrap();
    let mut sessions = pair(&p, crate::DYNAMIC);
    #[cfg(debug_assertions)]
    let before = sessions
        .each_ref()
        .map(|s| s.core().table_work().read().keys_compared);
    action(&mut sessions, 0);
    #[cfg(debug_assertions)]
    {
        let [fast, full] = core::array::from_fn(|i| {
            sessions[i].core().table_work().read().keys_compared - before[i]
        });
        assert!(fast < 10, "{fast}");
        assert!(full >= 256, "{full}");
    }
    for id in [1, 0, 0, 1, 0] {
        action(&mut sessions, id);
    }
}

#[test]
fn an_ask_revisits_its_value_reader_even_before_the_reply() {
    let p = contract::compile(
        r#"component App:
  state open = false
  resource reply = read(open) as shape number
  resource other = read(false) as shape number
  action toggle:
    open = !open
  view:
    column:
      if open:
        text "drawer"
      text `answer ${reply}`
      for n in range(3) key=n:
        text `other ${n} ${other}`
"#,
    )
    .unwrap();
    let mut sessions = pair(&p, crate::DYNAMIC);
    for s in &mut sessions {
        assert_eq!(s.take_calls().len(), 2);
    }
    for n in 1..=3 {
        let skipped = action(&mut sessions, 0);
        assert_eq!(skipped, 3);
        let [a, b] = sessions.each_mut().map(|s| {
            let [call] = s.take_calls().try_into().ok().expect("one ask");
            call
        });
        assert_eq!(a.call.args, b.call.args);
        for (s, call) in sessions.iter_mut().zip([a, b]) {
            s.settle_work(call.capability, Some(Value::Number(n as f64)))
                .unwrap();
        }
        compare(&mut sessions);
    }
}

#[test]
fn a_page_question_revisits_both_the_projection_and_the_keyed_subject() {
    const LINKS: crate::Links = crate::Links {
        property_mask: crate::DYNAMIC.property_mask | crate::PAGINATED,
        data: Some(&crate::SOURCES.with_pages()),
        fetches: Some(exact_core_fetch::with_pages(
            exact_core_fetch::FAILURE_RECORDS,
        )),
        ..crate::DYNAMIC
    };
    let source = r#"type Page = {
  items: number[64],
  after: number?,
}
component App:
  state open = false
  resource feed = read(cursor)
    pages cursor: number
    next page => page.after
    limit 10
    as shape Page
  derive rows = feed.map(page => page.items).flat()
  action advance:
    open = !open
    more feed
  view:
    column:
      for i in rows key=i:
        text `${i}` testId=`item-${i}`
"#;
    for sole in [false, true] {
        let siblings = if sole {
            ""
        } else {
            r#"      if open:
        text "drawer"
      text `count ${rows.length}` testId="count"
      for n in range(3) key=n:
        text `other ${n}`
"#
        };
        let p = contract::compile(&format!("{source}{siblings}")).unwrap();
        let mut sessions = pair(&p, LINKS);
        assert_eq!(sessions[0].keeps_rows(), Some(sole));
        let state = sessions[0].state.as_ref().unwrap();
        assert!(matches!(
            state.derives[0].unwrap().alias,
            Some(Alias::Projection)
        ));
        for n in 1..=3 {
            if n > 1 {
                let existing = n - 1;
                assert_eq!(
                    action(&mut sessions, 0),
                    if sole { 0 } else { 3 + existing }
                );
            }
            let skipped = saved_nodes(&mut sessions, |s| {
                let [call] = s.take_calls().try_into().ok().expect("one page");
                let item = Value::Number(n as f64);
                let page = Value::record(vec![Value::list(vec![item.clone()]), Value::some(item)]);
                s.settle_work(call.capability, Some(page)).unwrap();
                assert!(s.target(&format!("item-{n}")).is_some());
            });
            // On the second landing the open drawer is also retained.
            let neighbours = if sole { 0 } else { 3 + usize::from(n == 2) };
            assert_eq!(skipped, n - 1 + neighbours);
        }
    }
}

#[test]
fn indexed_member_answers_revisit_only_the_family_and_its_rows() {
    let source = r#"component App:
  state keys = [1, 2, 1]
  resource answers = read(id) for id in keys as shape number
  action reorder:
    keys = [2, 1]
  view:
    column:
      for answer, i in answers key=i:
        text `${answer}`
"#;
    for sole in [false, true] {
        let siblings = if sole {
            ""
        } else {
            r#"      for n in range(3) key=n:
        text `other ${n}`
"#
        };
        let p = contract::compile(&format!("{source}{siblings}")).unwrap();
        let mut sessions = pair(&p, crate::DYNAMIC);
        let mut work = sessions.each_mut().map(Session::take_calls);
        for (n, untouched) in [(7., 2), (8., 1)] {
            let mut calls = work.iter_mut().map(|calls| calls.pop().unwrap());
            let skipped = saved_nodes(&mut sessions, |s| {
                s.settle_work(calls.next().unwrap().capability, Some(Value::Number(n)))
                    .unwrap();
            });
            assert_eq!(skipped, untouched + if sole { 0 } else { 3 });
        }
        let saved = action(&mut sessions, 0);
        if !sole {
            assert_eq!(saved, 3);
        }
    }
}

#[test]
fn a_local_write_follows_the_frame_address_even_when_uses_share_a_slot() {
    let p = contract::compile_at_tier(
        r#"component App:
  state open = false
  resource reply = read(open) as shape number
  view:
    column:
      column:
        Counter(label="first")
      for name in ["key:/0"] key=name:
        Counter(label=name)
      if open:
        text `drawer ${reply}`
      for n in range(3) key=n:
        text `other ${n}`
component Counter(label: string):
  state count = 0
  action hit:
    count = count + 1
  view:
    button press=hit testId=label:
      text `${label} ${count}`
"#,
        contract::ComponentTier::Frames,
    )
    .unwrap();
    let mut sessions = pair(&p, FRAMES);
    assert_eq!(p.component_defs.len(), 1);
    let open = SlotsId(
        p.slots
            .iter()
            .position(|slot| p.str(slot.name) == "open")
            .unwrap() as u32,
    );
    for s in &mut sessions {
        assert_eq!(s.take_calls().len(), 1);
    }
    for (label, toggle) in [
        ("first", None),
        ("key:/0", Some(true)),
        ("first", Some(false)),
        ("key:/0", None),
    ] {
        let skipped = saved_nodes(&mut sessions, |s| {
            if let Some(value) = toggle {
                s.set_slots_direct(&[(open, Value::Bool(value))]);
            }
            let target = s.target(label).unwrap();
            s.dispatch(target, EventKind::Press, None).unwrap();
            assert_eq!(s.take_calls().len(), usize::from(toggle.is_some()));
        });
        assert_eq!(skipped, if label == "first" { 5 } else { 6 });
    }
}

#[test]
fn a_hidden_local_is_committed_for_the_next_handler() {
    let p = contract::compile_at_tier(
        r#"component App:
  view:
    column:
      Counter(label="left")
      Counter(label="right")
component Counter(label: string):
  state count = 0
  state shown = false
  action hit:
    count = count + 1
  action reveal:
    shown = true
  view:
    column:
      button press=hit testId=label:
        text "add"
      button press=reveal testId=`show-${label}`:
        text "show"
      if shown:
        text `${count}` testId=`count-${label}`
"#,
        contract::ComponentTier::Frames,
    )
    .unwrap();
    let mut sessions = pair(&p, FRAMES);
    assert_eq!(p.component_defs.len(), 1);
    for id in ["left", "right", "left", "show-left", "show-right"] {
        let hidden = !id.starts_with("show-");
        if hidden {
            super::local_write_tests::mark_local_read(&sessions[1], id);
        }
        let before = sessions[0].state.as_ref().unwrap().evaluations;
        let skipped = saved_nodes(&mut sessions, |s| {
            let target = s.target(id).unwrap();
            s.dispatch(target, EventKind::Press, None).unwrap();
        });
        if hidden {
            assert_eq!(sessions[0].state.as_ref().unwrap().evaluations, before);
            assert!(skipped > 0);
        } else {
            assert_eq!(skipped, 5 + usize::from(id == "show-right"));
        }
    }
    let s = &sessions[0];
    for (id, count) in [("count-left", "2"), ("count-right", "1")] {
        assert_eq!(s.reader().get(s.target(id).unwrap()).unwrap().text, count);
    }
}

fn panels(n: usize, nested: bool) -> Plan {
    let mut children = String::from(
        r#"if sidebar:
  button press=toggleSidebar testId="hide" tabindex=0:
    text "sidebar"
if showing:
  list virtualized=true estimated-item-height=24 height=96 width=120 testId="port":
    for i in range(count) key=(i / divisor):
      view height=24 testId=`item-${i}`:
        text `${label} ${i}`
"#,
    );
    for i in 0..10 {
        children.push_str(&format!(
            "column width=32:\n  for j in range({n}) key=j:\n    text `panel {i} ${{j}}`\n"
        ));
    }
    children.push_str(
        r#"if drawer:
  text "drawer" testId="drawer"
if modal:
  button press=toggleModal testId="close" tabindex=0:
    text "overlay"
"#,
    );
    let mut source = String::from(
        r#"component App:
  state sidebar = true
  state modal = false
  state drawer = false
  state showing = true
  state count = 100
  state divisor = 1
  state label = "start"
  action toggleSidebar:
    sidebar = !sidebar
  action toggleModal:
    modal = !modal
  action toggleDrawer:
    drawer = !drawer
  action toggleList:
    showing = !showing
  action shrink:
    count = 12
    drawer = !drawer
  action change:
    label = "next"
    modal = !modal
  action fail:
    divisor = 0
    sidebar = !sidebar
  view:
    main:
"#,
    );
    if nested {
        source.push_str("      column:\n        row inert=modal testId=\"wrap\":\n");
    }
    for line in children.lines() {
        source.push_str(if nested { "          " } else { "      " });
        source.push_str(line);
        source.push('\n');
    }
    if nested {
        // Keep the row inside the region interval so it is itself rendered.
        source.push_str("      if !showing:\n        text \"empty\"\n");
    }
    contract::compile(&source).unwrap()
}

fn panel_session(p: &Plan) -> Session {
    let s = crate::boot(p, 1, Constraints::new(960 * 64, 600 * 64)).unwrap();
    assert!(s.windows().is_some());
    assert_eq!(s.keeps_rows(), Some(false));
    s
}

fn refill(sessions: &mut [Session; 2], mut offset: f64) {
    for _ in 0..10 {
        let [a, b] = sessions.each_mut().map(|s| {
            let port = s.target("port").unwrap();
            let f = s.report_window(port, offset).unwrap();
            (f.offset, f.maximum, f.measured, f.edge)
        });
        assert_eq!(a, b);
        compare(sessions);
        if a.2 && a.0 == offset {
            return;
        }
        offset = a.0;
    }
    panic!("fixed rows did not settle");
}

fn exercise_panels(nested: bool) {
    use crate::vocab::PropId;
    let p = panels(16, nested);
    let mut sessions = core::array::from_fn(|_| panel_session(&p));
    compare(&mut sessions);
    refill(&mut sessions, 0.);
    let port = sessions[0].target("port").unwrap();
    let hide = sessions[0].target("hide").unwrap();
    for id in [1, 1, 2, 0, 0, 2] {
        // Ten columns of sixteen rows, the managed list node, and either
        // the open drawer or the sidebar button and its label.
        let saved = action(&mut sessions, id);
        assert_eq!(saved, 171 + if id == 0 { 1 } else { 2 });
        for name in ["port", "wrap", "hide", "drawer", "close"] {
            assert_eq!(sessions[0].target(name), sessions[1].target(name));
        }
        for s in &sessions {
            assert_eq!(s.target("port"), Some(port));
            if nested {
                let row = s.reader().get(s.target("wrap").unwrap()).unwrap();
                assert_eq!(
                    row.properties.flag(PropId::Inert as u16),
                    Some(s.target("close").is_some())
                );
                if id == 1 {
                    assert_eq!(s.target("hide"), Some(hide));
                    let reader = s.reader();
                    let inert = reader.ancestor(hide, |id| {
                        reader
                            .get(id)
                            .unwrap()
                            .properties
                            .flag(PropId::Inert as u16)
                            == Some(true)
                    });
                    assert_eq!(inert.is_some(), s.target("close").is_some());
                    let button = reader.get(hide).unwrap();
                    assert!(matches!(
                        button
                            .properties
                            .carried()
                            .unwrap()
                            .get(PropId::TabIndex as u16),
                        Some(exact_core::scene_delta::columns::Value::Int(0))
                    ));
                }
            }
        }
    }
    refill(&mut sessions, 1200.);
    assert!(sessions[0].target("item-50").is_some());
    assert!(action(&mut sessions, 2) >= 171);
    for s in &mut sessions {
        assert!(s
            .action_with(ActionsId(4), &[], |_, _| Err(CoreFault::BudgetExceeded))
            .is_err());
    }
    compare(&mut sessions);
    let errors = sessions
        .each_mut()
        .map(|s| format!("{:?}", s.action(ActionsId(6), &[]).unwrap_err()));
    assert_eq!(errors[0], errors[1]);
    assert!(errors[0].contains("NonFiniteKey"));
    compare(&mut sessions);
    for id in [5, 1, 4] {
        assert!(action(&mut sessions, id) >= 170);
    }
    refill(&mut sessions, 180.);
    assert!(sessions[0].target("item-50").is_none());
    action(&mut sessions, 3);
    for s in &sessions {
        assert!(s.target("port").is_none());
        assert!(s.window_position(port).is_none());
    }
    action(&mut sessions, 2);
    action(&mut sessions, 3);
    refill(&mut sessions, 0.);
    saved_nodes(&mut sessions, |s| {
        let target = s.target("hide").unwrap();
        s.dispatch(target, EventKind::Press, None).unwrap();
        assert!(s.target("hide").is_none());
    });
}

#[test]
fn managed_windows_survive_sibling_edits_refills_and_refusals() {
    exercise_panels(false);
}

#[test]
fn changing_a_wrappers_inert_flag_keeps_its_clean_children() {
    exercise_panels(true);
}

#[test]
fn a_gated_walk_retains_nested_sites_until_a_panel_needs_selection() {
    let p = contract::compile(
        r#"component App:
  state open = false
  state shown = false
  action toggle:
    open = !open
  action show:
    shown = !shown
  view:
    main navigationKey="none" navigationBack="back" position="relative":
      row inert=open:
        if open:
          text "drawer"
        for i in range(12) key=i:
          text `item ${i}`
      row role="tablist":
        button role="tab" aria-selected=true aria-controls="panel" press=toggle:
          text "choose"
      if shown:
        column position="static" role="tabpanel" id="panel":
          column navigationKey="none":
            text "contents" testId="inside"
"#,
    )
    .unwrap();
    let mut sessions = pair(
        &p,
        crate::Links {
            regions: Some(crate::TAB_REGIONS),
            columns: Some(&crate::TAB_COLUMNS),
            ..crate::DYNAMIC
        },
    );
    assert_eq!(action(&mut sessions, 0), 15);
    action(&mut sessions, 1);
    assert!(sessions[0].target("inside").is_some());
    for id in [0, 0, 1, 0, 1] {
        action(&mut sessions, id);
    }
}

#[test]
fn two_windows_in_one_branch_keep_their_own_readers_and_scroll_positions() {
    let p = contract::compile(
        r#"component App:
  state open = false
  state label = "a"
  state shown = true
  action toggle:
    open = !open
  action edit:
    open = !open
    label = "b"
  action show:
    shown = !shown
  view:
    column:
      if open:
        text "drawer"
      if shown:
        for group in [1, 2] key=group:
          list virtualized=true height=96 width=120 estimated-item-height=24 testId=(group == 1 ? "port" : "other"):
            for i in range(100) key=i:
              view height=24:
                text (group == 1 ? label : "stable") testId=`row-${group}-${i}`
      for n in range(8) key=n:
        text `fixed ${n}`
"#,
    )
    .unwrap();
    let mut sessions = core::array::from_fn(|_| panel_session(&p));
    compare(&mut sessions);
    refill(&mut sessions, 960.);
    assert_eq!(action(&mut sessions, 0), 10);
    // Reuse the eight fixed rows and the list that does not read the label.
    assert_eq!(action(&mut sessions, 1), 9);
    let s = &sessions[0];
    for (id, label) in [("row-1-40", "b"), ("row-2-0", "stable")] {
        assert_eq!(s.reader().get(s.target(id).unwrap()).unwrap().text, label);
    }
    for id in [0, 2, 0, 2] {
        action(&mut sessions, id);
    }
    refill(&mut sessions, 0.);
}

#[test]
fn selection_reuses_unchanged_items_beside_a_conditional_header() {
    let p = contract::compile(
        r#"component App:
  state selected = 0
  derive flags = range(91).map(i => i == selected)
  action select:
    selected = 1 - selected
  view:
    column:
      if selected == 1:
        text "Next" testId="next"
      column:
        for active, i in flags key=i:
          row:
            text i.toString()
            text (active ? "here" : "other") testId=`label-${i}`
"#,
    )
    .unwrap();
    let mut sessions = pair(&p, crate::DYNAMIC);
    let ids = (0..91)
        .map(|i| sessions[0].target(&format!("label-{i}")).unwrap())
        .collect::<Vec<_>>();
    for selected in [1, 0, 1, 0] {
        for s in &mut sessions {
            assert!(matches!(
                work_tests::abort_action(s, ActionsId(0)),
                ActionError::Core(_)
            ));
        }
        compare(&mut sessions);
        let saved = action(&mut sessions, 0);
        let s = &sessions[0];
        assert_eq!(s.target("next").is_some(), selected == 1);
        for (i, &id) in ids.iter().enumerate() {
            assert_eq!(s.target(&format!("label-{i}")), Some(id));
            assert_eq!(
                s.reader().get(id).unwrap().text,
                if i == selected { "here" } else { "other" }
            );
        }
        // The other rows, and the node that holds them.
        assert_eq!(saved, 89 * 3 + 1);
    }
}

#[test]
fn landing_reuses_empty_pages_outside_the_preview_band() {
    let source = r#"component App:
  state current = 0
  state target = 0
  action position(x: number, y: number):
    target = round(x / 360)
  action commit:
    current = target
  view:
    column:
      text `Page ${current}` testId="title"
      scroll width=360 height=440 overflow-x="auto" overflow-y="hidden" scroll-snap-type="x mandatory" scroll=position scrollend=commit:
        row width=21960 flex-shrink=0:
          for i in range(61) key=i:
            column width=360 flex-shrink=0 scroll-snap-align="start":
              if i >= current - 1 && i <= current + 1:
                for j in range(16) key=j:
                  text `Page ${i} row ${j}` testId=`row-${i}-${j}`
"#;
    let mixed = source.replace(
        "      scroll width",
        "      if current == 1:\n        text \"Next\"\n      scroll width",
    );
    for app in [source, mixed.as_str()] {
        let mut p = contract::compile(app).unwrap();
        p.code_mut().resize(64 * 1024, 0);
        let p = Plan::decode_admitted::<{ exact_plan::table_id::ALL_MASK }>(&p.encode()).unwrap();
        assert!(p.is_code_paged());
        let mut sessions = pair(&p, crate::DYNAMIC);
        let mut previous = 0i32;
        for page in [1i32, 2, 60, 0] {
            saved_nodes(&mut sessions, |s| {
                s.action(
                    ActionsId(0),
                    &[Value::Number(f64::from(page * 360)), Value::Number(0.)],
                )
                .unwrap();
            });
            let saved = action(&mut sessions, 1);
            let s = &sessions[0];
            let title = s.target("title").unwrap();
            assert_eq!(
                s.reader().get(title).unwrap().text,
                format!("Page {page}").as_str()
            );
            let mut empty = 0;
            for i in 0..61 {
                let mounted = (page - i).abs() <= 1;
                assert_eq!(s.target(&format!("row-{i}-15")).is_some(), mounted);
                empty += usize::from(!mounted && (previous - i).abs() > 1);
            }
            assert!(saved >= empty, "saved {saved} of {empty} empty pages");
            previous = page;
        }
        assert!(!p.is_code_materialized());
    }
}

#[test]
fn keyed_siblings_retain_local_writes_across_insertions_and_key_changes() {
    let p = contract::compile_at_tier(
        r#"component App:
  state open = false
  state names = ["a", "a:/", "a:/0"]
  action toggle:
    open = !open
  action move:
    names = ["a:/0", "a", "a:/"]
  action shrink:
    names = ["a:/", "a"]
  action append:
    names = ["a:/", "a", "b"]
  view:
    column:
      if open:
        text "heading"
      for name, i in names key=name:
        Counter(label=name)
        if i == 1 && open:
          text "detail"
      if open:
        text "footer"
component Counter(label: string):
  state count = 0
  action hit:
    count = count + 1
  view:
    button press=hit testId=label:
      text `${label} ${count}` testId=`count-${label}`
"#,
        contract::ComponentTier::Frames,
    )
    .unwrap();
    let mut sessions = pair(&p, FRAMES);
    let slot = sessions[0].target("count-a:/").unwrap();
    for (turn, id) in [0, 1, 0, 2, 3, 0].into_iter().enumerate() {
        let kept = action(&mut sessions, id);
        if id == 3 {
            assert!(kept >= 4, "both earlier buttons and labels stand");
        }
        let saved = saved_nodes(&mut sessions, |s| {
            let button = s.target("a:/").unwrap();
            s.dispatch(button, EventKind::Press, None).unwrap();
            assert_eq!(s.target("count-a:/"), Some(slot));
            assert_eq!(
                s.reader().get(slot).unwrap().text,
                format!("a:/ {}", turn + 1).as_str()
            );
        });
        assert!(saved >= 2);
    }
}

#[test]
fn an_empty_page_can_start_reading_a_second_condition() {
    let source = r#"component App:
  state enabled = false
  state visible = false
  action enable:
    enabled = !enabled
  action show:
    visible = !visible
  view:
    column:
      for i in range(3) key=i:
        column:
          if enabled && visible:
            text "visible" testId=`page-${i}`
"#;
    for tail in ["", "      if enabled:\n        text \"heading\"\n"] {
        let p = contract::compile(&format!("{source}{tail}")).unwrap();
        let mut sessions = pair(&p, crate::DYNAMIC);
        for (id, visible) in [(0, false), (1, true), (0, false), (0, true)] {
            action(&mut sessions, id);
            assert_eq!(sessions[0].target("page-2").is_some(), visible);
        }
    }
}

#[test]
fn keyed_rows_beside_virtual_window_reuse_unchanged_items() {
    let p = contract::compile(
        r#"component App:
  state selected = 0
  derive flags = range(30).map(i => i == selected)
  action select:
    selected = (selected + 1) % 30
  view:
    row:
      column:
        for active, i in flags key=i:
          row:
            text `item ${i}`
            text (active ? "on" : "off") testId=`flag-${i}`
      list virtualized=true height=96 width=120 estimated-item-height=24 testId="port":
        for i in range(40) key=i:
          view height=24:
            text `row ${i}` testId=`wrow-${i}`
"#,
    )
    .unwrap();
    let mut sessions = core::array::from_fn(|_| panel_session(&p));
    compare(&mut sessions);
    refill(&mut sessions, 0.);
    for _ in 0..3 {
        let saved = action(&mut sessions, 0);
        // 28 unchanged keyed rows (3 nodes each) plus the unchanged window column.
        assert!(saved >= 28 * 3, "expected keyed row reuse, saved {saved}");
    }
}

#[test]
fn editing_inside_an_arm_skips_its_unchanged_rows() {
    let p = contract::compile_at_tier(
        r#"component App:
  state ready = true
  state note = "a"
  action edit:
    note = note == "a" ? "b" : "a"
  action toggle:
    ready = !ready
  view:
    column:
      text "before"
      if ready:
        text "posted"
        if note != "":
          row:
            Shell(note=note)
            list virtualized=true height=96 width=120 estimated-item-height=24 testId="port":
              for i in range(40) key=i:
                view height=24:
                  text `row ${i}`
      else:
        text note testId="waiting"
        for i in range(20) key=i:
          text `row ${i}`
      text "after"
      if false:
        Shell(note="unused")
component Shell(note: string):
  view:
    row:
      text note testId="note"
      column:
        for i in range(20) key=i:
          text `fixed ${i}` testId=`fixed-${i}`
"#,
        contract::ComponentTier::Frames,
    )
    .unwrap();
    assert_eq!(p.component_uses.len(), 2);
    let mut sessions = pair(&p, FRAMES);
    refill(&mut sessions, 0.);
    let saved = action(&mut sessions, 0);
    assert!(saved >= 20, "expected inner sibling reuse, saved {saved}");
    // Unmount and remount cleanly without losing parity or subsequent reuse.
    action(&mut sessions, 1);
    assert!(sessions[0].target("note").is_none());
    let waiting = sessions[0].target("waiting").unwrap();
    let saved = action(&mut sessions, 0);
    assert!(saved >= 20, "visited the waiting list, saved {saved}");
    assert_eq!(sessions[0].reader().get(waiting).unwrap().text, "a");
    action(&mut sessions, 1);
    assert!(sessions[0].target("note").is_some());
    assert!(sessions[0].target("waiting").is_none());
    refill(&mut sessions, 0.);
    let saved_after_remount = action(&mut sessions, 0);
    assert!(
        saved_after_remount >= 20,
        "expected reuse after remount, saved {saved_after_remount}"
    );
}

#[test]
fn a_component_with_two_roots_skips_the_list_beside_its_edited_label() {
    let mut p = contract::compile_at_tier(
        r#"component App:
  state note = "a"
  action edit:
    note = note == "a" ? "b" : "a"
  view:
    column:
      Entry(note=note)
      if false:
        Entry(note="unused")
component Entry(note: string):
  view:
    column:
      for i in range(20) key=i:
        text `row ${i}`
      text note testId="note"
"#,
        contract::ComponentTier::Frames,
    )
    .unwrap();
    // The compiler shares only bodies with one root, so lift the label out of its column.
    let body = p.component_def(exact_plan::ComponentDefsId(0)).arm;
    let label = p.nodes.iter().rposition(|n| n.arm == Some(body)).unwrap();
    p.nodes.to_mut()[label].parent = None;
    let roots = p
        .nodes
        .iter()
        .filter(|n| n.arm == Some(body) && n.parent.is_none());
    assert_eq!(roots.count(), 2);
    let mut sessions = pair(&p, FRAMES);
    for text in ["b", "a"] {
        let saved = action(&mut sessions, 0);
        assert_eq!(saved, 21, "visited the column or its rows");
        let note = sessions[0].target("note").unwrap();
        assert_eq!(sessions[0].reader().get(note).unwrap().text, text);
    }
}

#[path = "window_rows_tests.rs"]
mod window_rows;

#[path = "sibling_tests/key_selection_tests.rs"]
mod key_selection;
mod local_owner_tests;
mod refresh_tests;
#[path = "sibling_tests/root_list_tests.rs"]
mod root_lists;
mod waiting_panel_tests;

#[test]
fn a_guard_that_stays_on_the_same_arm_keeps_its_rows() {
    let p = contract::compile(
        r#"component App:
  state page = 0
  state items = [1, 2, 3]
  action next:
    page = page + 1
  action replace:
    items = [3, 1, 4]
  action reset:
    page = 0
  view:
    column:
      if items.length > 0:
        text "header"
      if page == 3:
        column:
          button "Reset" press=reset testId="reset"
      elif page == 4:
        text "done"
        text "end"
      else:
        column:
          text `page ${page}`
          for item in items key=item:
            button press=next testId=`show-${item}`:
              text `item ${item}`
"#,
    )
    .unwrap();
    let mut sessions = pair(&p, crate::DYNAMIC);
    // Keep the header and all three buttons and their labels.
    assert_eq!(action(&mut sessions, 0), 7);
    action(&mut sessions, 1);
    assert!(sessions[0].target("show-2").is_none());
    assert_eq!(action(&mut sessions, 0), 7);
    action(&mut sessions, 0);
    assert!(sessions[0].target("show-1").is_none());
    assert!(sessions[0].target("reset").is_some());
    action(&mut sessions, 0);
    assert!(sessions[0].target("reset").is_none());
    action(&mut sessions, 2);
    assert!(sessions[0].target("show-4").is_some());
    assert_eq!(action(&mut sessions, 0), 7);
}

#[test]
fn a_resource_field_wakes_only_the_rows_that_read_it() {
    for rows in [
        "column:",
        "list virtualized=true height=96 width=200 estimated-item-height=24:",
    ] {
        let source = r#"type Catalog = {
  title: string,
  items: number[],
  available: bool,
}
component App:
  resource stock = read() as shape Catalog
  view:
    column:
      text stock.title testId="title"
      ROWS
        for n in stock.items key=n:
          text (stock.available ? `sold ${n}` : `item ${n}`) testId=`row-${n}` height=24
"#;
        let p = contract::compile(&source.replace("ROWS", rows)).unwrap();
        let mut sessions = pair(&p, crate::DYNAMIC);
        let mut change = |title: &str, items: &[u8], sold: bool| {
            let value = Value::record(vec![
                Value::str(title),
                Value::list(items.iter().map(|&i| Value::Number(i.into())).collect()),
                Value::Bool(sold),
            ]);
            let before = sessions[0].state.as_ref().unwrap().evaluations;
            saved_nodes(&mut sessions, |s| {
                s.overlay_resources(vec![(0, value.clone())]).unwrap();
                let text = |id| {
                    s.reader()
                        .get(s.target(id).unwrap())
                        .unwrap()
                        .text
                        .try_string()
                        .unwrap()
                };
                assert_eq!(text("title"), title);
                assert_eq!(text("row-1"), if sold { "sold 1" } else { "item 1" });
                assert_eq!(s.target("row-4").is_some(), items.contains(&4));
            });
            sessions[0].state.as_ref().unwrap().evaluations - before
        };
        change("a", &[1, 2, 3], false);
        assert_eq!(change("b", &[1, 2, 3], false), 1);
        change("b", &[1, 2, 3], true);
        change("b", &[1, 3, 4], false);
        assert_eq!(change("c", &[1, 3, 4], false), 1);
    }
}

#[test]
fn field_and_whole_reads_of_one_resource_keep_every_row_current() {
    // Each row reads one record whole and then by a field, beside a second
    // resource of the same type.
    let source = r#"type Catalog = {
  title: string,
  items: number[],
  available: bool,
}
component App:
  resource stock = read() as shape Catalog
  resource other = read() as shape Catalog
  view:
    column:
      ROWS
        for n in stock.items key=n:
          column:
            text `${other.available}${n}` testId=`other-${n}`
            text `${[stock].map(c => `${c.title}${n}`).join("")} ${stock.available}` testId=`whole-${n}`
"#;
    for rows in [
        "column:",
        "list virtualized=true height=960 width=200 estimated-item-height=60:",
    ] {
        let p = contract::compile(&source.replace("ROWS", rows)).unwrap();
        let mut sessions = pair(&p, crate::DYNAMIC);
        for (id, title, items, available) in [
            (0, "a", &[1u8, 2, 3][..], false),
            (0, "b", &[1, 2, 3], false),
            (1, "c", &[9], true),
            (0, "b", &[3, 1, 2], true),
            (1, "d", &[], true),
            (0, "e", &[], true),
            (0, "f", &[2, 2, 5], false),
            (0, "g", &[2, 5], false),
        ] {
            let value = Value::record(vec![
                Value::str(title),
                Value::list(items.iter().map(|&i| Value::Number(i.into())).collect()),
                Value::Bool(available),
            ]);
            saved_nodes(&mut sessions, |s| {
                s.overlay_resources(vec![(id, value.clone())]).unwrap();
            });
        }
        let s = &sessions[0];
        let text = |id: &str| {
            let node = s.reader().get(s.target(id).unwrap()).unwrap();
            node.text.try_string().unwrap()
        };
        assert_eq!(text("whole-2"), "g2 false");
        assert_eq!(text("other-5"), "true5");
    }
}
