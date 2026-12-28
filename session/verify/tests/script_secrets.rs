//! The walk gives `exact:secrets` an empty store, so its replies depend only on the call
//! (LLP 1172.009.000 D6).
use exact_session::cli::{AppBuilder, TypeScriptInput};
use exact_session_verify::{verify, Options};

const SCRIPT: &str = r#"import { read, write } from "exact:secrets";
export const grants = "secret.keep totp.entries";
async function add() {
  const kept = await read("totp.entries");
  await write("totp.entries", "[]");
  return kept === null ? "empty" : "kept";
}
export { add };"#;

const APP: &str = r#"component App:
  state shown = ""
  mutation reply as shape string then land
  action land:
    shown = reply ?? ""
  action start:
    send reply = add()
  view:
    column:
      button "Add" press=start testId="add"
      if failed(reply):
        text "Could not keep" testId="failed"
  always "nothing is read as empty":
    expect shown != "empty"
"#;

fn compile(_: TypeScriptInput) -> Result<Vec<u8>, String> {
    use exact_js_ibex_compile::{compile_bundle, BundleInput};
    let range = SCRIPT.rfind("export {").unwrap()..SCRIPT.len();
    let names = [("add".into(), "add".into())];
    let bundle = BundleInput::admit(SCRIPT, range.clone(), &names).unwrap().with_secrets();
    let module = compile_bundle("app.ts", &bundle, Some(range)).unwrap();
    Ok(module.with_secret_grants(&["secret.keep totp.entries".into()]).bytes)
}

#[test]
fn a_walk_calls_a_module_that_keeps_secrets() {
    let dir = tempfile::tempdir().unwrap();
    std::fs::write(dir.path().join("app.contract"), APP).unwrap();
    std::fs::write(dir.path().join("app.ts"), SCRIPT).unwrap();
    let build = AppBuilder { typescript: compile, rust: |_, _| Ok(None), web: |_| false };
    let options = Options { depth: 2, build: Some(build), ..Options::default() };
    let receipt = verify(dir.path(), &options, exact_session::built_carrier(), None)
        .map_err(|e| format!("{e:?}"))
        .unwrap();
    let receipt = serde_json::to_value(&receipt).unwrap();
    let read = &receipt["properties"][0];
    assert_eq!(read["fact"], "nothing is read as empty", "{receipt}");
    assert_eq!(read["verdict"], "false", "{receipt}");
}
