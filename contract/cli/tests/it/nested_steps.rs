//! Where a list that is read again for each item passes the list-step limit.

use super::diagnostics::App;

/// The list-step warnings of an app that keeps `active` changes, those that no other replaces.
fn said(folder: &str, functions: &str, active: &str) -> Vec<String> {
    let app = App::new(folder);
    let path = app.write(
        "app.contract",
        &format!(
            r#"type Change = {{ id: string, replaces: string }}
{functions}
component App:
  state changes: Change[] = []
  derive ids = changes.map(c => c.replaces)
  derive active = {active}
  action add:
    changes = changes.concat([Change(id="b", replaces="a")])
  view:
    column:
      button "Add" press=add
      text `${{active.length}}`
"#
        ),
    );
    let report = contract::check_path(&path);
    assert!(report.ok, "{:?}", report.diagnostics);
    let found = report.diagnostics.into_iter().map(|d| d.error);
    let bounds = found.filter(|e| e.id == "lower-termination-bound");
    bounds.map(|e| e.message).collect()
}

#[test]
fn a_lookup_for_each_item_is_named_with_the_rows_it_takes_and_a_repair_that_works() {
    let nested = said(
        "nested-steps",
        "",
        "changes.filter(c => !ids.includes(c.id))",
    );
    let [message] = &nested[..] else {
        panic!("{nested:?}");
    };
    // 255 * 255 + 255 steps are within the limit of 65,536.
    assert!(
        message.contains(" at about 250 rows of `changes`"),
        "{message}"
    );
    assert!(
        message.contains("The first to get there is app.contract:6:3 derive `active`. It goes through a list again"),
        "{message}"
    );
    let repaired = said(
        "nested-steps-repaired",
        "fn without(rows: Change[], ids: string) -> Change[] = rows.filter(r => !ids.includes(`|${r.id}|`))",
        r#"without(changes, `|${ids.join("|")}|`)"#,
    );
    let [message] = &repaired[..] else {
        panic!("{repaired:?}");
    };
    assert!(!message.contains("again for each item"), "{message}");
}
