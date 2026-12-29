use super::super::run;
use super::{ios_fixture, release_record, selected_build, Pair, Verdict, CHECK, STATE};

#[test]
fn ios_update_checks_the_store_required_by_the_bytecode() {
    use exact_js_ibex_compile::{compile_bundle, compile_module, BundleInput};
    let source = r#"import { read } from "exact:secrets"
async function label() { return await read("example") }
export { label };"#;
    let range = source.find("export {").unwrap()..source.len();
    let bindings = [("label".to_string(), "label".to_string())];
    let input = BundleInput::admit(source, range.clone(), &bindings)
        .unwrap()
        .with_secrets();
    let kept = compile_bundle("app.mjs", &input, Some(range))
        .unwrap()
        .with_secret_grants(&["secret.keep example".into()])
        .bytes;
    let plain = compile_module("app.mjs", "export function label() { return 'Today' }")
        .unwrap()
        .bytes;
    let plan = contract::compile(
        "component App:\n  resource title = label() as shape string\n  view:\n    text title\n",
    )
    .unwrap()
    .encode();
    let (mut f, bootstrap) = ios_fixture();
    for (linked, bytes) in [(false, &plain), (false, &kept), (true, &kept)] {
        let mut boot: serde_json::Value = serde_json::from_slice(&bootstrap).unwrap();
        if linked {
            f.envelope
                .linked_capabilities
                .insert("host.ios.v1.exact:secrets".into());
            boot["linked_capabilities"] = serde_json::json!(f.envelope.linked_capabilities);
        }
        let assets = |ibc| {
            [
                ("evolution.json", STATE),
                ("hello.plan", plan.as_slice()),
                ("app.ibc", ibc),
            ]
        };
        let pair = Pair::signed(
            &f,
            f.root.issued_at + 15,
            boot.to_string().into_bytes(),
            [
                (1, &assets(if linked { &kept } else { &plain })),
                (2, &assets(bytes)),
            ],
        );
        let (out, _) = run(CHECK, &pair.inputs());
        if !linked && bytes == &kept {
            assert!(
                out.findings
                    .iter()
                    .any(|d| d.message.contains("exact:secrets")),
                "{out:?}"
            );
        } else {
            assert_eq!(out.verdict, Verdict::Pass, "{out:?}");
        }
    }
}

#[test]
fn ios_update_accepts_controls_in_the_recovery_plan_of_an_older_build() {
    let (f, bootstrap) = ios_fixture();
    let source = include_str!("../../../apple/tool/tests/delivery/search.contract")
        .replace("delete=go", "delete=go toggle=changed")
        .replace(
            "text \"Embedded\"",
            "text:\n          text \"Embedded\" role=\"button\" press=go",
        );
    let installed = contract::compile(&source).unwrap().encode();
    let record = release_record(&installed, &bootstrap, true);
    let mut old = serde_json::to_value(record).unwrap();
    old["links"]
        .as_object_mut()
        .unwrap()
        .remove("native_controls");
    old["links"]["any_expression"]["kinds"]
        .as_array_mut()
        .unwrap()
        .retain(|name| {
            !matches!(
                name.as_str(),
                Some("handlers.swipe-toggle" | "layout.run-control" | "node.TextInput.field")
            )
        });
    let raw = serde_json::to_vec(&old).unwrap();
    let no_swipe = contract::compile(&source.replace("delete=go toggle=changed", "delete=go"))
        .unwrap()
        .encode();
    for prior in [&installed, &no_swipe] {
        let pair = Pair::signed(
            &f,
            f.root.issued_at + 15,
            bootstrap.clone(),
            [
                (1, &[("evolution.json", STATE), ("hello.plan", prior)]),
                (2, &[("evolution.json", STATE), ("hello.plan", &installed)]),
            ],
        );
        let mut files = pair.inputs();
        files.push(("App.app/App", b"release"));
        files.push(("linked-expressions.json", &raw));
        files.push((
            "fleet.json",
            br#"[{"route":"ios","bootstrap":"delivery.json","recovery":"prior/update.json"}]"#,
        ));
        files.push((
            "set.json",
            br#"{"fleet":"fleet.json","changes":[{"route":"ios","candidate":"next/update.json"}],"exclude":[]}"#,
        ));
        for command in [
            CHECK,
            #[cfg(unix)]
            "exact push --set set.json --out origin --check",
        ] {
            let (out, _) = run(&format!("{command} {}", selected_build(&raw)), &files);
            if prior == &installed {
                assert_eq!(out.verdict, Verdict::Pass, "{out:?}");
                assert_eq!(out.result["ios_kinds"]["status"], "checked");
            } else {
                assert_eq!(out.verdict, Verdict::Findings, "{out:?}");
                assert!(out.findings[0].message.contains("not checked"), "{out:?}");
                assert_eq!(out.result["ios_kinds"]["status"], "not checked");
            }
        }
    }
}
