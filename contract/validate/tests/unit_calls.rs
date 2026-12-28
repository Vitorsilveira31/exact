//! A local module's operation without an answer, called as a statement, is sent.

use contract_validate::{validate_plan, BodyVerdict};

#[test]
fn a_bare_call_of_a_local_unit_operation_is_the_send_it_compiles_to() {
    let app = std::env::temp_dir().join(format!("contract-validate-{}", std::process::id()));
    let write = |path: &str, text: &str| {
        let path = app.join(path);
        std::fs::create_dir_all(path.parent().unwrap()).unwrap();
        std::fs::write(&path, text).unwrap();
        path
    };
    write(
        "app.json",
        r#"{"app":{"id":"test.click","name":"Click"},"packages":["local/click"]}"#,
    );
    write(
        "modules/click/module.contract",
        "module:\n  async begin() -> unit\n  async stop() -> unit\n",
    );
    let source = r#"use begin, stop from "local/click"
component App:
  state playing = false
  action play:
    begin()
    playing = true
  action pause:
    if playing:
      stop()
  view:
    column:
      button "Play" press=play
      button "Pause" press=pause
"#;
    let entry = write("app.contract", source);
    let plan = contract::compile_path(&entry).unwrap();
    let mut session = contract::CompileSession::new();
    let (file, expanded) = contract::load_program_for_verification(&mut session, &entry).unwrap();
    let report = validate_plan(&file, &expanded, &plan);
    assert_eq!(report.verdicts.len(), 2, "{report:?}");
    report.require_all_validated().unwrap();

    // A plan that calls another operation is still a mismatch.
    write("app.contract", &source.replace("    begin()", "    stop()"));
    let other = contract::compile_path(&entry).unwrap();
    let report = validate_plan(&file, &expanded, &other);
    assert!(
        report
            .verdicts
            .iter()
            .any(|v| matches!(v, BodyVerdict::Mismatch { body, .. } if body == "action play")),
        "{report:?}"
    );
    std::fs::remove_dir_all(app).unwrap();
}
