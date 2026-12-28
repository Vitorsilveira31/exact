//! Termination of an app with an `outlet`, whose visits have no limit.
use super::*;

/// A bound that the author can set still fails the run.
#[test]
fn an_outlet_leaves_termination_not_proven_and_the_run_passes() {
    let app = Copy::of("tests/apps/outlet", "termination-outlet");
    let receipt = run(&app.0, &["verify", "--depth", "1"]);
    let claim = fact(&receipt, "termination");
    assert_eq!(claim["verdict"], "not-proven", "{claim}");
    assert!(claim["reason"].as_str().unwrap().contains("keeps every visit"), "{claim}");
    assert_eq!((&receipt["exit_code"], &receipt["findings"]), (&0.into(), &Value::Array(vec![])));
    let verdict = "verified (hostless): 6 held, 0 false, 0 unknown, 1 not proven";
    assert_eq!(receipt["result"]["verdict"], verdict);

    let (file, loops) = (app.0.join("app.contract"), "for v in stack(nav) key=v.id:");
    let source = std::fs::read_to_string(&file).unwrap();
    let own = format!("      {loops}\n        text v.name\n      outlet\n");
    std::fs::write(&file, source.replacen("      outlet\n", &own, 1)).unwrap();
    let receipt = run(&app.0, &["verify", "--depth", "1"]);
    assert_eq!(fact(&receipt, "termination")["verdict"], "unknown", "{receipt}");
    assert_eq!(receipt["exit_code"], 1);
}
