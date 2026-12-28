//! `delete=` on a list with `bind=`: the Delete command for its selected rows (LLP 1258.001).
use exact_plan::EventKind::{Delete, Press};

const CARDS: &str = r#"component App:
  state cards = ["A", "B", "C"]
  state selected: string[8] = []
  state swiped = ""
  action ask:
    showModal("confirm")
  action swipe(id: string):
    swiped = id
  action remove:
    cards = cards.filter(c => !selected.includes(c))
  view:
    column:
      list virtualized=true bind=selected delete=ask height=96 estimated-item-height=48:
        for id in cards key=id:
          button id height=48
      dialog id="confirm" role="alertdialog" aria-label="Delete the cards?":
        text `${selected.length} cards`
        button "Delete" press=remove destructive=true commandfor="confirm" command="close"
        button "Cancel" commandfor="confirm" command="close"
"#;

fn handles(source: &str, event: exact_plan::EventKind) -> usize {
    let plan = contract::compile(source).unwrap_or_else(|e| panic!("{e}\n{source}"));
    let count = plan.handlers.iter().filter(|h| h.event == event).count();
    count
}

#[test]
fn a_bound_list_takes_delete_for_each_kind_of_state() {
    for (keys, selected) in [
        ("string[8] = []", "selected.length"),
        ("string[8]? = some([])", "0"),
        ("string? = none", "0"),
    ] {
        let source = CARDS
            .replace("string[8] = []", keys)
            .replace("selected.length", selected)
            .replace("cards.filter(c => !selected.includes(c))", "[]");
        assert_eq!(handles(&source, Delete), 1, "{keys}");
        // The two buttons of the alert. No row became a swipe.
        assert_eq!(
            handles(&source, Press),
            handles(&source.replace(" delete=ask", ""), Press)
        );
    }
}

#[test]
fn a_swipe_of_a_row_stays_beside_the_delete_of_its_list() {
    let row = "          button id height=48\n";
    let swipe = "          row delete=swipe(id) height=48:\n            text id\n";
    let source = CARDS.replace(row, swipe);
    assert_eq!(handles(&source, Delete), 1);
    assert_eq!(handles(&source, Press), handles(CARDS, Press) + 1);
}

#[test]
fn a_list_that_is_a_row_keeps_its_swipe() {
    let source = "component App:\n  state gone = false\n  action remove:\n    gone = true\n  view:\n    list listStyle=\"grouped\":\n      section:\n        list delete=remove:\n          text \"Inner\"\n";
    assert_eq!((handles(source, Delete), handles(source, Press)), (0, 1));
}

#[test]
fn delete_on_a_list_without_a_selection_names_the_missing_bind() {
    let event = "action ask(e: ListActionEvent):";
    for (from, to, says) in [
        (" bind=selected", "", "this list has no `bind`"),
        ("action ask:", event, "ListActionEvent"),
        (
            "delete=ask",
            "delete=ask aria-selected=false",
            "Remove `aria-selected`",
        ),
    ] {
        let source = CARDS.replacen(from, to, 1);
        assert_ne!(source, CARDS);
        let error = contract::compile(&source).unwrap_err().to_string();
        assert!(error.contains(says), "{to}: {error}");
    }
}
