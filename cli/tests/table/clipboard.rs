use super::{finding, run};
use std::path::Path;

#[test]
fn clipboard_reads_answer_on_supported_hosts() {
    let entry = include_str!("../../../modules/packages/clipboard/tests/paste/app.contract");
    let manifest = include_str!("../../../modules/packages/clipboard/tests/paste/app.json");
    let tests = include_bytes!("../../../modules/packages/clipboard/tests/paste/app.test.contract");
    let files = [
        ("app.json", manifest.as_bytes()),
        ("app.contract", entry.as_bytes()),
        ("app.test.contract", &tests[..]),
    ];
    for op in [
        "exact check ios",
        "exact check macos",
        "exact check android",
        "exact check linux",
        "exact check web",
        "exact test",
    ] {
        let (out, _) = run(op, &files);
        assert_eq!(out.exit_code, 0, "{op}: {:?}", out.findings);
    }
    let renamed = entry
        .replace("use readText,", "use readText as clip,")
        .replace("= readText()", "= clip()");
    for entry in [entry, &renamed] {
        let (out, _) = run(
            "exact check windows",
            &[files[0], ("app.contract", entry.as_bytes())],
        );
        let [refusal] = &out.findings[..] else {
            panic!("{:?}", out.findings)
        };
        let text = format!("{refusal:?}");
        for part in [
            "contract-module-target-unsupported",
            "`readText` from `@exact/clipboard`",
            "iOS, macOS, Android, Linux and the web",
            "paste into",
        ] {
            assert!(text.contains(part), "{text}");
        }
    }
    // A saved plan is refused with the sentence of its source, whatever host it was built for.
    let app = Path::new(env!("CARGO_MANIFEST_DIR"))
        .join("../modules/packages/clipboard/tests/paste/app.contract");
    for built in ["android", "web"] {
        let contract::PortCompiled::Ordinary(plan, _) =
            contract::compile_path_ported_for_target(&app, built).unwrap()
        else {
            panic!()
        };
        let errors = contract::check_plan_target(&plan, "windows", None, &app).unwrap_err();
        let [error] = &errors[..] else {
            panic!("{errors:?}")
        };
        let refusal = "`readText` from `@exact/clipboard` is not available on `windows`";
        assert!(error.message.contains(refusal), "{}", error.message);
        for host in ["ios", "macos", "android", "linux"] {
            assert!(contract::check_plan_target(&plan, host, None, &app).is_ok());
        }
    }
    let ungranted = manifest.replace(r#""clipboard.read", "#, "");
    // A host that refuses the call must not ask for its grant.
    let ungranted = [("app.json", ungranted.as_bytes()), files[1]];
    let (out, _) = run("exact check windows", &ungranted);
    let findings = format!("{:?}", out.findings);
    assert_eq!(out.findings.len(), 1, "{findings}");
    assert!(!findings.contains("manifest-grant-missing"), "{findings}");
    for host in ["ios", "macos", "android", "linux", "web"] {
        let (out, _) = run(&format!("exact check {host}"), &ungranted);
        let refusal = format!("{:?}", out.findings);
        assert!(refusal.contains("clipboard.read"), "{host}: {refusal}");
    }
}

#[test]
fn rich_clipboard_calls_answer_on_supported_hosts() {
    let entry = include_str!("../../../modules/packages/clipboard/tests/copy/app.contract");
    let manifest = include_str!("../../../modules/packages/clipboard/tests/copy/app.json");
    let tests = include_bytes!("../../../modules/packages/clipboard/tests/copy/app.test.contract");
    let files = [
        ("app.json", manifest.as_bytes()),
        ("app.contract", entry.as_bytes()),
        ("app.test.contract", &tests[..]),
    ];
    for op in [
        "exact check ios",
        "exact check macos",
        "exact check linux",
        "exact test",
    ] {
        let (out, _) = run(op, &files);
        assert_eq!(out.exit_code, 0, "{op}: {:?}", out.findings);
    }
    let writes = r#"use writeHtml, writeUrl from "@exact/clipboard"
component App:
  mutation copied as shape string
  action copy:
    send copied = writeHtml(html="<b>Tea</b>", text="*Tea*")
    writeUrl(url="https://example.org", title="Tea")
  view:
    button "Copy" press=copy
"#;
    let ungranted =
        r#"{"app":{"id":"dev.exact.copy","name":"Copy"},"packages":["@exact/clipboard"]}"#;
    for host in ["ios", "macos", "linux", "web"] {
        let check = |manifest: &str| {
            let files = [
                ("app.json", manifest.as_bytes()),
                ("app.contract", writes.as_bytes()),
            ];
            run(&format!("exact check {host}"), &files).0
        };
        let out = check(manifest);
        assert_eq!(out.exit_code, 0, "{host}: {:?}", out.findings);
        let findings = format!("{:?}", check(ungranted).findings);
        assert!(findings.contains("clipboard.write"), "{host}: {findings}");
    }
    let app = Path::new(env!("CARGO_MANIFEST_DIR"))
        .join("../modules/packages/clipboard/tests/copy/app.contract");
    let contract::PortCompiled::Ordinary(plan, _) =
        contract::compile_path_ported_for_target(&app, "linux").unwrap()
    else {
        panic!()
    };
    for (host, refused, instead) in [
        ("android", 2, "`readText`"),
        ("windows", 3, "`copyText`"),
        ("web", 1, "asking to read it"),
    ] {
        let check = format!("exact check {host}");
        let (out, _) = run(&check, &files[..2]);
        let findings: Vec<_> = out.findings.iter().map(|f| f.message.clone()).collect();
        let errors = contract::check_plan_target(&plan, host, None, &app).unwrap_err();
        let saved: Vec<_> = errors.iter().map(|e| e.message.clone()).collect();
        for reports in [findings, saved] {
            let text = reports.join("\n");
            let calls = ["clipboardKinds", "writeHtml", "writeUrl"];
            let named = calls.iter().filter(|call| {
                let refusal =
                    format!("`{call}` from `@exact/clipboard` is not available on `{host}`");
                text.matches(&refusal).count() == 1
            });
            let total = text
                .matches("from `@exact/clipboard` is not available")
                .count();
            assert_eq!((named.count(), total), (refused, refused), "{host}: {text}");
            assert!(text.contains(instead), "{host}: {text}");
        }
        // A host that refuses the calls must not ask for their grant.
        if refused == 3 {
            let files = [
                ("app.json", ungranted.as_bytes()),
                ("app.contract", writes.as_bytes()),
            ];
            let (out, _) = run(&check, &files);
            let text = format!("{:?}", out.findings);
            assert_eq!(out.findings.len(), 2, "{host}: {text}");
            assert!(!text.contains("manifest-grant-missing"), "{host}: {text}");
        }
    }
}

#[test]
fn a_menu_can_ask_for_an_address_on_ios_and_macos() {
    let entry = include_str!("../../../modules/packages/clipboard/tests/article/app.contract");
    let manifest = include_str!("../../../modules/packages/clipboard/tests/article/app.json");
    let tests =
        include_bytes!("../../../modules/packages/clipboard/tests/article/app.test.contract");
    let files = [
        ("app.json", manifest.as_bytes()),
        ("app.contract", entry.as_bytes()),
        ("app.test.contract", &tests[..]),
    ];
    // The answer needs no press, so TypeScript can ask too.
    let script = r#"import { hasProbableWebURL } from "@exact/clipboard";
export async function linked(): Promise<boolean> {
  return await hasProbableWebURL();
}
"#;
    let page = r#"component App:
  mutation link as shape bool
  action menu:
    send link = linked()
  view:
    column:
      button "Import" press=menu
      if link ?? false:
        text "Paste Article"
"#;
    let typescript = [
        ("app.json", manifest.as_bytes()),
        ("app.contract", page.as_bytes()),
        ("app.ts", script.as_bytes()),
    ];
    for files in [&files, &typescript] {
        for op in ["exact check ios", "exact check macos"] {
            let (out, _) = run(op, files);
            assert_eq!(out.exit_code, 0, "{op}: {:?}", out.findings);
        }
        for (host, instead) in [
            ("android", "call `readText`"),
            ("linux", "`clipboardKinds`"),
            ("web", "asking to read it"),
            ("windows", "paste into"),
        ] {
            let (out, _) = run(&format!("exact check {host}"), files);
            let report = format!("{:?}", out.findings);
            let refusal =
                format!("`hasProbableWebURL` from `@exact/clipboard` is not available on `{host}`");
            for part in [&refusal, "It works on iOS and macOS.", instead] {
                assert!(report.contains(part), "{host}: {report}");
            }
        }
    }
    let (out, _) = run("exact test", &files);
    assert_eq!(out.exit_code, 0, "{:?}", out.findings);
    let ungranted = manifest.replace(r#""clipboard.read""#, "");
    for host in ["ios", "macos"] {
        let files = [("app.json", ungranted.as_bytes()), files[1]];
        let (out, _) = run(&format!("exact check {host}"), &files);
        assert!(format!("{:?}", out.findings).contains("clipboard.read"));
    }
}

const COPY: &str = include_str!("../../../modules/packages/clipboard/tests/sensitive/app.contract");
const COPY_CONFIG: &[u8] =
    include_bytes!("../../../modules/packages/clipboard/tests/sensitive/app.json");

/// Runs a command on the app that copies HTML and a secret. Each finding must hold every part.
fn copies(op: &str, entry: &str, found: &[&[&str]]) {
    refuses(op, COPY_CONFIG, entry, found);
}

pub(super) fn refuses(op: &str, config: &[u8], entry: &str, found: &[&[&str]]) {
    let files = [("app.json", config), ("app.contract", entry.as_bytes())];
    let (out, _) = run(op, &files);
    assert_eq!(out.findings.len(), found.len(), "{op}: {:?}", out.findings);
    for (finding, parts) in out.findings.iter().zip(found) {
        let text = format!("{finding:?}");
        assert!(
            text.contains("contract-module-target-unsupported"),
            "{text}"
        );
        for part in *parts {
            assert!(text.contains(part), "{op}: {part} is not in {text}");
        }
    }
}

#[test]
fn each_host_refuses_the_clipboard_writes_that_it_lacks() {
    for host in ["android", "linux", "web"] {
        copies(&format!("exact check {host}"), COPY, &[]);
    }
    let html = "`writeHtml` from `@exact/clipboard` is not available on";
    copies("exact check windows", COPY, &[&[html, "with `copyText`"]]);

    let text = r#"use writeText as put from "@exact/clipboard"
component App:
  state hide = true
  action copy:
    put(text="314159"OPTION)
  view:
    button "Copy" press=copy
"#;
    let secret = text.replace("OPTION", ", sensitive=hide");
    for host in ["android", "linux", "web"] {
        copies(&format!("exact check {host}"), &secret, &[]);
    }
    for host in ["android", "linux", "web"] {
        let invalid = secret.replace("sensitive=hide", "sensitive=123");
        let files = [
            ("app.json", COPY_CONFIG),
            ("app.contract", invalid.as_bytes()),
        ];
        let (out, _) = run(&format!("exact check {host}"), &files);
        assert_ne!(out.exit_code, 0, "{host} accepted a number for sensitive");
    }
    let sensitive = "Remove `sensitive` from `writeText`";
    for host in ["ios", "macos"] {
        let check = format!("exact check {host}");
        copies(&check, &secret, &[&[sensitive, "works on Android"]]);
        copies(&check, COPY, &[&[sensitive]]);
    }
    let marked = r#"    if page.platform == "android":
      put(text="314159", sensitive=true)
    else:
      put(text="314159")"#;
    let arms = text
        .replace(r#"    put(text="314159"OPTION)"#, marked)
        .replace("component App:", "type Page = { platform: string }\ncomponent App:\n  resource page = exactPage() as shape Page");
    for host in ["android", "ios", "macos"] {
        copies(&format!("exact check {host}"), &arms, &[]);
    }
    let expiring = text.replace("OPTION", ", expiresIn=60000");
    let expiry = "Remove `expiresIn` from `writeText`";
    for (host, why) in [
        (
            "android",
            "clears the clipboard by itself after about an hour",
        ),
        ("macos", "has no expiry"),
        ("linux", "has no expiry"),
        ("web", "has no expiry"),
    ] {
        copies(&format!("exact check {host}"), &expiring, &[&[expiry, why]]);
    }
    copies("exact check ios", &expiring, &[]);
    let local = text.replace("OPTION", ", localOnly=hide");
    for host in ["android", "ios", "macos", "linux", "web"] {
        copies(&format!("exact check {host}"), &local, &[]);
    }
    let markup = COPY.replace(r#", text="Total 42")"#, ", expiresIn=60000)");
    copies(
        "exact check android",
        &markup,
        &[&["Remove `expiresIn` from `writeHtml`"]],
    );
}

/// The host writes plain text without a linked provider, so its record holds the text alone.
#[test]
fn a_plain_copy_keeps_the_hosts_own_writer() {
    let dir = tempfile::tempdir().unwrap();
    let entry = dir.path().join("app.contract");
    std::fs::write(dir.path().join("app.json"), COPY_CONFIG).unwrap();
    let plan = |options: &str, target: &str| {
        let source = r#"use writeText from "@exact/clipboard"
component App:
  action copy:
    writeText(text="one"OPTIONS)
  view:
    button "Copy" press=copy
"#;
        std::fs::write(&entry, source.replace("OPTIONS", options)).unwrap();
        let contract::PortCompiled::Ordinary(plan, _) =
            contract::compile_path_ported_for_target(&entry, target).unwrap()
        else {
            panic!()
        };
        plan
    };
    let package = |plan: &exact_plan::Plan| plan.str(plan.modules[0].package).to_owned();
    let option = b"expiresIn";
    for target in ["android", "ios", "macos", "linux", "web"] {
        let plain = plan("", target);
        assert_eq!(package(&plain), "@exact/clipboard");
        assert!(!plain.encode().windows(option.len()).any(|w| w == option));
    }
    let secret = ", sensitive=true";
    assert_eq!(package(&plan(secret, "android")), "local/@exact/clipboard");
    assert_eq!(package(&plan(secret, "linux")), "@exact/clipboard");
    let local = ", localOnly=true";
    for (target, linked) in [
        ("android", "@exact/clipboard"),
        ("ios", "local/@exact/clipboard"),
        ("macos", "local/@exact/clipboard"),
        ("linux", "@exact/clipboard"),
        ("web", "@exact/clipboard"),
    ] {
        assert_eq!(package(&plan(local, target)), linked, "{target}");
    }
}

#[test]
fn refusing_the_keyboard_package_names_blur() {
    let entry = b"use dismiss from \"@exact/keyboard\"
component App:
  action hide:
    dismiss()
  view:
    button \"Hide\" press=hide";
    let manifest = br#"{
      "app": {"id": "com.example.sample", "name": "Sample"},
      "packages": ["@exact/keyboard"]
    }"#;
    let files: [(&str, &[u8]); 2] = [("app.json", manifest), ("app.contract", entry)];
    let (out, _) = run("exact check ios", &files);
    let d = finding(&out, "modules.send").unwrap();
    assert!(
        d.message.contains("Call `blur()`") && d.fixes.is_empty(),
        "{d:?}"
    );
}

#[test]
fn a_picture_copies_by_its_address_where_the_host_can() {
    let entry = include_str!("../../../modules/packages/clipboard/tests/image/app.contract");
    let badge = include_bytes!("../../../modules/packages/clipboard/tests/image/assets/badge.png");
    for host in ["android", "linux", "windows", "web"] {
        let files = [
            ("app.json", COPY_CONFIG),
            ("app.contract", entry.as_bytes()),
            ("assets/badge.png", &badge[..]),
        ];
        let (out, _) = run(&format!("exact check {host}"), &files);
        assert_eq!(out.exit_code, 0, "{host}: {:?}", out.findings);
        let ungranted =
            r#"{"app":{"id":"dev.exact.copy","name":"Copy"},"packages":["@exact/clipboard"]}"#;
        let files = [
            ("app.json", ungranted.as_bytes()),
            ("app.contract", entry.as_bytes()),
        ];
        let (out, _) = run(&format!("exact check {host}"), &files);
        assert!(format!("{:?}", out.findings).contains("clipboard.write"));
    }
    let tests = include_bytes!("../../../modules/packages/clipboard/tests/image/app.test.contract");
    let files = [
        ("app.json", COPY_CONFIG),
        ("app.contract", entry.as_bytes()),
        ("app.test.contract", &tests[..]),
    ];
    let (out, _) = run("exact test", &files);
    assert_eq!(out.exit_code, 0, "{:?}", out.findings);
    for (host, instead) in [
        ("ios", "`copyImage(\\\"#picture\\\")`"),
        ("macos", "`copyImage(\\\"#picture\\\")`"),
    ] {
        let named = format!("`writeImage` from `@exact/clipboard` is not available on `{host}`");
        let refusal: &[&str] = &[
            &named,
            "It works on Android, Linux, Windows and the web.",
            instead,
        ];
        copies(&format!("exact check {host}"), entry, &[refusal]);
    }
}
