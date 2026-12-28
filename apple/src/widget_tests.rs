use super::*;
use crate::tests::{presented, Measured};

#[test]
fn a_ticking_time_names_its_instant_and_a_fixed_one_does_not() {
    let source = r#"component App:
  view:
    column:
      time datetime=1700000300000 format="countdown"
      time datetime=1700000300000 format="timer"
      time datetime=1700000300000 format="relative"
      time datetime=1700000300000 format="date-medium"
      time datetime=1700000300000
      text "Plain"
"#;
    let plan = contract::compile(source).unwrap().encode();
    let mut session =
        Session::boot::<false>(&plan, 905, 390., 700., 17., Box::new(Measured)).unwrap();
    assert!(session.open("/"), "{}", session.error);
    let shown = presented(&mut session);
    let texts = shown.texts.iter().map(|row| row.node);
    let raw = std::ptr::from_mut(&mut session).cast();
    let mut read = Vec::new();
    for node in texts {
        let mut instant = 0.;
        let kind = unsafe { exact_widget_time(raw, node, &raw mut instant) };
        read.push((kind, instant));
    }
    let instant = 1_700_000_300_000.;
    assert_eq!(
        read,
        [
            (3, instant),
            (2, instant),
            (1, instant),
            (0, instant),
            (0, instant),
            (0, 0.)
        ]
    );
}

/// Whether each text settles in the slot, and what the slot then holds.
fn settled(slot: &str, texts: &[&str]) -> Vec<(bool, String)> {
    let source = format!(
        "type Props = {{ title: string, at: number? }}\ncomponent App:\n  state {slot} = Props(title=\"Preview\", at=none)\n  view:\n    text {slot}.title\n"
    );
    let plan = contract::compile(&source).unwrap().encode();
    let mut session =
        Session::boot::<false>(&plan, 906, 390., 700., 17., Box::new(Measured)).unwrap();
    assert!(session.open("/"), "{}", session.error);
    let raw = std::ptr::from_mut(&mut session).cast();
    let settle = |saved: &&str| {
        let settled = unsafe { exact_widget_settle(raw, saved.as_ptr(), saved.len()) };
        let value = session.engine().unwrap().engine.slot_by_name(slot);
        (settled, format!("{value:?}"))
    };
    texts.iter().map(settle).collect()
}

#[test]
fn saved_props_replace_the_preview_and_others_do_not() {
    let tea = r#"["{title:s,at:?n,}",["Tea",3]]"#;
    let all = settled(
        "snapshot_props",
        &[tea, r#"["{title:s,}",["Milk"]]"#, "", "[1"],
    );
    assert!(all[0].0 && all[0].1.contains("Tea"), "{all:?}");
    for other in &all[1..] {
        assert_eq!(*other, (false, all[0].1.clone()));
    }
}

#[test]
fn a_choice_that_the_app_does_not_offer_leaves_the_default() {
    // An enum's default can be any member, and a `string` field takes what the menu offers.
    let source = r#"type Choices = { rows: enum<"one", "two">, unit: string }
component App:
  state snapshot_configuration = Choices(rows="two", unit="°C")
  view:
    text `${snapshot_configuration.rows} ${snapshot_configuration.unit}`
"#;
    let plan = contract::compile(source).unwrap().encode();
    for (choices, shown) in [
        ("unit\0°F\0rows\0one", ["one", "°F"]),
        ("rows\0three\0unit\0°F", ["two", "°F"]),
        ("rows\0one", ["one", "°C"]),
        ("gone\0one\0rows", ["two", "°C"]),
    ] {
        let mut session =
            Session::boot::<false>(&plan, 907, 390., 700., 17., Box::new(Measured)).unwrap();
        assert!(session.open("/"), "{}", session.error);
        let raw = std::ptr::from_mut(&mut session).cast();
        assert!(unsafe { exact_widget_choose(raw, choices.as_ptr(), choices.len()) });
        let engine = &session.engine().unwrap().engine;
        let value = engine.slot_by_name("snapshot_configuration").unwrap();
        let shown = Value::Record(shown.map(Value::str).into_iter().collect());
        assert_eq!(value, &shown, "{choices}");
    }
}

#[test]
fn a_chosen_row_of_the_app_is_its_id_and_none_before() {
    let source = r#"type Choices = { city: string? }
component App:
  state snapshot_configuration = Choices(city=none)
  view:
    text (snapshot_configuration.city ?? "none")
"#;
    let plan = contract::compile(source).unwrap().encode();
    let mut session =
        Session::boot::<false>(&plan, 908, 390., 700., 17., Box::new(Measured)).unwrap();
    assert!(session.open("/"), "{}", session.error);
    let raw = std::ptr::from_mut(&mut session).cast();
    let oslo = Value::some(Value::str("oslo"));
    for (choices, city) in [
        ("city\0oslo", oslo),
        ("land\0no", Value::NONE),
        ("", Value::NONE),
    ] {
        assert!(unsafe { exact_widget_choose(raw, choices.as_ptr(), choices.len()) });
        let engine = &session.engine().unwrap().engine;
        let value = engine.slot_by_name("snapshot_configuration").unwrap();
        assert_eq!(value, &Value::record(vec![city]), "{choices}");
    }
}

/// ActivityKit keeps the fields of a state by name, in any order.
#[test]
fn the_state_of_an_activity_is_its_json() {
    let tea = r#"{"at":3,"title":"Tea"}"#;
    let all = settled(
        "snapshot_state",
        &[tea, r#"{"title":"Milk"}"#, r#"{"title":1,"at":null}"#, "{"],
    );
    assert!(all[0].0 && all[0].1.contains("Tea"), "{all:?}");
    for other in &all[1..] {
        assert_eq!(*other, (false, all[0].1.clone()));
    }
}
