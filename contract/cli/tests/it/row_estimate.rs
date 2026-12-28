//! A virtualized list takes its estimate from its row template when the author gives none (LLP 1277 D2).
use exact_kernel_style::PropId;
use exact_plan::{BindingKind, Value};

fn estimate(list: &str, row: &str) -> Option<f64> {
    let source = format!(
        r#"style Tall
  height=64
style Least
  min-height=56
component App:
  state ids = ["a", "b"]
  state big = false
  view:
    list virtualized=true {list}:
      for id in ids key=id:
        {row}
component Card(id: string):
  view:
    button id class=Tall
"#
    );
    let plan = contract::compile(&source).unwrap_or_else(|e| panic!("{e}\n{source}"));
    let mut estimates = plan
        .bindings
        .iter()
        .filter(|b| b.kind == BindingKind::Prop && b.id == PropId::EstimatedItemHeight as u16)
        .map(|b| match exact_core_plan::literal_value(&plan, &b) {
            Some(Value::Number(n)) => n,
            other => panic!("the estimate is {other:?}"),
        });
    let estimate = estimates.next();
    assert_eq!(estimates.next(), None, "{source}");
    estimate
}

#[test]
fn a_row_template_gives_its_list_an_estimate() {
    for (row, expected) in [
        ("button id height=48", Some(48.)),
        ("button id min-height=44", Some(44.)),
        ("button id height=40 min-height=44", Some(44.)),
        ("button id height=90 max-height=50", Some(50.)),
        ("button id height=33.3", Some(33.296875)),
        ("button id class=Tall", Some(64.)),
        ("button id class=Tall height=30", Some(30.)),
        ("button id class=Least height=(big ? 90 : 60)", Some(56.)),
        ("Card(id)", Some(64.)),
        // Neither length is a number of points.
        ("button id height=(big ? 90 : 60)", None),
        ("button id class=Tall height=(big ? 90 : 60)", None),
        ("button id height=\"50%\"", None),
        ("button id height=0", None),
        ("button id", None),
    ] {
        assert_eq!(estimate("height=200", row), expected, "{row}");
    }
}

#[test]
fn an_authored_or_sectioned_estimate_stands() {
    let row = "button id height=48";
    let authored = "height=200 estimated-item-height=20";
    assert_eq!(estimate(authored, row), Some(20.));
    let sections = "section:\n          button id";
    let grouped = "height=200 listStyle=\"inset-grouped\"";
    assert_eq!(estimate(grouped, sections), Some(512.));
    assert_eq!(estimate("height=200 class=Tall", row), Some(48.));
    let rail = "display=\"flex\" width=200 height=48";
    assert_eq!(estimate(rail, "button id width=80 height=48"), None);
}
