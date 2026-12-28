use super::*;

const SIGNING: Files = &[
    (
        "app.json",
        include_bytes!("../../../../modules/packages/passkeys/tests/signing/app.json"),
    ),
    (
        "app.contract",
        include_bytes!("../../../../modules/packages/passkeys/tests/signing/app.contract"),
    ),
    (
        "app.test.contract",
        include_bytes!("../../../../modules/packages/passkeys/tests/signing/app.test.contract"),
    ),
    (
        "app.ts",
        include_bytes!("../../../../modules/packages/passkeys/tests/signing/app.ts"),
    ),
];

#[test]
fn passkeys_answer_on_apple_hosts_android_and_the_web() {
    fn says(op: &str, files: Files, correction: &str) {
        let (out, _) = run(op, files);
        assert!(
            out.findings.iter().any(|f| f.message.contains(correction)),
            "{op}: {:?}",
            out.findings
        );
    }
    let page = b"component App:\n  view:\n    text \"Account\"\n";
    let update = br#"import { signalCurrentUserDetails as rename } from "@exact/passkeys";
export async function change() {
  return rename({rpId: "example.org", userId: "AQID", name: "new-login", displayName: "New name"});
}"#;
    let ts = [
        ACCOUNT[0],
        ("app.contract", &page[..]),
        ("app.ts", &update[..]),
    ];
    says("exact check ios", &ts, "Remove `displayName`");
    let (out, _) = run("exact check android", &ts);
    assert_eq!(out.exit_code, 0, "{:?}", out.findings);
    for absent in ["null", "undefined"] {
        let code = String::from_utf8_lossy(update).replace(r#""New name""#, absent);
        let ts = [
            ACCOUNT[0],
            ("app.contract", &page[..]),
            ("app.ts", code.as_bytes()),
        ];
        says("exact check web", &ts, "Supply `displayName`");
        if absent == "undefined" {
            let (out, _) = run("exact check ios", &ts);
            assert_eq!(out.exit_code, 0, "{:?}", out.findings);
        }
    }
    let details = include_str!("../../../../modules/packages/passkeys/tests/details/app.contract");
    let name = details.replace(", displayName=\"New name\"", "");
    for (host, accepted, refused, remedy) in [
        ("ios", name.as_str(), details, "Remove `displayName`"),
        ("macos", &name, details, "Remove `displayName`"),
        ("android", details, &name, "Supply `displayName`"),
        ("web", details, &name, "Supply `displayName`"),
    ] {
        let op = format!("exact check {host}");
        let good = [ACCOUNT[0], ("app.contract", accepted.as_bytes())];
        let (out, _) = run(&op, &good);
        assert_eq!(out.exit_code, 0, "{op}: {:?}", out.findings);
        says(
            &op,
            &[ACCOUNT[0], ("app.contract", refused.as_bytes())],
            remedy,
        );
    }
    // Some hosts also report that no resource declares `change`.
    let accepts = |op: &str, files: Files| {
        let (out, _) = run(op, files);
        let named = out
            .findings
            .iter()
            .any(|f| f.message.contains("displayName"));
        assert!(!named, "{op}: {:?}", out.findings);
        assert!(
            files.len() > 2 || out.exit_code == 0,
            "{op}: {:?}",
            out.findings
        );
    };
    // The check refuses only what the source settles. The host answers the rest.
    let written = |value: &str| {
        let value = format!("displayName={value}");
        let stated = "component App:\n  state shown: string? = none\n  state label = \"New\"\n";
        details
            .replace("component App:\n", stated)
            .replace(r#"displayName="New name""#, &value)
    };
    let typed = |value: &str| {
        String::from_utf8_lossy(update)
            .replace("change()", "change(shown?: string)")
            .replace(r#""New name""#, value)
    };
    for (contract, value, present) in [
        (true, "none", Some(false)),
        (true, "`${2} names`", Some(true)),
        (true, "label", Some(true)),
        (false, "`${shown}`", Some(true)),
        (false, r#""New " + shown"#, Some(true)),
        (false, "shown", None),
        (false, r#"shown ? "New name" : undefined"#, None),
    ] {
        let source = if contract {
            written(value)
        } else {
            typed(value)
        };
        let page = if contract { source.as_bytes() } else { page };
        let files = [
            ACCOUNT[0],
            ("app.contract", page),
            ("app.ts", source.as_bytes()),
        ];
        let files = if contract { &files[..2] } else { &files[..] };
        for (host, refuses, remedy) in [
            ("ios", true, "Remove `displayName`"),
            ("macos", true, "Remove `displayName`"),
            ("android", false, "Supply `displayName`"),
            ("web", false, "Supply `displayName`"),
        ] {
            let op = format!("exact check {host}");
            if present == Some(refuses) {
                says(&op, files, remedy);
            } else {
                accepts(&op, files);
            }
        }
    }
    // A module option takes no optional value on any host.
    let optional = written("shown");
    let files = [ACCOUNT[0], ("app.contract", optional.as_bytes())];
    says("exact check android", &files, "type-option-option");
    says("exact check web", &files, "type-option-option");
    let whole = String::from_utf8_lossy(ACCOUNT[0].1);
    let without = whole.replace(r#"{"passkeys.rpId": "example.org"}"#, "{}");
    assert_ne!(whole, without);
    let page = [("app.json", without.as_bytes()), ACCOUNT[1]];
    for (example, files) in [("account", ACCOUNT), ("signing", SIGNING)] {
        for op in [
            "exact check ios",
            "exact check macos",
            "exact check web",
            "exact check android",
            "exact test",
        ] {
            let (out, _) = run(op, files);
            assert_eq!(out.exit_code, 0, "{example} {op}: {:?}", out.findings);
        }
    }
    // Only an Apple app names its domain.
    for op in ["exact check web", "exact check android"] {
        let (out, _) = run(op, &page);
        assert_eq!(out.exit_code, 0, "{op}: {:?}", out.findings);
    }
    for host in ["linux", "windows"] {
        let op = format!("exact check {host}");
        says(&op, ACCOUNT, "Offer another way to sign in");
    }
    for (from, to, correction) in [
        (r#"["passkeys"]"#, "[]", "[manifest-grant-missing]"),
        ("example.org", "", "[manifest-config-missing]"),
        ("example.org", "https://example.org", "without https://"),
    ] {
        let manifest = whole.replace(from, to);
        assert_ne!(whole, manifest);
        let files = [("app.json", manifest.as_bytes()), ACCOUNT[1]];
        for host in ["ios", "macos"] {
            says(&format!("exact check {host}"), &files, correction);
        }
    }
}

/// A derived value is the person's secret, also in the report of a failing test.
#[test]
fn a_failing_test_reports_no_derived_value() {
    let secret = "PRFMARKER";
    let mut tests =
        r#"answer fetch "https://example.org/passkeys/" with 200 {"options":"{}"}"#.to_string();
    // The second reply does not fit the declared shape.
    for status in ["completed", "other"] {
        tests.push_str(&format!(
            r#"

test "{status}":
  answer call "get" with {{"status":"{status}","credential":"{{}}","prf":{{"enabled":true,"first":"{secret}","second":null}},"message":null}}
  clock settle
  tap "get"
  expect text "signed" == "cancelled"
"#
        ));
    }
    let files = [
        ACCOUNT[0],
        ACCOUNT[1],
        ("app.test.contract", tests.as_bytes()),
    ];
    let (out, _) = run("exact test", &files);
    let report = format!("{:?} {}", out.findings, out.result);
    assert!(report.contains("cancelled") && report.contains("other"));
    assert!(!report.contains(secret), "{report}");
}
