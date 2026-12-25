//! A program compiled for one host, without the arms that `exactPage().platform` never shows there
//! (LLP 1258.003 D4). `cli/tests/table/platform.rs` has the hosts' own findings.

use exact_plan::Plan;

const APP: &str = "app App uses [http(\"https://one.example\"), http(\"https://two.example\")]
type Page = { platform: string }

api demo:
  url \"{env:TEST_API_BASE}\"
  source ping() -> string:
    get \"/ping\"

component App:
  resource page = exactPage() as shape Page
  resource pong = demo.ping()
  view:
    column:
      if page.platform == \"web\":
        text \"Web\"
      else:
        text \"Other\"
";

fn texts(plan: &Plan) -> Vec<&str> {
    let texts = plan.strings.iter();
    texts
        .filter(|text| ["Web", "Other"].contains(text))
        .collect()
}

/// `exact check` for a host compiles twice: here for no host, then its admission for the host.
#[test]
fn a_check_leaves_the_compile_for_its_host_to_the_admission() {
    let source = "type Page = { platform: string }

component App:
  resource page = exactPage() as shape Page
  state all = false
  action toggle:
    all = !all
  view:
    column:
      if page.platform == \"android\":
        input id=\"q\" type=\"search\" aria-label=\"Find\"
        button \"All\" aria-pressed=all aria-controls=\"q\" toolbarPlacement=\"search\" press=toggle
";
    let path = std::path::Path::new("app.contract");
    let mut session = contract::CompileSession::new();
    session.set_contract_overlay(path, source);
    let report = session.check_path_source_for_target(path, source, Some("android"));
    assert!(report.ok, "{:?}", report.diagnostics);
    let admitted = session.check_target(path, Some("android"), &mut Default::default());
    let errors = admitted.err().expect("Android has no search placement");
    assert_eq!((errors.len(), errors[0].span.line), (1, 12), "{errors:?}");
}

#[test]
fn an_admission_reuses_only_the_program_that_was_just_checked() {
    let dir = std::env::temp_dir().join(format!("exact-platform-arms-{}", std::process::id()));
    std::fs::create_dir_all(&dir).unwrap();
    let path = dir.join("app.contract");
    std::fs::write(&path, APP).unwrap();
    let manifest = r#"{"app":{"id":"org.example.arms","name":"Arms"},"env":["TEST_API_BASE"]}"#;
    std::fs::write(dir.join("app.json"), manifest).unwrap();
    let api = |origin: &str| std::fs::write(dir.join(".env"), format!("TEST_API_BASE={origin}"));
    api("https://one.example").unwrap();
    let mut session = contract::CompileSession::new();
    let mut admit = |session: &mut contract::CompileSession| match session.check_target(
        &path,
        Some("ios"),
        &mut Default::default(),
    ) {
        Ok(contract::PortCompiled::Ordinary(plan, _)) => Ok(plan),
        Ok(_) => panic!("no collection"),
        Err(errors) => Err(errors[0].id.to_string()),
    };
    let faulty = APP.replace("\"Web\"\n      else", "missing\n      else");
    assert!(
        session
            .check_path_source_for_target(&path, APP, Some("ios"))
            .ok
    );
    let plan = admit(&mut session).unwrap();
    assert_eq!(texts(&plan), ["Other"]);
    // Nothing reads the platform any more, and the plan still belongs to its host.
    assert_eq!(plan.page_platform(), Some("ios"));
    assert!(
        session
            .check_path_source_for_target(&path, APP, Some("ios"))
            .ok
    );
    api("https://two.example").unwrap();
    let plan = admit(&mut session).unwrap();
    assert_eq!(plan.str(plan.fetches[0].origin), "https://two.example");
    assert!(
        session
            .check_path_source_for_target(&path, APP, Some("ios"))
            .ok
    );
    session.set_contract_overlay(&path, faulty);
    assert_eq!(admit(&mut session).unwrap_err(), "type-unknown-name");
    std::fs::remove_dir_all(dir).unwrap();
}
