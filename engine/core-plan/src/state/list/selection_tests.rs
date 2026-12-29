//! Selection in a list whose rows stay unmounted outside its window.
use super::super::section_tests::Dice;
use super::super::selection::keys;
use super::*;

#[test]
fn selection_keeps_only_current_keys_even_when_neither_row_is_mounted() {
    let source = r#"component Cards:
  state selected: string[]? = none
  state cards = range(100).map(i => i == 0 ? "A" : i == 2 ? "C" : `item-${i}`)
  state opened = ""
  state batch = ""
  derive keys = match selected { case some(ids) => ids.join(","), case none => "off" }
  action choose:
    selected = some([])
  action finish:
    selected = none
  action open(id: string):
    opened = id
  action update:
    cards = ["new"].concat(cards.filter(id => id != "C"))
  action apply:
    batch = keys
  action reorder:
    cards = ["C", "A"].concat(cards.filter(id => id != "C" && id != "A"))
  action prepend:
    cards = ["head"].concat(cards)
  view:
    list virtualized=true bind=selected height=100 estimated-item-height=20 testId="cards":
      for card in cards key=card:
        button card press=open(card) testId=card height=20
"#;
    let mut s = selection_session(source);
    let list = s.target("cards").unwrap();
    let check = |s: &Session, keys| assert_eq!(s.derive(DerivesId(0)), Some(&Value::str(keys)));
    let selected = |s: &Session, key| {
        let row = s.reader().get(s.target(key).unwrap()).unwrap();
        row.properties
            .flag(crate::vocab::PropId::AccessibilitySelected as u16)
            == Some(true)
    };
    select_row(&mut s, "A", 0);
    check(&s, "off");
    assert!(!selected(&s, "A"));
    s.action(ActionsId(0), &[]).unwrap();
    check(&s, "");
    select_row(&mut s, "C", 0);
    select_row(&mut s, "A", 1);
    check(&s, "A,item-1,C");
    select_row(&mut s, "item-1", 8);
    check(&s, "A,C");
    assert!(selected(&s, "A") && selected(&s, "C") && !selected(&s, "item-1"));
    assert_eq!(s.slot(SlotsId(2)), Some(&Value::str("A")));
    settle(&mut s, list, 1600.);
    assert!(s.target("A").is_none() && s.target("C").is_none());
    s.action(ActionsId(6), &[]).unwrap();
    check(&s, "A,C");
    s.action(ActionsId(5), &[]).unwrap();
    check(&s, "C,A");
    s.action(ActionsId(3), &[]).unwrap();
    check(&s, "A");
    s.action(ActionsId(4), &[]).unwrap();
    assert_eq!(s.slot(SlotsId(3)), Some(&Value::str("A")));
    settle(&mut s, list, 0.);
    check(&s, "A");
    assert!(selected(&s, "A") && !selected(&s, "new"));
    select_row(&mut s, "A", 8);
    check(&s, "");
    assert!(!selected(&s, "A"));
    s.action(ActionsId(1), &[]).unwrap();
    select_row(&mut s, "new", 0);
    assert_eq!(s.slot(SlotsId(2)), Some(&Value::str("new")));
    check(&s, "off");
}

#[test]
fn selection_normalizes_initial_keys_and_leaves_unbound_presses_alone() {
    let source = r#"component App:
  state selected: number[] = [2, 7, 0, 0]
  state picked = -1
  action pick(id: number):
    picked = id
  view:
    list virtualized=true bind=selected height=120:
      for i in [0, 1, 2] key=i:
        button "Open" press=pick(i) testId=`row-${i}` height=40
"#;
    let app = plan(source);
    for bound in [false, true] {
        let p = if bound {
            app.clone()
        } else {
            plan(&source.replace(" bind=selected", ""))
        };
        assert_eq!(crate::lists::uses_selection(&p), bound);
        let mut s = crate::boot(&p, 1, Constraints::new(120 * 64, 120 * 64)).unwrap();
        let original = s.slot(SlotsId(0)).unwrap().clone();
        s.dispatch_at(s.target("row-1").unwrap(), EventKind::Press, None, None)
            .unwrap();
        if bound {
            assert_eq!(
                original,
                Value::list(vec![Value::Number(0.), Value::Number(2.)])
            );
            assert_eq!(s.slot(SlotsId(1)), Some(&Value::Number(-1.)));
        } else {
            assert_eq!(s.slot(SlotsId(0)), Some(&original));
            assert_eq!(s.slot(SlotsId(1)), Some(&Value::Number(1.)));
        }
    }
}

/// What an `NSTableView` of thirty rows selected on macOS 27.2 after the same clicks and keys.
/// A number is a click, with `^` for Command and `+` for Shift; a key in capitals has Shift; `far`
/// has Option; `!` takes rows out of the selection's reach; `=` is a selection that the app sets.
#[test]
fn clicks_and_keys_select_what_appkits_table_selects() {
    let source = r#"component App:
  state selected: number[] = []
  state locked: number[] = []
  action set(ids: number[]):
    selected = ids
  action lock(ids: number[]):
    locked = ids
  view:
    list virtualized=true bind=selected height=100 testId="rows":
      for i in range(30) key=i:
        button `${i}` disabled=locked.includes(i) height=20 testId=`row-${i}`
"#;
    let one = &source.replace("selected: number[] = []", "selected: number? = none");
    let one = &one.replace("set(ids: number[])", "set(ids: number?)");
    let all: Vec<_> = (0..30).collect();
    let but = |off: &[usize]| all.iter().copied().filter(|i| !off.contains(i)).collect();
    let from = |i: usize| all[i..].to_vec();
    for (steps, selected) in [
        ("down", vec![0]),
        ("DOWN", vec![0]),
        ("up", vec![29]),
        ("UP", vec![29]),
        ("28 down down", vec![29]),
        ("29 DOWN UP UP", vec![27, 28, 29]),
        ("0 up", vec![0]),
        ("5 DOWN DOWN UP", vec![5, 6]),
        ("5 DOWN DOWN UP UP UP", vec![4, 5]),
        ("5 +8 down", vec![9]),
        ("5 +8 up", vec![7]),
        ("8 +5 down", vec![6]),
        ("8 +5 up", vec![4]),
        ("3 ^9 ^6 down", vec![7]),
        ("3 ^9 ^6 DOWN", vec![3, 6, 7, 9]),
        ("3 ^9 ^6 DOWN DOWN", vec![3, 6, 7, 8, 9]),
        ("3 ^9 ^6 DOWN DOWN UP UP", vec![3, 6, 7]),
        ("3 ^9 ^6 UP UP UP", vec![2, 3, 4, 5, 6, 9]),
        ("3 ^9 ^6 ^6 DOWN", vec![3, 9, 10]),
        ("3 ^9 ^6 ^9 UP", vec![3, 5, 6]),
        ("5 +7 ^3 DOWN down", vec![8]),
        ("5 +7 ^3 DOWN DOWN", vec![3, 4, 5, 6, 7, 8]),
        ("5 +8 ^6 UP", vec![5, 7]),
        ("5 ^6 DOWN", vec![5, 6, 7]),
        ("5 ^6 UP", vec![5]),
        ("6 ^5 DOWN", vec![6]),
        ("5 ^7 ^6 DOWN DOWN", vec![5, 6, 7, 8]),
        ("=4,10 down", vec![11]),
        ("=4,10 UP", vec![4, 9, 10]),
        ("9 =4,10 DOWN", vec![4, 10, 11]),
        ("!1 0 DOWN", vec![0, 2]),
        ("!1 0 DOWN UP", vec![0]),
        ("!1 0 down up", vec![0]),
        ("!0 1 up", vec![1]),
        ("!6,7 5 down", vec![8]),
        ("!6 4 DOWN DOWN DOWN UP", vec![4, 5, 7]),
        ("!6 4 DOWN DOWN DOWN UP UP UP UP", vec![3, 4]),
        ("10 far-down", vec![29]),
        ("10 far-up", vec![0]),
        ("10 far-DOWN", from(10)),
        ("5 +8 far-UP", (0..9).collect()),
        ("8 +5 far-DOWN", from(5)),
        ("3 ^6 far-DOWN", from(6)),
        ("!2,20 all", but(&[2, 20])),
        ("all down", vec![29]),
        ("all up", vec![28]),
        ("all UP UP", but(&[28, 29])),
        ("9 all +5", vec![5, 6, 7, 8, 9]),
        ("2 ^4 +6", vec![2, 4, 5, 6]),
        ("2 ^8 +6", vec![2, 6, 7, 8]),
        ("8 ^2 +6", vec![2, 3, 4, 5, 6, 8]),
        ("5 ^6 +9", vec![6, 7, 8, 9]),
        ("2 ^5 +7 +4", vec![2, 4, 5]),
        ("4 DOWN DOWN DOWN +2", vec![2, 3, 4]),
        ("4 down down +9", vec![6, 7, 8, 9]),
        ("5 ^6 UP +9", vec![5, 6, 7, 8, 9]),
        ("=4,10 +13", vec![4, 10, 11, 12, 13]),
        ("=4,10 DOWN +13", vec![4, 11, 12, 13]),
        ("3 ^6 ^9 ^9 +11", vec![3, 6, 7, 8, 9, 10, 11]),
        ("+5", vec![0, 1, 2, 3, 4, 5]),
        ("2 ^5 ^+8", vec![2, 5, 8]),
        ("one 10 +12", vec![12]),
        ("one 10 ^14", vec![14]),
        ("one 14 ^14", vec![]),
        ("one 5 DOWN down UP", vec![6]),
        ("one 5 all", vec![5]),
        ("one 4 4", vec![4]),
    ] {
        let single = steps.starts_with("one");
        let mut s = selection_session(if single { one } else { source });
        let list = s.target("rows").unwrap();
        for step in steps.split(' ').filter(|step| *step != "one") {
            let far = step.starts_with("far-");
            let word = step.trim_start_matches("far-");
            let rows = |ids: &str| {
                let ids = ids.split(',').map(|i| Value::Number(i.parse().unwrap()));
                [Value::list(ids.collect())]
            };
            let key = match word {
                "all" => keys::ALL,
                "down" => 0,
                "up" => keys::UP,
                "DOWN" => keys::EXTEND,
                "UP" => keys::UP | keys::EXTEND,
                word if word.starts_with('=') => {
                    s.action(ActionsId(0), &rows(&word[1..])).unwrap();
                    continue;
                }
                word if word.starts_with('!') => {
                    s.action(ActionsId(1), &rows(&word[1..])).unwrap();
                    continue;
                }
                word => {
                    let flags = u8::from(word.contains('+')) | u8::from(word.contains('^')) * 8;
                    let row = word.trim_start_matches(['^', '+']);
                    let row = format!("row-{row}");
                    show(&mut s, list, &row);
                    select_row(&mut s, &row, flags);
                    continue;
                }
            };
            let key = key | if far { keys::TO_END } else { 0 };
            let (changed, reached) = s.move_selection(list, key, None).unwrap();
            changed.unwrap();
            assert_eq!(reached.is_some(), word != "all", "{steps}");
        }
        let kept = match s.slot(SlotsId(0)).unwrap() {
            Value::List(keys) => keys.iter().map(|k| k.as_number().unwrap()).collect(),
            Value::Option(key) => key.iter().map(|k| k.as_number().unwrap()).collect(),
            other => panic!("{other:?}"),
        };
        let selected: Vec<_> = selected.into_iter().map(|i: usize| i as f64).collect();
        let kept: Vec<f64> = kept;
        assert_eq!(kept, selected, "{steps}");
    }
}

/// The hosts read from the rows whether the list selects, so they offer nothing at `none`.
#[test]
fn a_key_is_no_error_while_the_selection_is_none() {
    let mut s = selection_session(
        r#"component App:
  state selected: string[]? = none
  action choose:
    selected = some([])
  view:
    list virtualized=true bind=selected height=100 testId="rows":
      for id in ["A", "B"] key=id:
        button id height=20 testId=id
"#,
    );
    let list = s.target("rows").unwrap();
    for key in [0, keys::UP, keys::EXTEND, keys::ALL] {
        let (changed, reached) = s.move_selection(list, key, None).unwrap();
        assert_eq!((changed.unwrap(), reached), (vec![], None));
        assert_eq!(s.slot(SlotsId(0)), Some(&Value::NONE));
    }
    let offered = |s: &Session| {
        let row = s.reader().get(s.target("A").unwrap()).unwrap();
        let selected = crate::vocab::PropId::AccessibilitySelected as u16;
        row.properties.flag(selected)
    };
    assert_eq!(offered(&s), None);
    s.action(ActionsId(0), &[]).unwrap();
    assert_eq!(offered(&s), Some(false));
}

/// The list tells its host whether `delete=` has a row, also when that row is not built.
#[test]
fn a_list_with_delete_says_whether_a_row_is_selected() {
    for (kind, last, none) in [
        ("string[] = []", r#"["deck-39"]"#, r#"["gone"]"#),
        (
            "string[]? = none",
            r#"some(["deck-39"])"#,
            r#"some(["gone"])"#,
        ),
        ("string? = none", r#"some("deck-39")"#, r#"some("gone")"#),
    ] {
        let source = format!(
            r#"component App:
  state selected: {kind}
  state asked = 0
  action choose:
    selected = {last}
  action lose:
    selected = {none}
  action ask:
    asked = asked + 1
  view:
    list virtualized=true bind=selected delete=ask height=100 estimated-item-height=20 testId="rows":
      for i in range(40) key=`deck-${{i}}`:
        button `Deck ${{i}}` height=20
"#
        );
        let mut links = crate::DYNAMIC;
        links.native = Some(&crate::native_tables::NativeTables::UIKIT_TEST);
        let space = Constraints::new(120 * 64, 160 * 64);
        let mut s = boot_selected(&plan(&source), 1, space, "/", 0., links).unwrap();
        let list = s.target("rows").unwrap();
        for (action, deletes) in [(None, false), (Some(0), true), (Some(1), false)] {
            if let Some(action) = action {
                s.action(ActionsId(action), &[]).unwrap();
            }
            let selected = crate::vocab::PropId::AccessibilitySelected as u16;
            let said = s.reader().get(list).unwrap().properties.flag(selected);
            assert_eq!(said, Some(deletes), "{kind}");
            assert_eq!(s.deletes_selection(list, keys::DELETE), Some(deletes));
            assert_eq!(s.deletes_selection(list, keys::EXTEND), None);
        }
    }
}

/// The clicks do what AppKit's table with `allowsMultipleSelection = false` does.
#[test]
fn one_optional_key_selects_one_row() {
    let source = r#"component App:
  state destination: string? = some("gone")
  state decks = range(40).map(i => i == 1 ? "A" : i == 2 ? "B" : i == 3 ? "C" : `deck-${i}`)
  state opened = ""
  derive chosen = destination ?? "-"
  action open(id: string):
    opened = id
  action insert:
    decks = ["new"].concat(decks)
  action drop:
    decks = decks.filter(id => id != "B")
  action clear:
    destination = none
  action point(id: string):
    destination = some(id)
  view:
    list virtualized=true bind=destination height=100 estimated-item-height=20 testId="decks":
      for id in decks key=id:
        button id press=open(id) testId=id height=20
"#;
    let mut s = selection_session(source);
    let check = |s: &Session, key: &str| {
        assert_eq!(s.derive(DerivesId(0)), Some(&Value::str(key)));
        for row in ["A", "B", "C"].iter().filter(|id| s.target(id).is_some()) {
            let props = s.reader().get(s.target(row).unwrap()).unwrap().properties;
            let selected = props.flag(crate::vocab::PropId::AccessibilitySelected as u16);
            assert_eq!(selected, Some(*row == key), "{row} while {key}");
        }
    };
    // In the order of the source.
    let [insert, drop, clear, point] = [1, 2, 3, 4].map(ActionsId);
    let act = |s: &mut Session, id: ActionsId, args: &[Value]| {
        s.action(id, args).unwrap();
    };
    let (shift, command) = (1, 8);
    // A key that names no row selects nothing.
    check(&s, "-");
    for (row, flags, chosen) in [
        ("A", 0, "A"),
        ("B", 0, "B"),
        ("B", 0, "B"),
        ("C", shift, "C"),
        ("A", command, "A"),
        ("A", command, "-"),
        ("B", 0, "B"),
    ] {
        select_row(&mut s, row, flags);
        check(&s, chosen);
    }
    act(&mut s, insert, &[]);
    check(&s, "B");
    let list = s.target("decks").unwrap();
    settle(&mut s, list, 600.);
    assert!(s.target("B").is_none());
    act(&mut s, insert, &[]);
    check(&s, "B");
    act(&mut s, drop, &[]);
    check(&s, "-");
    settle(&mut s, list, 0.);
    act(&mut s, point, &[Value::str("C")]);
    check(&s, "C");
    act(&mut s, point, &[Value::str("nobody")]);
    check(&s, "-");
    let a = s.target("A").unwrap();
    s.set_row_selected(a, true, None).unwrap().unwrap();
    check(&s, "A");
    act(&mut s, clear, &[]);
    check(&s, "-");
    assert_eq!(
        s.slot(SlotsId(2)),
        Some(&Value::str("")),
        "a row was opened"
    );
}

fn selection_session(source: &str) -> Session {
    crate::boot(&plan(source), 1, Constraints::new(120 * 64, 160 * 64)).unwrap()
}

fn select_row(s: &mut Session, key: &str, flags: u8) {
    s.dispatch_press_at(s.target(key).unwrap(), None, &|_| {
        mouse_record(flags, 0., 0., 1., [0.; 2])
    })
    .unwrap();
}

#[test]
fn selection_when_a_list_appears() {
    let mut s = selection_session(
        r#"component App:
  state selected: number[] = [2, 7, 0, 0]
  state show = false
  action reveal:
    show = true
  view:
    column:
      if show:
        list virtualized=true bind=selected height=120:
          for i in [0, 1, 2] key=i:
            button "Open" testId=`row-${i}` height=40
"#,
    );
    s.action(ActionsId(0), &[]).unwrap();
    assert_eq!(
        s.slot(SlotsId(0)),
        Some(&Value::list(vec![Value::Number(0.), Value::Number(2.)]))
    );
    let row = s.reader().get(s.target("row-2").unwrap()).unwrap();
    assert_eq!(
        row.properties
            .flag(crate::vocab::PropId::AccessibilitySelected as u16),
        Some(true)
    );
}

#[test]
fn selection_follows_the_new_match_payload_with_or_without_a_root_read() {
    let source = r#"component App:
  state selected: number[] = [0, 2]
  state data: number[]? = some([0, 1, 2])
  state last = 4
  action update:
    data = some([1, 0])
    last = 5
  action replaceTail:
    last = 6
  view:
    column:
      match data:
        case some(items):
          list virtualized=true bind=selected height=120:
            for i in items key=i:
              button "Open" testId=`row-${i}` height=40
        case none:
          text "Empty"
"#;

    for items in ["items", "items.concat([last])"] {
        let mut s = selection_session(&source.replace("in items key", &format!("in {items} key")));
        s.action(ActionsId(0), &[]).unwrap();
        assert_eq!(
            s.slot(SlotsId(0)),
            Some(&Value::list(vec![Value::Number(0.)]))
        );
        assert!(s.target("row-2").is_none());
        if items != "items" {
            s.action(ActionsId(1), &[]).unwrap();
            assert!(s.target("row-6").is_some());
        }
    }
}

const LETTERS: &str = r#"component App:
  state selected: string[2] = []
  state cards = ["A", "B", "C", "D"]
  action remove:
    cards = ["A", "B", "D"]
  action undo:
    cards = ["A", "B", "C", "D"]
  view:
    list virtualized=true bind=selected height=160:
      for card in cards key=card:
        button card testId=card height=40
"#;

#[test]
fn selection_rejects_an_oversized_gesture_without_moving_the_anchor() {
    for init in ["string[2] = []", "string[2]? = some([])"] {
        let mut s = selection_session(&LETTERS.replace("string[2] = []", init));
        select_row(&mut s, "A", 0);
        let before = s.slot(SlotsId(0)).unwrap().clone();
        select_row(&mut s, "D", 1);
        assert_eq!(s.slot(SlotsId(0)), Some(&before));
        select_row(&mut s, "B", 1);
        let pair = Value::list(vec![Value::str("A"), Value::str("B")]);
        let expected = if init.contains('?') {
            Value::some(pair)
        } else {
            pair
        };
        assert_eq!(s.slot(SlotsId(0)), Some(&expected));
        select_row(&mut s, "C", 8);
        assert_eq!(s.slot(SlotsId(0)), Some(&expected));
    }
}

#[test]
fn selection_forgets_a_deleted_anchor() {
    let mut s = selection_session(&LETTERS.replace("string[2]", "string[]"));
    select_row(&mut s, "A", 0);
    select_row(&mut s, "C", 8);
    s.action(ActionsId(0), &[]).unwrap();
    s.action(ActionsId(1), &[]).unwrap();
    // The range starts at the last row that is still selected.
    select_row(&mut s, "B", 1);
    let rows = ["A", "B"].map(Value::str);
    assert_eq!(s.slot(SlotsId(0)), Some(&Value::list(rows.into())));
}

#[test]
fn selection_follows_the_settled_derive_order() {
    let expression = "(selected.length == 2 ? [2, 1, 0] : [0, 1, 2])";
    for (derive, subject) in [
        (format!("  derive rows = {expression}"), "rows"),
        (String::new(), expression),
    ] {
        let mut s = selection_session(&format!(
            r#"component App:
  state selected: number[] = []
{derive}
  action restore:
    selected = [2, 0, 7]
  view:
    list virtualized=true bind=selected height=120:
      for i in {subject} key=i:
        button "Open" testId=`row-${{i}}` height=40
"#
        ));
        s.action(ActionsId(0), &[]).unwrap();
        for id in ["row-0", "row-2"] {
            let row = s.reader().get(s.target(id).unwrap()).unwrap();
            assert_eq!(
                row.properties
                    .flag(crate::vocab::PropId::AccessibilitySelected as u16),
                Some(true),
                "{id}"
            );
        }
        assert_eq!(
            s.slot(SlotsId(0)),
            Some(&Value::list(vec![Value::Number(2.), Value::Number(0.)]))
        );
    }
}

#[test]
fn selection_normalizes_before_the_first_resource_call() {
    struct Restored;
    impl crate::RootSettings for Restored {
        fn load(&self, _: &Plan, _: SlotsId) -> Option<Value> {
            Some(Value::list([2., 7., 0., 0.].map(Value::Number).to_vec()))
        }
        fn save(&self, _: &Plan, _: SlotsId, value: &Value) {
            assert_eq!(
                value,
                &Value::list(vec![Value::Number(0.), Value::Number(2.)])
            );
        }
    }
    let p = plan(
        r#"type Result = { count: number }
component App:
  state selected: number[] = [] persist
  resource summary = read(selected) as shape Result
  view:
    column:
      text summary.count
      list virtualized=true bind=selected height=120:
        for i in [0, 1, 2] key=i:
          button "Open" height=40
"#,
    );
    let mut admitted = Admitted::<true, { u32::MAX }>::new(&p, crate::tests::DYNAMIC).unwrap();
    admitted.set_root_settings(std::sync::Arc::new(Restored));
    let mut s = admitted
        .boot(1, Constraints::new(120 * 64, 160 * 64), "/", 0.)
        .unwrap();
    let calls = s.take_calls();
    let args: Vec<_> = calls
        .iter()
        .map(|c| Value::from_bytes(&c.call.args).unwrap())
        .collect();
    let selected = Value::list(vec![Value::Number(0.), Value::Number(2.)]);
    assert_eq!(s.slot(SlotsId(0)), Some(&selected));
    assert_eq!(args, [Value::list(vec![selected])]);
}

#[test]
fn selection_tracks_a_clock_only_change() {
    let mut s = selection_session(
        r#"component App:
  state selected: number[] = [2]
  view:
    list virtualized=true bind=selected height=120:
      for i in (performanceNow() < 100 ? [0, 1, 2] : [0, 1]) key=i:
        button "Open" testId=`row-${i}` height=40
"#,
    );
    assert!(s.target("row-2").is_some());
    s.advance(101.).unwrap();
    s.settle_intents(ActionIntents::default()).unwrap();
    assert!(s.target("row-2").is_none());
    assert_eq!(s.slot(SlotsId(0)), Some(&Value::list(vec![])));
}

#[test]
fn selection_refuses_a_cycle_without_publishing_it() {
    let mut s = selection_session(
        r#"component App:
  state selected: number[] = []
  derive rows = selected.at(0) == some(0) ? [1, 0] : [0, 1]
  action restore:
    selected = [0, 1]
  view:
    list virtualized=true bind=selected height=120:
      for i in rows key=i:
        button "Open" height=40
"#,
    );
    assert!(s.action(ActionsId(0), &[]).is_err());
    assert_eq!(s.slot(SlotsId(0)), Some(&Value::list(vec![])));
}

#[test]
fn selection_drag_sets_membership_without_opening_the_row() {
    let mut s = selection_session(
        r#"component Cards:
  state selected: number[2]? = none
  state opened = -1
  action open(id: number):
    opened = id
  view:
    list virtualized=true bind=selected height=150:
      for i in range(3) key=i:
        button `Card ${i}` press=open(i) height=40 testId=`row-${i}`
"#,
    );
    for (id, on, expected) in [
        (2, true, &[2.][..]),
        (0, true, &[0., 2.]),
        (0, true, &[0., 2.]),
        (1, true, &[0., 2.]),
        (0, false, &[2.]),
        (0, false, &[2.]),
        (2, false, &[]),
    ] {
        let row = s.target(&format!("row-{id}")).unwrap();
        s.set_row_selected(row, on, None).unwrap().unwrap();
        assert_eq!(
            s.slot(SlotsId(0)),
            Some(&Value::some(Value::list(
                expected.iter().copied().map(Value::Number).collect()
            )))
        );
        assert_eq!(s.slot(SlotsId(1)), Some(&Value::Number(-1.)));
    }
}

/// The bound keys of every mounted list, by the name of its owner.
fn owned(s: &Session) -> Vec<(String, String)> {
    let state = s.state.as_ref().unwrap();
    let mut all: Vec<_> = WindowReader::lists(WindowReader::new(Some(state)))
        .map(|(_, list)| {
            let list_node = s.plan.regions[list.site.region as usize].parent.unwrap();
            let setter = crate::lists::selection(&s.plan, &s.plan.node(list_node)).unwrap();
            let keys = s.plan.action(setter).writes.iter().next().unwrap();
            let context = &list.site.context;
            let (address, value) = context.owner_slot(s.plan.write(keys).slot.0).unwrap();
            let Value::List(keys) = &*value else {
                panic!("{value:?}")
            };
            let keys: Vec<_> = keys.iter().map(|key| key.as_str().unwrap()).collect();
            (address.to_owned(), keys.join(","))
        })
        .collect();
    all.sort();
    all
}

fn keys_of(s: &Session) -> Vec<String> {
    owned(s).into_iter().map(|(_, keys)| keys).collect()
}

const DECKS: &str = r#"routes nav:
  cards "/" ?deck: string = "" Cards
component App:
  action another:
    nav = push(nav, path("cards", deck="second"))
  action back:
    nav = back(nav)
  view:
    main:
      outlet
component Cards(visitId: string, deck: string):
  state selected: string[] = []
  state cards = ["A", "B", "C", "D"]
  action drop:
    cards = ["B", "C", "D"]
  action restore:
    cards = ["C", "B", "A", "D"]
  action pick:
    selected = ["A", "gone", "C"]
  view:
    column:
      button "Pick" press=pick testId=`pick-${visitId}`
      button "Drop" press=drop testId=`drop-${visitId}`
      button "Restore" press=restore testId=`restore-${visitId}`
      list virtualized=true bind=selected height=160:
        for id in cards key=id:
          button id height=40 testId=`${visitId}-${id}`
"#;

fn press(s: &mut Session, name: &str) {
    let target = s
        .target(name)
        .unwrap_or_else(|| panic!("{name} is missing"));
    s.dispatch(target, EventKind::Press, None).unwrap();
}

#[test]
fn each_visit_owns_its_selection_and_its_anchor() {
    // A native navigation root and a plain one.
    let native = "main navigationKey=`${top(nav).id}` width=\"100%\" height=\"100%\":";
    for root in ["main:", native] {
        two_visits(&DECKS.replace("main:", root));
    }
}

fn two_visits(source: &str) {
    let mut s = selection_session(source);
    select_row(&mut s, "0-A", 0);
    s.action(ActionsId(0), &[]).unwrap();
    assert_eq!(keys_of(&s), ["A", ""], "a new visit starts empty");
    select_row(&mut s, "1-B", 0);
    select_row(&mut s, "1-D", 8);
    assert_eq!(keys_of(&s), ["A", "B,D"]);
    // Only the visit whose cards changed drops its key and its anchor.
    press(&mut s, "drop-0");
    assert_eq!(keys_of(&s), ["", "B,D"]);
    press(&mut s, "restore-0");
    select_row(&mut s, "0-A", 0);
    press(&mut s, "restore-1");
    assert_eq!(keys_of(&s), ["A", "B,D"]);
    select_row(&mut s, "1-C", 1);
    assert_eq!(keys_of(&s), ["A", "C,B,A,D"]);
    press(&mut s, "pick-1");
    assert_eq!(keys_of(&s), ["A", "C,A"], "in the order of the rows");
    s.action(ActionsId(1), &[]).unwrap();
    assert_eq!(keys_of(&s), ["A"], "back");
    let row = |s: &Session, name: &str| {
        let row = s.reader().get(s.target(name).unwrap()).unwrap();
        let selected = crate::vocab::PropId::AccessibilitySelected as u16;
        row.properties.flag(selected) == Some(true)
    };
    assert!(row(&s, "0-A") && !row(&s, "0-B"));
    select_row(&mut s, "0-C", 1);
    assert_eq!(
        keys_of(&s),
        ["C,B,A"],
        "Shift-click starts at this visit's anchor"
    );
}

#[test]
fn a_visit_opens_with_its_first_keys_in_the_order_of_its_rows() {
    let source = DECKS.replace(
        "selected: string[] = []",
        r#"selected: string[] = ["D", "gone", "A", "A"]"#,
    );
    let mut s = selection_session(&source);
    assert_eq!(keys_of(&s), ["A,D"]);
    s.action(ActionsId(0), &[]).unwrap();
    assert_eq!(keys_of(&s), ["A,D", "A,D"]);
}

#[test]
fn each_use_of_a_component_owns_its_selection() {
    let deck = r#"component Deck(name: string):
  state selected: string[] = []
  view:
    list virtualized=true bind=selected height=160:
      for id in ["A", "B", "C"] key=id:
        button id height=40 testId=`${name}-${id}`
"#;
    for view in [
        // One use, two uses that share a body, and a use for each row.
        "      Deck(name=\"x\")\n      Deck(name=\"y\")\n",
        "      for name in [\"x\", \"y\"] key=name:\n        Deck(name=name)\n",
        "      if shown:\n        Deck(name=\"x\")\n        Deck(name=\"y\")\n",
    ] {
        let source =
            format!("component App:\n  state shown = true\n  view:\n    column:\n{view}{deck}");
        let mut s = selection_session(&source);
        for (row, flags) in [("x-A", 0), ("y-B", 0), ("x-C", 1), ("y-C", 8)] {
            select_row(&mut s, row, flags);
        }
        let selected = |name: &str| {
            let row = s.reader().get(s.target(name).unwrap()).unwrap();
            let selected = crate::vocab::PropId::AccessibilitySelected as u16;
            row.properties.flag(selected) == Some(true)
        };
        let rows = ["x-A", "x-B", "x-C", "y-A", "y-B", "y-C"].map(selected);
        assert_eq!(rows, [true, true, true, false, true, true], "{view}");
    }
}

/// Scroll until this row is built.
fn show(s: &mut Session, list: SlotId, row: &str) {
    for step in 0..99 {
        if s.target(row).is_some() {
            return;
        }
        settle(s, list, f64::from(step) * 80.);
    }
    panic!("{row} is not built");
}

#[test]
fn a_range_leaves_out_disabled_rows_that_are_not_built() {
    let source = r#"component App:
  state selected: number[60] = []
  state locked = [4, 41]
  action lock(id: number):
    locked = locked.concat([id])
  view:
    list virtualized=true bind=selected height=100 testId="rows":
      for i in range(1000) key=i:
        ROW
"#;
    for row in [
        "button `${i}` disabled=locked.includes(i) height=20 testId=`row-${i}`",
        "button `${i}` inert=locked.includes(i) height=20 testId=`row-${i}`",
    ] {
        let mut s = selection_session(&source.replace("ROW", row));
        let list = s.target("rows").unwrap();
        let keys = |s: &Session| -> Vec<f64> {
            let Some(Value::List(keys)) = s.slot(SlotsId(0)) else {
                panic!("no keys")
            };
            keys.iter().map(|k| k.as_number().unwrap()).collect()
        };
        select_row(&mut s, "row-2", 0);
        show(&mut s, list, "row-45");
        assert!(s.target("row-4").is_none());
        select_row(&mut s, "row-45", 1);
        let wanted = |off: &[u32]| -> Vec<f64> {
            let rows = (2..=45).filter(|i| !off.contains(i));
            rows.map(f64::from).collect()
        };
        assert_eq!(keys(&s), wanted(&[4, 41]), "{row}");
        // The anchor stays when it is locked later. Another selected row drops out.
        for id in [2., 3.] {
            s.action(ActionsId(0), &[Value::Number(id)]).unwrap();
        }
        select_row(&mut s, "row-45", 1);
        assert_eq!(keys(&s), wanted(&[3, 4, 41]), "{row}");
        // Disabled rows do not count toward the bound of sixty keys.
        show(&mut s, list, "row-64");
        select_row(&mut s, "row-64", 1);
        assert_eq!(keys(&s).len(), 60, "{row}");
        show(&mut s, list, "row-65");
        select_row(&mut s, "row-65", 1);
        assert_eq!(keys(&s).len(), 60, "{row}: a longer range changes nothing");
        assert_eq!(keys(&s).last(), Some(&64.), "{row}");
        // An anchor that is not selected any more stays out like another row.
        for (row, flags) in [("row-64", 0), ("row-65", 8), ("row-65", 8)] {
            select_row(&mut s, row, flags);
        }
        s.action(ActionsId(0), &[Value::Number(65.)]).unwrap();
        select_row(&mut s, "row-63", 1);
        assert_eq!(keys(&s), [63., 64.], "{row}");
    }
}

/// Two rows that each own a selection, used at random, against the same component as the root of
/// an app.
#[test]
fn an_owned_selection_does_what_a_root_selection_does() {
    let deck = r#"  state selected: string[4] = ["c", "gone", "a"]
  state cards = ["a", "b", "c", "d", "e"]
  state locked = "b"
  derive rows = selected.length == 2 ? cards.concat(["z"]) : cards
  action rotate:
    cards = cards.slice(1).concat(cards.slice(0, 1))
  action drop:
    cards = cards.slice(1)
  action refill:
    cards = ["e", "a", "b", "c", "d"]
  action pick:
    selected = ["e", "gone", "a"]
  action both:
    selected = ["d", "b"]
    cards = ["b", "c", "d"]
  action clear:
    selected = []
  action lock:
    locked = cards.at(1) ?? ""
  view:
    column:
      text selected.join(",") testId=`keys-${name}`
      button "1" press=rotate testId=`rotate-${name}`
      button "2" press=drop testId=`drop-${name}`
      button "3" press=refill testId=`refill-${name}`
      button "4" press=pick testId=`pick-${name}`
      button "5" press=both testId=`both-${name}`
      button "6" press=clear testId=`clear-${name}`
      button "7" press=lock testId=`lock-${name}`
      list virtualized=true bind=selected height=300:
        for id in rows key=id:
          button id disabled=(locked == id) height=40 testId=`${id}-${name}`
"#;
    let read = |s: &Session, name: &str| {
        let keys = s.target(&format!("keys-{name}")).unwrap();
        let keys = s.reader().get(keys).unwrap().text.try_string().unwrap();
        let rows = ["a", "b", "c", "d", "e", "z"].map(|id| {
            let row = s.target(&format!("{id}-{name}"))?;
            let selected = crate::vocab::PropId::AccessibilitySelected as u16;
            s.reader().get(row).unwrap().properties.flag(selected)
        });
        (keys, rows)
    };
    let (mut many, mut dice) = (BTreeSet::new(), Dice(7));
    for seed in 0..10 {
        // In every other run the rows do not depend on the keys.
        let own = "selected.length == 2 ? cards.concat([\"z\"]) : cards";
        let deck = deck.replace(own, if seed % 2 == 0 { own } else { "cards" });
        let mut pair = selection_session(&format!(
            "component App:\n  view:\n    column:\n      for name in [\"x\", \"y\"] key=name:\n        Deck(name=name)\ncomponent Deck(name: string):\n{deck}"
        ));
        let root = |name| {
            let app = format!("component App:\n{deck}").replace("${name}", name);
            (name, selection_session(&app))
        };
        let mut alone = [root("x"), root("y")];
        for step in 0..60 {
            let (name, one) = &mut alone[dice.below(2)];
            let edits = ["rotate", "drop", "refill", "pick", "both", "clear", "lock"];
            let rows = ["a", "b", "c", "d", "e", "z"];
            let what = match dice.below(3) {
                0 => edits[dice.below(edits.len())],
                _ => rows[dice.below(rows.len())],
            };
            // Six and seven stand for a drag that clears or sets the row.
            let flags = [0, 1, 8, 9, 6, 7][dice.below(6)];
            let press = |s: &mut Session| {
                let Some(target) = s.target(&format!("{what}-{name}")) else {
                    return false;
                };
                if flags / 2 == 3 {
                    return matches!(s.set_row_selected(target, flags == 7, None), Some(Ok(_)));
                }
                let mouse = |_: &_| mouse_record(flags, 0., 0., 1., [0.; 2]);
                s.dispatch_press_at(target, None, &mouse).is_ok()
            };
            assert_eq!(press(one), press(&mut pair), "{seed} {step} {what}");
            for (name, one) in &alone {
                let state = read(one, name);
                assert_eq!(
                    state,
                    read(&pair, name),
                    "{seed} {step} {what} {flags} {name}"
                );
                many.insert(state.0);
            }
        }
    }
    assert!(many.len() > 30, "only {} selections were seen", many.len());
}

#[test]
fn a_resource_reads_the_ordered_keys_of_its_own_visit() {
    let p = plan(
        r#"type Result = { count: number }
routes nav:
  cards "/" ?deck: string = "" Cards
component App:
  action another:
    nav = push(nav, path("cards", deck="second"))
  view:
    main:
      outlet
component Cards(visitId: string, deck: string):
  state selected: number[] = [2, 7, 0, 0]
  resource summary = read(deck, selected) as shape Result
  view:
    list virtualized=true bind=selected height=120:
      for i in [0, 1, 2] key=i:
        button "Open" height=40 testId=`${visitId}-${i}`
"#,
    );
    let size = Constraints::new(120 * 64, 160 * 64);
    let mut s = boot_selected(&p, 1, size, "/", 0., crate::DYNAMIC).unwrap();
    let asked = |s: &mut Session, deck: &str, keys: &[f64]| {
        let calls = s.take_calls();
        let args = calls
            .iter()
            .map(|c| Value::from_bytes(&c.call.args).unwrap());
        let keys = keys.iter().copied().map(Value::Number).collect();
        let wanted = Value::list(vec![Value::str(deck), Value::list(keys)]);
        assert_eq!(args.collect::<Vec<_>>(), [wanted]);
    };
    asked(&mut s, "", &[0., 2.]);
    s.action(ActionsId(0), &[]).unwrap();
    asked(&mut s, "second", &[0., 2.]);
    for (row, flags, deck, keys) in [
        ("1-1", 8, "second", &[0., 1., 2.][..]),
        ("0-1", 0, "", &[1.]),
        ("0-2", 1, "", &[1., 2.]),
    ] {
        select_row(&mut s, row, flags);
        asked(&mut s, deck, keys);
    }
}

const SHELF: &str = r#"component App:
  state selected = [2, 4].map(i => `${i}`)
  state items = range(100).map(i => `${i}`)
  action set(ids: string[]):
    selected = ids
  action move(keys: string[], before: string?):
    let rest = items.filter(id => !keys.includes(id))
    let at = match before { case some(id) => rest.indexOf(id), case none => rest.length }
    items = rest.slice(0, at).concat(keys).concat(rest.slice(at, rest.length))
  view:
    column:
      list virtualized=true bind=selected reorderdrop=move height=100 estimated-item-height=20 testId="shelf":
        for id in items key=id:
          text id height=20 testId=id
      list virtualized=true reorderdrop=move height=40 testId="done":
        for id in ["x", "y"] key=id:
          text id height=20
"#;

/// A drop of the row `item`, which is written as the moved rows and the row that follows them.
fn drop_of(s: &Session, lists: [SlotId; 2], item: &str, before: Option<&str>) -> Option<String> {
    let several = s.drops_several(lists[1]);
    let ident = |key: &str| format!("s:{key}");
    let before = before.map(ident);
    let (rows, before) = s.reorder_drop(
        lists[0],
        lists[1],
        &ident(item),
        before.as_deref(),
        several,
        false,
    )?;
    let rows: Vec<_> = rows.iter().map(|key| &key[2..]).collect();
    let before = before.as_deref().map_or("end", |key| &key[2..]);
    Some(format!("{} | {before}", rows.join(" ")))
}

#[test]
fn a_drop_moves_the_selected_rows_in_the_order_of_the_list() {
    for (selected, item, before, moved) in [
        // Rows apart come together, whichever of them is held.
        (&["2", "4"][..], "2", Some("1"), Some("2 4 | 1")),
        (&["4", "2"], "4", Some("1"), Some("2 4 | 1")),
        (&["2", "4"], "4", Some("5"), Some("2 4 | 5")),
        // The rows land in front of one that stays.
        (&["2", "4"], "2", Some("4"), Some("2 4 | 5")),
        (&["98", "99"], "98", Some("99"), None),
        // Rows out of the window go along.
        (&["2", "90"], "2", None, Some("2 90 | end")),
        // A row that is not selected moves alone.
        (&["2", "4"], "3", Some("1"), Some("3 | 1")),
        (&[], "3", Some("1"), Some("3 | 1")),
        // Nothing moves.
        (&["2", "3"], "3", Some("4"), None),
        (&["2", "3"], "3", Some("2"), None),
        (&["2"], "2", Some("3"), None),
        (&["2"], "2", Some("gone"), None),
        (&["2"], "gone", Some("2"), None),
    ] {
        let mut s = selection_session(SHELF);
        let shelf = s.target("shelf").unwrap();
        let ids = selected.iter().map(|&id| Value::str(id)).collect();
        s.action(ActionsId(0), &[Value::list(ids)]).unwrap();
        let drop = drop_of(&s, [shelf; 2], item, before);
        assert_eq!(drop.as_deref(), moved, "{selected:?}: {item} to {before:?}");
        // An action that takes the key of one row gets one row.
        let one = s.reorder_drop(shelf, shelf, &format!("s:{item}"), None, false, false);
        assert!(one.is_none_or(|(rows, _)| rows == [format!("s:{item}")]));
    }
    let s = selection_session(SHELF);
    let [shelf, done] = ["shelf", "done"].map(|list| s.target(list).unwrap());
    let drop = |item, before| drop_of(&s, [shelf, done], item, before);
    assert_eq!(drop("4", Some("y")).as_deref(), Some("2 4 | y"));
    assert_eq!(drop("4", None).as_deref(), Some("2 4 | end"));
    assert_eq!(drop("4", Some("3")), None);
    assert_eq!(drop_of(&s, [shelf; 2], "x", None), None);
    // A list whose own action takes one key gives one row away.
    let one = SHELF
        .replacen("reorderdrop=move", "reorderdrop=one", 1)
        .replace(
            "  view:",
            "  action one(key: string, before: string?):\n    selected = [key]\n  view:",
        );
    let s = selection_session(&one);
    let lists = ["shelf", "done"].map(|list| s.target(list).unwrap());
    assert_eq!(drop_of(&s, lists, "4", Some("y")).as_deref(), Some("4 | y"));
}

#[test]
fn a_dropped_selection_leaves_the_held_row_where_it_was_dropped() {
    let mut s = selection_session(SHELF);
    let shelf = s.target("shelf").unwrap();
    let ids = ["1", "2", "52"].map(Value::str);
    s.action(ActionsId(0), &[Value::list(ids.to_vec())])
        .unwrap();
    settle(&mut s, shelf, 960.);
    let place = |s: &Session| {
        let list = s.list(shelf).unwrap();
        let index = list.index.borrow();
        let row = index.position("s:52").unwrap();
        (
            row,
            index.prefix(row).unwrap() - s.window_position(shelf).unwrap().0,
        )
    };
    assert_eq!(place(&s), (52, 80.));
    // Two rows above the window join the held one in front of the row that follows it.
    let (rows, before) = s
        .reorder_drop(shelf, shelf, "s:52", Some("s:53"), true, false)
        .unwrap();
    assert_eq!((rows.len(), before.as_deref()), (3, Some("s:53")));
    s.list_remember_reorder_drop(shelf, rows.into_iter().collect());
    let ids = Value::list(ids.to_vec());
    s.action(ActionsId(1), &[ids, Value::some(Value::str("53"))])
        .unwrap();
    assert_eq!(place(&s), (52, 80.));
}

#[test]
fn list_menu_freezes_keys_and_refuses_a_missing_member() {
    let mut s = selection_session(
        r#"component App:
  state cards = ["A", "B", "C", "D"]
  state selected: string[] = ["C", "A", "B"]
  state saved = ""
  action archive(e: ListActionEvent):
    saved = e.keys.join(",")
  action remove:
    cards = ["A", "C", "D"]
  view:
    column:
      column id="actions" role="menu" popover="auto":
        button "Archive" id="archive" press=archive -exact-menu="edit" testId="save"
      list id="words" virtualized=true bind=selected contextPopover="actions" height=100 estimated-item-height=20 testId="words":
        for card in cards key=card:
          row testId=card height=20:
            text card
"#,
    );
    let open = |s: &mut Session, name| {
        s.dispatch_at_args(s.target(name).unwrap(), EventKind::Contextmenu, &[], None)
            .unwrap();
    };
    open(&mut s, "D");
    press(&mut s, "save");
    assert_eq!(s.slot(SlotsId(2)), Some(&Value::str("D")));
    open(&mut s, "B");
    select_row(&mut s, "D", 0);
    press(&mut s, "save");
    assert_eq!(s.slot(SlotsId(2)), Some(&Value::str("A,B,C")));
    open(&mut s, "words");
    select_row(&mut s, "B", 0);
    press(&mut s, "save");
    assert_eq!(s.slot(SlotsId(2)), Some(&Value::str("D")));
    open(&mut s, "words");
    s.action(ActionsId(1), &[]).unwrap();
    assert!(s
        .dispatch(s.target("save").unwrap(), EventKind::Press, None)
        .is_err());
    assert_eq!(s.slot(SlotsId(2)), Some(&Value::str("D")));
}

const LIST_MENU: &str = r#"component App:
  state cards = ["A", "B", "C", "D"]
  state selected: string[] = []
  state saved = ""
  state shown = true
  state locked = ""
  action archive(e: ListActionEvent):
    saved = `${saved} ${e.keys.join(",")}`
  action hide:
    shown = false
  action show:
    shown = true
  action lock:
    locked = "B"
  action shuffle:
    selected = ["D", "gone", "B"]
  view:
    column:
      column id="actions" role="menu" popover="auto":
        button "Archive" press=archive testId="archive"
      if shown:
        list id="words" virtualized=true bind=selected contextPopover="actions" height=100 estimated-item-height=20 testId="words":
          for card in cards key=card:
            row testId=card height=20 disabled=(card == locked):
              text card
"#;

fn open_menu(s: &mut Session, name: &str) {
    s.dispatch_at_args(s.target(name).unwrap(), EventKind::Contextmenu, &[], None)
        .unwrap();
}

/// What the menu's press saved, or `None` for a refused one.
fn press_menu(s: &mut Session) -> Option<String> {
    let button = s.target("archive").unwrap();
    match s.dispatch(button, EventKind::Press, None) {
        Err(ActionError::Event(EventError::UnknownTarget(_))) => return None,
        pressed => pressed.unwrap(),
    };
    Some(s.slot(SlotsId(2))?.as_str()?.to_owned())
}

#[test]
fn a_list_menu_refuses_the_keys_of_a_replaced_list() {
    let mut s = selection_session(LIST_MENU);
    select_row(&mut s, "A", 0);
    open_menu(&mut s, "words");
    let old = s.target("words").unwrap();
    s.action(ActionsId(1), &[]).unwrap();
    assert_eq!(press_menu(&mut s), None);
    // Replace the list until one takes the slot of the first.
    let new = (0..100).find_map(|_| {
        s.action(ActionsId(1), &[]).unwrap();
        s.action(ActionsId(2), &[]).unwrap();
        s.target("words").filter(|id| id.slot == old.slot)
    });
    assert_ne!(new.unwrap().generation, old.generation);
    assert_eq!(press_menu(&mut s), None);
    open_menu(&mut s, "words");
    assert_eq!(press_menu(&mut s).as_deref(), Some(" A"));
}

#[test]
fn a_list_menu_refuses_a_row_that_became_disabled() {
    let mut s = selection_session(LIST_MENU);
    select_row(&mut s, "A", 0);
    select_row(&mut s, "B", 1);
    open_menu(&mut s, "words");
    s.action(ActionsId(3), &[]).unwrap();
    assert_eq!(press_menu(&mut s), None);
    open_menu(&mut s, "C");
    assert_eq!(press_menu(&mut s).as_deref(), Some(" C"));
}

#[test]
fn a_list_menu_without_a_selection_drops_the_keys_of_the_last_one() {
    let mut s = selection_session(LIST_MENU);
    assert_eq!(press_menu(&mut s), None);
    open_menu(&mut s, "C");
    open_menu(&mut s, "words");
    assert_eq!(press_menu(&mut s), None);
    // The list and its rows give the same keys in the same order.
    s.action(ActionsId(4), &[]).unwrap();
    open_menu(&mut s, "words");
    assert_eq!(press_menu(&mut s).as_deref(), Some(" B,D"));
    open_menu(&mut s, "D");
    assert_eq!(press_menu(&mut s).as_deref(), Some(" B,D B,D"));
}

#[test]
fn selection_follows_a_resource_field_in_a_root_list() {
    let mut s = selection_session(
        r#"type Catalog = {
  items: string[],
}
component App:
  state selected: string[] = []
  resource stock = read() as shape Catalog
  view:
    list virtualized=true bind=selected height=120:
      for item in stock.items key=item:
        button item testId=item height=40
"#,
    );
    let items = |keys: &[&str]| Value::list(keys.iter().map(|k| Value::str(k)).collect());
    let send = |s: &mut Session, keys: &[&str]| {
        s.overlay_resources(vec![(0, Value::record(vec![items(keys)]))])
            .unwrap();
    };
    send(&mut s, &["A", "B", "C"]);
    select_row(&mut s, "A", 0);
    select_row(&mut s, "C", 8);
    assert_eq!(s.slot(SlotsId(0)), Some(&items(&["A", "C"])));
    send(&mut s, &["C", "B", "A"]);
    assert_eq!(s.slot(SlotsId(0)), Some(&items(&["C", "A"])));
    send(&mut s, &["C", "B"]);
    assert_eq!(s.slot(SlotsId(0)), Some(&items(&["C"])));
}
