//! What stands beside a tab panel that waits (LLP 1190 C4).
use super::*;

/// While a tab that nobody opened waits, a turn renders the sites that read its change and
/// those that the tab selection reads. The rest stands, and the scene equals the control's.
#[test]
fn rows_stand_while_a_tab_waits() {
    let source = r##"routes nav
  tab home "/"
    detail "/detail"
  tab other "/other"
  tab third "/third"
  notfound
fn pages(nav: Router, name: string) -> Entry[] = nav.tabs.filter(t => t.name == name).map(t => t.stack).flat()
component App
  state title = "a"
  state swapped = false
  state short = false
  state more = 1
  action rename
    title = `${title}b`
  action grow
    more = more + 1
  action swap
    swapped = !swapped
  action cut
    short = !short
  action go(name: string)
    nav = select(nav, name)
  action goBack
    nav = back(nav)
  action detail
    nav = push(nav, "/detail")
  view
    main navigationKey=`${top(nav).id}` navigationBack="goBack" position="relative"
      row role="tablist"
        for name in (short ? ["home", "other"] : ["home", "other", "third"]) key=name
          button role="tab" aria-controls=`panel-${swapped && name != "home" ? (name == "other" ? "third" : "other") : name}` aria-selected=(nav.tab == name) press=go(name)
            text name
      column role="tabpanel" id="panel-home" position="absolute" inset=0
        for e in pages(nav, "home") key=e.id
          column navigationKey=`${e.id}` position="absolute" inset=0
            text title
            button press=rename testId=`rename-${e.name}`
              text "Rename"
            for i in range(30) key=i
              Counter(i=i)
            for i in range(more) key=i
              text `more ${i}`
      column role="tabpanel" id="panel-other" position="absolute" inset=0
        for e in pages(nav, "other") key=e.id
          column navigationKey=`${e.id}` position="absolute" inset=0
            text `other ${title}` testId="other"
      if !short
        column role="tabpanel" id="panel-third" position="absolute" inset=0
          for e in pages(nav, "third") key=e.id
            column navigationKey=`${e.id}` position="absolute" inset=0
              text `third ${title}` testId="third"
      Framed()
        text title
component Framed
  slot
  view
    column
      children
component Counter
  props
    i: number
  state count = 0
  action add
    count = count + 1
  view
    column
      button press=add testId=`add-${i}` aria-controls="panel-home"
        text `${i}: ${count}` role=(count > 0 ? "note" : "none")
      Framed()
        text `twice ${count * 2}` role=(count > 2 ? "tab" : "note") aria-controls="panel-other"
"##;
    let compiled = contract::compile(source).unwrap();
    let tier = contract::ComponentTier::Frames;
    let framed = contract::compile_at_tier(source, tier).unwrap();
    assert!(!framed.component_slots.is_empty());
    for p in [compiled, framed] {
        rows_stand_while_a_tab_waits_in(&p);
    }
}

fn rows_stand_while_a_tab_waits_in(p: &Plan) {
    let links = crate::Links {
        regions: Some(crate::TAB_REGIONS),
        columns: Some(&crate::TAB_COLUMNS),
        ..FRAMES
    };
    let press = |sessions: &mut [Session; 2], at: &str| {
        for s in sessions.iter_mut() {
            if let Some(target) = s.target(at) {
                s.dispatch(target, EventKind::Press, None).unwrap();
            }
        }
        compare(sessions);
    };
    let mut sessions = pair(p, links);
    let saved = action(&mut sessions, 0);
    assert!(saved >= 60, "saved {saved} nodes");
    assert!(sessions[0].target("other").is_none());

    let names = ["home", "other", "third"];
    let mut seed = 7u32;
    let mut next = |n: u32| {
        seed = seed.wrapping_mul(1_664_525).wrapping_add(1_013_904_223);
        (seed >> 16) % n
    };
    for _ in 0..12 {
        let mut sessions = pair(p, links);
        for _ in 0..24 {
            match next(10) {
                n @ 0..4 => drop(action(&mut sessions, n)),
                4 => {
                    let name = Value::str(names[next(3) as usize]);
                    for s in &mut sessions {
                        s.action(ActionsId(4), core::slice::from_ref(&name))
                            .unwrap();
                    }
                    compare(&mut sessions);
                }
                n @ (5 | 6) => drop(action(&mut sessions, n)),
                _ => press(&mut sessions, &format!("add-{}", next(30))),
            }
        }
    }
}

/// A role that selection cannot rule out keeps its tab in the selection while an unrelated
/// title changes: a choice with `tab` in it, and a value that only the turn knows.
#[test]
fn a_tab_with_a_computed_role_holds_its_panel_back() {
    for role in [r#"(off ? "none" : "tab")"#, "kind"] {
        let source = r##"routes nav
  tab home "/"
  tab other "/other"
  tab third "/third"
  notfound
component App
  state title = "a"
  state off = false
  state kind = "tab"
  action rename
    title = `${title}b`
  action turn
    off = !off
    kind = kind == "tab" ? "none" : "tab"
  action goBack
    nav = back(nav)
  view
    main navigationKey=`${top(nav).id}` navigationBack="goBack"
      for group in [1] key=group
        text title
        row role="tablist"
          if title != ""
            button role=ROLE aria-controls="panel-home"
              text "home"
            button role=ROLE aria-controls="panel-other"
              text "other"
            button role=ROLE aria-controls="panel-third"
              text "third"
      for tab in nav.tabs key=tab.name
        column role="tabpanel" id=`panel-${tab.name}`
          for entry in tab.stack key=entry.id
            column navigationKey=`${entry.id}`
              text title testId=`title-${tab.name}`
"##
        .replace("ROLE", role);
        let links = crate::Links {
            regions: Some(crate::TAB_REGIONS),
            columns: Some(&crate::TAB_COLUMNS),
            ..FRAMES
        };
        let mut sessions = pair(&contract::compile(&source).unwrap(), links);
        action(&mut sessions, 0);
        assert!(sessions[0].target("title-other").is_none(), "{role}");
        // No tab names the panels now, so they open.
        action(&mut sessions, 1);
        assert!(sessions[0].target("title-other").is_some(), "{role}");
    }
}
