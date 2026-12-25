//! What `exact check ios` says about the app that `exact dev ios` runs.
use super::{finding, run};

#[test]
fn ios_admits_http_sources_and_app_code_beside_swift() {
    let app = br#"use read from "local/meter"
source word() -> string:
  url "https://example.org/word"
component App:
  resource answer = word() as shape string
  resource loud = shout(answer) as shape string else empty()
  mutation level as shape string
  action start:
    send level = read()
  view:
    column:
      button "Read" press=start
      text loud
"#;
    let files: &[(&str, &[u8])] = &[
        (
            "app.json",
            br#"{"app":{"id":"org.example.meter","name":"Meter"},"packages":["local/meter"]}"#,
        ),
        ("app.contract", app),
        (
            "app.ts",
            b"export const shout = (word: string) => word.toUpperCase();\n",
        ),
        (
            "modules/meter/module.contract",
            b"module:\n  async read() -> string\n",
        ),
        ("modules/meter/ios/Meter.swift", b"import ExactAppModules\n"),
    ];
    let tools = exact_js_ts_build::Tools::resolve().is_ok();
    for argv in ["exact check ios", "exact check ios --strict"] {
        let mut out = run(argv, files).0;
        out.findings
            .retain(|found| tools || found.id != "contract-ts-tools-missing");
        assert!(out.findings.is_empty(), "{:?}", out.findings);
    }
}

#[test]
fn ios_warns_about_the_styles_its_development_app_refuses() {
    let app = br#"component App:
  view:
    column overflow-wrap="anywhere":
      text "Unbreakable" overflow-wrap="anywhere"
      text "Two even lines" text-wrap-style="balance"
"#;
    let out = run("exact check ios", &[("app.contract", app)]).0;
    assert_eq!(out.exit_code, 0, "{:?}", out.findings);
    let warnings: Vec<_> = out
        .findings
        .iter()
        .filter(|f| f.message.contains("The iOS development app cannot present"))
        .map(|f| {
            assert!(f.message.contains("build simulator --app"), "{}", f.message);
            let range = f.range.as_ref().unwrap();
            (f.id.as_str(), range.line, &app[range.start..range.end])
        })
        .collect();
    assert_eq!(
        warnings,
        [
            ("check.warning", 3, b"overflow-wrap".as_slice()),
            ("check.warning", 5, b"text-wrap-style".as_slice()),
        ]
    );
    let out = run("exact check ios --strict", &[("app.contract", app)]).0;
    assert_eq!(
        (out.exit_code, out.findings.len()),
        (0, 0),
        "{:?}",
        out.findings
    );
}

#[test]
fn phone_checks_compile_app_ts_for_named_sources() {
    let contract = b"component App:\n  resource answer = pick(1) as shape string else empty()\n  view:\n    text answer\n";
    let check = |cmd, entry: &[u8]| run(cmd, &[("app.contract", contract), ("app.ts", entry)]).0;
    let bad =
        b"const rows = [\"a\", \"b\"];\nexport function pick(n: number) { return rows[n]!; }\n";
    let preview = check("exact check --strict", bad);
    assert_eq!(preview.exit_code, 0, "{:?}", preview.findings);
    assert!(preview.findings.is_empty(), "{:?}", preview.findings);
    let good =
        b"const rows = [\"a\", \"b\"];\nexport function pick(n: number) { return rows.at(n)!; }\n";
    for cmd in ["exact check ios", "exact check android"] {
        let refused = check(cmd, bad);
        if exact_js_ts_build::Tools::resolve().is_err() {
            assert_eq!(refused.exit_code, 0, "{cmd}: {:?}", refused.findings);
            assert!(finding(&refused, "contract-ts-tools-missing").is_some());
            continue;
        }
        assert_eq!(refused.exit_code, 1, "{cmd}: {:?}", refused.findings);
        let [error] = refused.findings.as_slice() else {
            panic!("{cmd}: {:?}", refused.findings);
        };
        assert!(
            error.message.contains("contract-ts-admission") && error.message.contains("app.ts:2:"),
            "{cmd}: {error:?}"
        );
        let admitted = check(cmd, good);
        assert_eq!(admitted.exit_code, 0, "{cmd}: {:?}", admitted.findings);
        assert!(
            admitted.findings.is_empty(),
            "{cmd}: {:?}",
            admitted.findings
        );
    }
}
