//! The walk withholds the reply to a request from `app.ts` as it does a Contract source's.
use exact_session::cli::{AppBuilder, TypeScriptInput};
use exact_session_verify::{verify, Options};
use serde_json::Value;

const SCRIPT: &str = r#"import { fetch } from "exact:http";
function load() {
  try { return fetch("https://api.example.test/item"); } catch { return "caught"; }
}
export { load };"#;

fn compile(input: TypeScriptInput) -> Result<Vec<u8>, String> {
    use exact_js_ibex_compile::{compile_bundle, BundleInput};
    let script = &std::fs::read_to_string(input.app.join("app.ts")).unwrap();
    let range = script.rfind("export {").unwrap()..script.len();
    let names = [("load".into(), "load".into())];
    let bundle = BundleInput::admit(script, range.clone(), &names).unwrap().with_http();
    let module = compile_bundle("app.ts", &bundle, Some(range)).unwrap();
    let grants = ["net.fetch https://api.example.test", "fs.read app:/tmp"].map(String::from);
    Ok(module.with_fetch_grants(&grants).bytes)
}

/// The `requests` claim for an app that sends `reply` and `saved` from the same function.
fn requests(views: &str) -> Value {
    requests_from(SCRIPT, views)
}

fn requests_from(script: &str, views: &str) -> Value {
    let dir = tempfile::tempdir().unwrap();
    let app = format!(
        r#"component App:
  mutation saved as shape string
  mutation reply as shape string
  action save:
    send saved = load()
  action start:
    send reply = load()
  view:
    column:
      button "Save" press=save testId="save"
      button "Read" press=start testId="read"
{views}"#
    );
    std::fs::write(dir.path().join("app.contract"), app).unwrap();
    std::fs::write(dir.path().join("app.ts"), script).unwrap();
    let build = AppBuilder { typescript: compile, rust: |_, _| Ok(None), web: |_| false };
    let options = Options { depth: 2, build: Some(build), ..Options::default() };
    let receipt = verify(dir.path(), &options, exact_session::built_carrier(), None)
        .map_err(|e| format!("{e:?}"))
        .unwrap();
    let receipt = serde_json::to_value(&receipt).unwrap();
    let claims = receipt["claims"].as_array().unwrap();
    claims.iter().find(|claim| claim["fact"] == "requests").unwrap().clone()
}

const SAVED: &str =
    "      if failed(saved):\n        text \"Could not save\" testId=\"save-failed\"\n";

#[test]
fn a_waiting_send_needs_a_failure_view() {
    let shown = requests(&format!(
        "{SAVED}      if failed(reply):\n        text \"Could not read\" testId=\"read-failed\"\n"
    ));
    assert_eq!(shown["verdict"], "held", "{shown}");
    // Nothing on screen shows that `reply` waits, yet its failures are still delivered.
    let missing = requests(SAVED);
    assert_eq!(missing["verdict"], "unknown", "{missing}");
    // Sending a file waits the same way, without the file.
    let upload = r#"/item", { method: "PUT", exactBodyFrom: "app:/tmp/a" }).status + "";"#;
    let missing = requests_from(&SCRIPT.replace(r#"/item");"#, upload), SAVED);
    assert_eq!(missing["verdict"], "unknown", "{missing}");
}

#[test]
fn a_failure_hidden_while_another_send_waits_replays() {
    let hidden = requests(&format!(
        "{SAVED}      if failed(reply):\n        if !pending(saved):\n          text \"Could not read\" testId=\"read-failed\"\n"
    ));
    assert_eq!(hidden["verdict"], "false", "{hidden}");
    let inputs = hidden["counterexample"]["inputs"].to_string();
    assert!(inputs.contains("press save") && inputs.contains("press read"), "{hidden}");
}
