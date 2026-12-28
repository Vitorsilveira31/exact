use serde_json::{json, Value};

const APP: &str = r#"component App:
  state count = 3
  action adjust(key: string):
    count = count + 1
  action reset:
    count = 1
  view:
    column:
      column role="spinbutton" tabindex=0 keydown=adjust aria-label="Quantity" aria-valuenow=count aria-actions="reset" testId="qty":
        text `${count}` testId="count"
      button "Zero" id="reset" aria-label="Reset quantity" press=reset
"#;

#[test]
fn verify_and_press_run_an_action_by_its_name() {
    let dir = tempfile::tempdir().unwrap();
    let suite = "test \"reset\":\n  tap \"qty\" action \"Reset quantity\"\n  expect text \"count\" == \"1\"\ntest \"wrong\":\n  tap \"qty\" action \"Zero\"\n";
    for (file, text) in [
        (
            "app.json",
            r#"{"app":{"id":"org.example.qty","name":"Quantity"}}"#,
        ),
        ("app.contract", APP),
        ("app.test.contract", suite),
    ] {
        std::fs::write(dir.path().join(file), text).unwrap();
    }
    let exact = |args: &[&str]| -> Value {
        let mut command = std::process::Command::new(env!("CARGO_BIN_EXE_exact"));
        let output = command.current_dir(dir.path()).args(args).arg("--json");
        serde_json::from_slice(&output.output().unwrap().stdout).unwrap()
    };
    let offers = r#""qty" offers no action "Zero". It offers "Reset quantity""#;
    let tested = exact(&["test"]);
    let rows = &tested["result"]["tests"];
    assert_eq!(rows[0]["failures"], json!([]), "{tested}");
    let failure = rows[1]["failures"][0].as_str().unwrap();
    assert!(failure.contains(offers), "{failure}");
    let verified = exact(&["verify"]);
    let rows = &verified["result"]["properties"];
    assert_eq!(rows[0]["verdict"], "held", "{verified}");
    // The walk leaves a test unknown when it cannot send an input.
    assert_eq!(rows[1]["verdict"], "unknown", "{verified}");
    assert_eq!(rows[1]["obligation"], offers);

    let count = || exact(&["show", "count"])["result"]["texts"].clone();
    exact(&["open", "/"]);
    let wrong = exact(&["press", "qty", "--action", "Zero"]);
    let kept = count();
    let pressed = exact(&["press", "qty", "--action", "Reset quantity"]);
    let reset = count();
    exact(&["close"]);
    assert_eq!(wrong["findings"][0]["id"], "session.refused", "{wrong}");
    let message = wrong["findings"][0]["message"].as_str().unwrap();
    assert!(message.contains(offers), "{message}");
    assert_eq!(kept, json!(["3"]));
    assert_eq!(pressed["verdict"], "pass", "{pressed}");
    assert_eq!(reset, json!(["1"]));
}
