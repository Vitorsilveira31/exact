//! Unsupported or failing build inputs fail before publishing output.

use super::diagnostics::{diagnostics, App};
use std::fs;

mod streams;
const BUNDLE: &str = "app.bundle.mjs";
const MANIFEST: &str = "app.bundle.json";
const TS_MAP: &str = "app.bundle.mjs.map";
const PLAIN: &[&str] = &["app.contract", "--json", "-o", "out.plan"];
const BUILD: &[&str] = &["app.contract", "--json", "-o", "out.plan", "--map"];
const MAP: &str = "out.plan.map.json";

#[test]
fn native_build_refuses_inline_screenshot_steps_before_writing_a_plan() {
    let app = App::new("screenshot-target");
    let source = r#"component App:
  view:
    box testId="stage"
test "read":
  remember screenshot "stage" at 0 0 size 1 1 as original
"#;
    let mut args = PLAIN.to_vec();
    args.extend(["--target", "ios"]);
    app.write("app.contract", source);
    let errors = diagnostics(&app.run(&args), 1);
    assert_eq!(errors[0]["id"], "screenshot-target");
    assert_eq!(errors[0]["line"], 5);
    assert!(errors[0]["message"].as_str().unwrap().contains("on web"));
    assert!(!app.0.join("out.plan").exists());
    let web = source.replace("\"read\":", "\"read\" on web:");
    app.write("app.contract", &web);
    assert!(diagnostics(&app.run(&args), 0).is_empty());
    assert!(app.0.join("out.plan").is_file());
}

#[test]
fn typescript_requires_tools_and_names_the_entry_that_refuses_the_module() {
    let app = App::new("typescript-unsupported");
    app.write(
        "app.contract",
        include_str!("../fixtures/typescript-unsupported/app.contract"),
    );
    app.write(
        "app.ts",
        include_str!("../fixtures/typescript-unsupported/app.ts"),
    );
    app.write("app.contract.d.ts", "original");
    let run = || {
        std::process::Command::new(env!("CARGO_BIN_EXE_contract"))
            .arg("build")
            .args(BUILD)
            .env("EXACT_TS_TOOLS_DIR", app.0.join("missing"))
            .current_dir(&app.0)
            .output()
            .unwrap()
    };
    let errors = diagnostics(&run(), 1);
    assert_eq!(errors[0]["id"], "contract-ts-tools-missing");
    let msg = errors[0]["message"].as_str().unwrap();
    let install = format!(
        "cargo install --locked --path js/ts-build --root \"{}\"",
        app.0.join("missing").display()
    );
    assert!(msg.ends_with(&install), "{msg}");
    assert!(!msg.contains("toolchain install"));
    // A widget whose kind happens to be "watch" is still a snapshot.
    app.write(
        "app.contract",
        r#"type Props = { value: string }
component App:
  view:
    text "hello"

component Card:
  props:
    value: string
  view:
    text value
"#,
    );
    for kind in ["watch", "widget"] {
        app.write(
            "app.json",
            &serde_json::json!({
                "app":{"id":"dev.exact.test","name":"Test"},
                "widgets":[{"kind":kind,"component":"Card","props":"Props","refresh":"read",
                    "families":["systemSmall"],"preview":{"value":"hello"}}]
            })
            .to_string(),
        );
        let output = app.run(&["app.contract", "--json", "--entry", kind, "-o", "out.plan"]);
        let errors = diagnostics(&output, 1);
        assert_eq!(
            errors[0]["id"], "contract-typescript-unsupported",
            "{errors:?}"
        );
        let message = errors[0]["message"].as_str().unwrap();
        assert!(message.contains(&format!("{kind} entry")), "{message}");
        assert!(!app.0.join("out.plan").exists());
    }
    assert_eq!(
        fs::read(app.0.join("app.contract.d.ts")).unwrap(),
        b"original"
    );

    fs::remove_file(app.0.join("app.ts")).unwrap();
    assert!(diagnostics(&run(), 0).is_empty());
    assert!(app.0.join("out.plan").is_file());
    for name in [BUNDLE, MANIFEST] {
        assert!(!app.0.join(name).exists());
    }
}

#[test]
fn activity_text_in_a_typescript_app_is_separate_from_its_native_inputs() {
    let app = App::new("activity-text");
    app.write(
        "app.json",
        r#"{"app":{"id":"dev.exact.test","name":"Test"},"live_activities":[
          {"kind":"train","component":"Activity","state":"State","preview":{"items":[1]}}
        ]}"#,
    );
    app.write("app.ts", "export function heading() { return 'Trains'; }");
    let source = include_str!("../fixtures/termination/activity.txt")
        .replace("number[]", "number[3]")
        .replace(
            "  view:\n    text \"App\"",
            "  resource title = heading() as shape string\n  view:\n    text title",
        )
        .replace(
            "component Activity:",
            "component Activity:\n  fragment badge():\n    text \"Badge\"",
        )
        .replace(
            "text items.join(\",\")",
            r#"for item in items key=item:
        text "Train"
      empty:
        text "Empty"
      badge()
      badge()"#,
        );
    let output = app.0.join("train.plan");
    let run = |text: &str, code| {
        app.write("app.contract", text);
        let out = app.run(&[
            "app.contract",
            "--json",
            "--target",
            "ios",
            "--entry",
            "train",
            "-o",
            "train.plan",
        ]);
        diagnostics(&out, code)
    };
    let build = |text: &str| {
        run(text, 0);
        let bytes = fs::read(&output).unwrap();
        let record: serde_json::Value =
            serde_json::from_slice(&fs::read(contract::package_admission_path(&output)).unwrap())
                .unwrap();
        assert_eq!(record["digest"], contract::plan_digest(&bytes));
        (bytes, record["text_template"].as_str().unwrap().to_owned())
    };
    let (plan, template) = build(&source);
    let (edited, same) = build(
        &source
            .replace("Train", "Départ retardé")
            .replace("Empty", "No trains")
            .replace("Badge", "Platform"),
    );
    assert_ne!(plan, edited);
    assert_eq!(same, template);
    assert!(!app.0.join(BUNDLE).exists());
    for changed in [
        source.replace("heading()", "another()"),
        source.replace("text \"Minimal\"", "text \"Minimal\" font-size=16"),
        source.replace("number[3]", "number[4]"),
    ] {
        assert_ne!(build(&changed).1, template);
    }
    let errors = run(
        &source.replace(
            "component Activity:",
            "component Activity:\n  resource label = heading() as shape string",
        ),
        1,
    );
    assert!(
        errors.iter().any(|e| e["id"] == "snapshot-request"),
        "{errors:?}"
    );
}

#[test]
fn watch_entry_needs_no_phone_code_and_refuses_app_calls_before_publishing() {
    let app = App::new("watch-typescript");
    let mut manifest = serde_json::json!({
        "app": {"id": "dev.exact.test", "name": "Test"},
        "watch": {"source": "wrist.contract", "component": "Wrist"}
    });
    app.write("app.json", &manifest.to_string());
    app.write(
        "app.contract",
        r#"component Phone:
  resource count = getCount() as shape number
  view:
    text `${count}`
"#,
    );
    let module = app.write("app.ts", "export function getCount() { return 5; }");
    let wrist = "use SetLabel from \"./set.contract\"\ncomponent Wrist:\n  view:\n    SetLabel()\n";
    app.write("wrist.contract", wrist);
    app.write(
        "set.contract",
        "component SetLabel:\n  view:\n    text \"Done\"\n",
    );
    let run = || {
        app.run(&[
            "app.contract",
            "--json",
            "--entry",
            "watch",
            "-o",
            "watch.plan",
        ])
    };
    let plan = app.0.join("watch.plan");
    let sidecar = contract::package_admission_path(&plan);
    let product = || [fs::read(&plan).unwrap(), fs::read(&sidecar).unwrap()];
    assert!(diagnostics(&run(), 0).is_empty());
    let before = product();
    assert!(!app.0.join("app.ibc").exists());
    assert!(!app.0.join(BUNDLE).exists());
    fs::remove_file(&module).unwrap();
    assert!(diagnostics(&run(), 0).is_empty());
    assert_eq!(product(), before);
    fs::write(module, "export function getCount() { return 8; }").unwrap();
    manifest["dataActor"] = serde_json::json!({"scope": "session-reset", "sources": ["getCount"]});
    app.write("app.json", &manifest.to_string());
    assert!(diagnostics(&run(), 0).is_empty());
    assert_eq!(product(), before);

    app.write(
        "set.contract",
        r#"component SetLabel:
  resource count = getCount() as shape number
  mutation saved as shape number
  action finish:
    send saved = saveCount(count)
  view:
    button press=finish:
      text `${count}`
"#,
    );
    let errors = diagnostics(&run(), 1);
    assert_eq!(errors.len(), 2, "{errors:?}");
    for (name, line) in [("getCount", 2), ("saveCount", 5)] {
        let error = errors.iter().find(|error| error["line"] == line).unwrap();
        assert_eq!(error["id"], "contract-typescript-unsupported");
        let message = error["message"].as_str().unwrap();
        assert!(
            message.contains("watch entry") && message.contains(name),
            "{message}"
        );
        assert!(error["file"].as_str().unwrap().ends_with("set.contract"));
    }
    assert_eq!(product(), before);
}

#[test]
fn typescript_declared_grant_and_publication_are_checked_through_the_cli() {
    use sha2::{Digest, Sha256};

    if std::env::var_os("EXACT_TS_TOOLS_DIR").is_none() {
        eprintln!("SKIP: set EXACT_TS_TOOLS_DIR to the native TypeScript tool pack");
        return;
    }
    let app = App::new("typescript-publication");
    app.write(
        "app.contract",
        include_str!("../../../../apps/web-fixture/data/app.contract"),
    );
    let source =
        "export function countLetters(text: string): number { return Date.now() + text.length; }\n";
    app.write("app.ts", source);
    let refused = diagnostics(&app.run(BUILD), 1);
    assert_eq!(refused[0]["id"], "contract-ts-admission");
    assert!(refused[0]["message"].as_str().unwrap().contains("Date.now"));
    assert!(!app.0.join("out.plan").exists());

    app.write(
        "app.ts",
        &format!("export const grants = 'clock';\n{source}"),
    );
    assert!(diagnostics(&app.run(BUILD), 0).is_empty());
    let read = |file| fs::read(app.0.join(file)).unwrap();
    let files = ["out.plan", BUNDLE, MANIFEST, "app.ibc", TS_MAP];
    let before = files.map(read);
    let map: serde_json::Value = serde_json::from_slice(&before[4]).unwrap();
    assert_eq!(map["version"], 3);
    assert_eq!(map["sources"], serde_json::json!(["app.ts"]));
    assert!(map.get("sourcesContent").is_none());
    assert!(!map["mappings"].as_str().unwrap().is_empty());
    let manifest: serde_json::Value = serde_json::from_slice(&before[2]).unwrap();
    for (field, bytes) in [
        ("bundle_sha256", &before[1]),
        ("bytecode_sha256", &before[3]),
        ("source_map_sha256", &before[4]),
    ] {
        assert_eq!(manifest[field], format!("{:x}", Sha256::digest(bytes)));
    }

    app.write(
        "app.ts",
        "export function countLetters(text: number) { return text; }\n",
    );
    let refused = diagnostics(&app.run(BUILD), 1);
    assert_eq!(refused[0]["id"], "contract-ts-typecheck");
    assert_eq!(refused[0]["file"], "./app.ts");
    assert_eq!(refused[0]["line"], 1);
    assert_eq!(refused[0]["col"], 17);
    assert_eq!(files.map(read), before);

    app.write(
        "app.ts",
        "export function countLetters(text: string) { return text.length + 2; }\n",
    );
    let map = app.0.join(MAP);
    fs::rename(&map, app.0.join("previous-map.json")).unwrap();
    fs::create_dir(&map).unwrap();
    let refused = diagnostics(&app.run(BUILD), 1);
    assert_eq!(refused[0]["id"], "contract-output-write");
    assert_eq!(refused[0]["file"], MAP);
    assert_eq!(files.map(read), before);
    assert!(map.is_dir());

    fs::remove_dir(&map).unwrap();
    assert!(diagnostics(&app.run(BUILD), 0).is_empty());
    assert_ne!(read(BUNDLE), before[1]);
    assert!(map.is_file());
    let product = ["out.plan", BUNDLE, "app.ibc"];
    let mapped = product.map(read);
    assert!(diagnostics(&app.run(PLAIN), 0).is_empty());
    assert_eq!(product.map(read), mapped);
    assert!(!app.0.join(TS_MAP).exists());
    let plain: serde_json::Value = serde_json::from_slice(&read(MANIFEST)).unwrap();
    assert!(plain.get("source_map_sha256").is_none());
}

#[test]
fn a_missing_standard_module_has_a_named_refusal_and_a_fix() {
    let app = App::new("standard-unavailable");
    app.write(
        "app.contract",
        "use Missing from \"@exact/nonexistent\"\ncomponent App\n  view\n    text \"hello\"\n",
    );
    // A declared dependency must not suggest installing an absent standard module.
    for declared in [false, true] {
        if declared {
            app.write(
                "package.json",
                r#"{"dependencies":{"@exact/nonexistent":"workspace:*"}}"#,
            );
        }
        let errors = diagnostics(&app.run(&["app.contract", "--json", "-o", "out.plan"]), 1);
        assert_eq!(errors.len(), 1, "{errors:?}");
        assert_eq!(errors[0]["id"], "contract-use-standard-unavailable");
        let message = errors[0]["message"].as_str().unwrap();
        assert!(
            message.contains("standard module `@exact/nonexistent` is not available in this tree"),
            "{message}"
        );
        assert!(message.contains("remove its import and uses"), "{message}");
        assert!(!app.0.join("out.plan").exists());
    }
}

#[cfg(unix)]
pub(super) fn install_driver(app: &App) -> std::path::PathBuf {
    use std::os::unix::fs::PermissionsExt;

    let tools = app.0.join("tools");
    let driver = tools.join("bin/exact-ts-build");
    fs::create_dir_all(driver.parent().unwrap()).unwrap();
    // Mock driver emits [bundle_mjs, manifest_json, hex("IBC0\x02\x00ok")].
    fs::write(
        &driver,
        "#!/bin/sh\ncat >/dev/null\nprintf '{\"Ok\":[\"export { countLetters };\\\\n\",\"{}\",\"4942433002006f6b\"]}'\n",
    )
    .unwrap();
    let mut perms = fs::metadata(&driver).unwrap().permissions();
    perms.set_mode(0o755);
    fs::set_permissions(&driver, perms).unwrap();
    tools
}

#[cfg(unix)]
#[test]
fn stateless_bytecode_replaces_esm_only_on_supported_native_targets() {
    let app = App::new("stateless-bytecode");
    app.write(
        "app.contract",
        include_str!("../../../../apps/web-fixture/data/app.contract"),
    );
    app.write("app.ts", "export {countLetters} from 'lookup'");
    let tools = install_driver(&app);
    use sha2::{Digest, Sha256};
    let mut profiled = b"XSC1IBC0\x02\x00ok".to_vec();
    profiled.extend(Sha256::digest(&profiled));
    let hex = profiled
        .iter()
        .map(|b| format!("{b:02x}"))
        .collect::<String>();
    fs::write(
        tools.join("bin/exact-ts-build"),
        format!(
            r#"#!/bin/sh
case "$(cat)" in
  *'"stateless_native":true'*) echo '{{"Ok":[null,"{{}}","{hex}"]}}' ;;
  *) echo '{{"Err":{{"code":"contract-ts-admission","message":"[<dynamic>]"}}}}' ;;
esac
"#
        ),
    )
    .unwrap();
    let run = |args: &[&str]| {
        std::process::Command::new(env!("CARGO_BIN_EXE_contract"))
            .arg("build")
            .args(PLAIN)
            .args(args)
            .env("EXACT_TS_TOOLS_DIR", &tools)
            .current_dir(&app.0)
            .output()
            .unwrap()
    };

    for target in ["ios", "android", "macos"] {
        let stale = app.write(BUNDLE, "stale");
        assert!(diagnostics(&run(&["--target", target]), 0).is_empty());
        assert!(!stale.exists(), "{target}");
        assert_eq!(fs::read(app.0.join("app.ibc")).unwrap(), profiled);
    }
    let previous = app.write(BUNDLE, "previous");
    for args in [
        &[][..],
        &["--target", "web"],
        &["--target", "linux"],
        &["--target", "windows"],
        &["--target", "tvos"],
        &["--target", "ios", "--map"],
    ] {
        let errors = diagnostics(&run(args), 1);
        assert_eq!(errors[0]["id"], "contract-ts-admission", "{args:?}");
        assert_eq!(fs::read(&previous).unwrap(), b"previous");
    }
    let driver = tools.join("bin/exact-ts-build");
    let respond = |parts: &str| {
        fs::write(
            &driver,
            format!("#!/bin/sh\ncat >/dev/null\necho '{{\"Ok\":{parts}}}'\n"),
        )
        .unwrap();
    };
    respond(r#"["","{}","4942433002006f6b"]"#);
    for target in ["web", "ios"] {
        app.write(BUNDLE, "previous");
        assert!(diagnostics(&run(&["--target", target]), 0).is_empty());
        assert_eq!(fs::read(&previous).unwrap(), b"");
    }
    app.write(BUNDLE, "previous");
    let corrupt = format!(r#"[null,"{{}}","{hex}00"]"#);
    for malformed in [
        &corrupt,
        r#"[null,"{}","4942433002006f6b"]"#,
        r#"[null,"{}","585343314942433002006f6b"]"#,
        r#"["","{}","585343314942433002006f6b"]"#,
    ] {
        respond(malformed);
        let errors = diagnostics(&run(&["--target", "ios"]), 1);
        assert_eq!(errors[0]["id"], "contract-ts-driver");
        assert_eq!(fs::read(&previous).unwrap(), b"previous");
        assert_eq!(fs::read(app.0.join("app.ibc")).unwrap(), b"IBC0\x02\x00ok");
    }
}

#[cfg(unix)]
#[test]
fn the_driver_learns_that_the_sources_share_an_actor() {
    let app = App::new("driver-actor");
    app.write(
        "app.contract",
        r#"component App:
  resource answer = countLetters("abc") as shape number
  view:
    text `${answer}`
"#,
    );
    app.write("app.ts", "export {countLetters} from 'lookup'");
    let tools = install_driver(&app);
    fs::write(
        tools.join("bin/exact-ts-build"),
        r#"#!/bin/sh
case "$(cat)" in
  *'"actor":true'*'"stateless_native":false'*) why=actor ;;
  *'"actor":false'*) why=shared ;;
  *) why=unknown ;;
esac
echo '{"Err":{"code":"contract-ts-admission","message":"'$why'"}}'
"#,
    )
    .unwrap();
    let manifest = |actor: &str| {
        app.write(
            "app.json",
            &format!(r#"{{"app":{{"id":"example.words","name":"Words"}}{actor}}}"#),
        );
    };
    for (actor, expected) in [
        (
            r#","dataActor":{"scope":"session-reset","sources":["countLetters"]}"#,
            "actor",
        ),
        ("", "shared"),
    ] {
        manifest(actor);
        for map in [&[][..], &["--map"]] {
            let output = std::process::Command::new(env!("CARGO_BIN_EXE_contract"))
                .args(["build", "app.contract", "--json", "-o", "out.plan"])
                .args(["--target", "ios"])
                .args(map)
                .env("EXACT_TS_TOOLS_DIR", &tools)
                .current_dir(&app.0)
                .output()
                .unwrap();
            let errors = diagnostics(&output, 1);
            assert_eq!(errors[0]["message"], expected, "{errors:?}");
        }
    }
}

#[cfg(unix)]
#[test]
fn stateless_fetch_grant_warns_on_check_and_build() {
    let app = App::new("stateless-fetch");
    let tools = install_driver(&app);
    app.write(
        "app.contract",
        include_str!("../../../../apps/web-fixture/data/app.contract"),
    );
    app.write(
        "app.ts",
        r#"// net.fetch in a comment is not a grant.
export const grants = "clock\nnet.fetch https://api.example.test";
export function countLetters(text: string) { return text.length; }
"#,
    );
    for verb in ["check", "build"] {
        let run = |json: bool| {
            let mut cmd = std::process::Command::new(env!("CARGO_BIN_EXE_contract"));
            cmd.args([verb, "app.contract"]).current_dir(&app.0);
            if verb == "build" {
                cmd.args(["--target", "ios", "-o", "out.plan"])
                    .env("EXACT_TS_TOOLS_DIR", &tools);
            }
            if json {
                cmd.arg("--json");
            }
            let output = cmd.output().unwrap();
            assert!(output.status.success(), "{output:?}");
            output
        };
        let output = run(true);
        assert!(output.stderr.is_empty());
        let report: serde_json::Value = serde_json::from_slice(&output.stdout).unwrap();
        let warnings = report
            .get("diagnostics")
            .unwrap_or(&report)
            .as_array()
            .unwrap();
        assert_eq!(warnings.len(), 1, "{verb}: {report}");
        let w = &warnings[0];
        assert_eq!(w["id"], "grant-stateless-fetch");
        assert_eq!(w["severity"], "warning");
        assert!(w["file"].as_str().unwrap().ends_with("app.ts"));
        assert_eq!(w["line"], 2);
        let message = w["message"].as_str().unwrap();
        for phrase in ["net.fetch", "no effect", "stateless", "declare", "source"] {
            assert!(message.contains(phrase), "{message}");
        }
        let human = String::from_utf8(run(false).stderr).unwrap();
        assert_eq!(human.matches(message).count(), 1, "{human}");
    }
    assert!(app.0.join("app.ibc").is_file());
}

#[cfg(unix)]
#[test]
fn typescript_driver_publishes_and_rolls_back_app_ibc_atomically() {
    let app = App::new("typescript-ibc-publication");
    app.write(
        "app.contract",
        include_str!("../../../../apps/web-fixture/data/app.contract"),
    );
    app.write(
        "app.ts",
        "export function countLetters(text: string): number { return text.length; }\n",
    );
    let tools = install_driver(&app);
    let driver = tools.join("bin/exact-ts-build");

    let run = |args: &[&str]| {
        std::process::Command::new(env!("CARGO_BIN_EXE_contract"))
            .arg("build")
            .args(args)
            .env("EXACT_TS_TOOLS_DIR", &tools)
            .current_dir(&app.0)
            .output()
            .unwrap()
    };

    // older drivers can build without a map but must not silently omit one.
    assert!(diagnostics(&run(PLAIN), 0).is_empty());
    let missing = diagnostics(&run(BUILD), 1);
    assert_eq!(missing[0]["id"], "contract-ts-driver");
    assert!(missing[0]["message"]
        .as_str()
        .unwrap()
        .contains("source map"));
    assert_eq!(fs::read(app.0.join("app.ibc")).unwrap(), b"IBC0\x02\x00ok");

    use sha2::{Digest, Sha256};
    let bundle = "export { countLetters };\n";
    let map = r#"{"version":3,"sources":["app.ts"],"names":[],"mappings":"AAAA"}"#;
    let respond = |payload: &str, expected_map: &str| {
        let manifest = serde_json::json!({
            "bundle_sha256": format!("{:x}", Sha256::digest(bundle)),
            "bytecode_sha256": format!("{:x}", Sha256::digest(b"IBC0\x02\x00no")),
            "source_map_sha256": format!("{:x}", Sha256::digest(expected_map)),
        });
        let result = serde_json::json!({"Ok": [
            bundle, manifest.to_string(), "4942433002006e6f", payload
        ]});
        fs::write(
            &driver,
            format!("#!/bin/sh\ncat >/dev/null\nprintf '%s' '{result}'\n"),
        )
        .unwrap();
    };
    let embedded = map.replace(
        "\"sources\":",
        "\"sourcesContent\":[\"private\"],\"sources\":",
    );
    app.write(TS_MAP, "previous");
    for (payload, expected) in [
        ("not-a-map", "not-a-map"),
        (map, "different"),
        (&embedded, &embedded),
    ] {
        respond(payload, expected);
        let bad = diagnostics(&run(BUILD), 1);
        assert_eq!(bad[0]["id"], "contract-ts-driver");
        assert_eq!(fs::read(app.0.join(TS_MAP)).unwrap(), b"previous");
        assert_eq!(fs::read(app.0.join("app.ibc")).unwrap(), b"IBC0\x02\x00ok");
    }
    fs::remove_file(app.0.join(TS_MAP)).unwrap();
    respond(map, map);
    for name in [MAP, TS_MAP] {
        let map = app.0.join(name);
        fs::create_dir(&map).unwrap();
        let refused = diagnostics(&run(BUILD), 1);
        assert_eq!(refused[0]["id"], "contract-output-write");
        assert_eq!(fs::read(app.0.join("app.ibc")).unwrap(), b"IBC0\x02\x00ok");
        fs::remove_dir(&map).unwrap();
    }

    // Seed: a stale cached ts-tools driver emitting IBC v1 is refused before publication.
    fs::write(
        &driver,
        "#!/bin/sh\ncat >/dev/null\nprintf '{\"Ok\":[\"export { countLetters };\\\\n\",\"{}\",\"4942433001006f6b\"]}'\n",
    )
    .unwrap();
    let stale = diagnostics(&run(BUILD), 1);
    assert_eq!(stale[0]["id"], "contract-ts-driver");
    let msg = stale[0]["message"].as_str().unwrap_or("");
    assert!(
        msg.contains("IBC v1")
            && msg.contains("IBC v2")
            && msg.contains("EXACT_TS_TOOLS_DIR")
            && msg.contains("bin/exact-ts-build"),
        "{msg}"
    );
    assert_eq!(fs::read(app.0.join("app.ibc")).unwrap(), b"IBC0\x02\x00ok");
}

#[test]
fn maps_selects_a_typed_view_and_refuses_hosts_without_a_provider() {
    let app = App::new("maps");
    app.write(
        "app.json",
        r#"{"app":{"id":"example.places","name":"Places"},"packages":["@exact/maps"]}"#,
    );
    let source = r#"use Map, MapCenter, MapRegion from "@exact/maps"

component App:
  state north = 0
  action moved(region: MapRegion):
    north = region.bounds.north
  view:
    column:
      map center=MapCenter(latitude=37.78, longitude=-122.42) zoom=12 width="100%" height=320 onregionchange=moved
      text `North: ${north}`
"#;
    app.write("app.contract", source);
    let build = |target| {
        app.run(&[
            "app.contract",
            "--target",
            target,
            "--json",
            "-o",
            "out.plan",
        ])
    };
    for target in ["ios", "macos"] {
        diagnostics(&build(target), 0);
    }
    let file = app.0.join("out.plan");
    let mut plan = exact_plan::Plan::decode(&fs::read(&file).unwrap()).unwrap();
    assert_eq!(
        contract::reached_module_slices(&plan),
        [("@exact/maps".into(), "core".into())]
    );
    // An app without points carries none of their records.
    assert!(plan
        .strings
        .iter()
        .all(|s| !s.contains("MapPoints") && !s.contains("MapFilter")));
    contract::check_plan_target(&plan, "ios", None, &file).unwrap();
    for target in ["linux", "windows", "tvos"] {
        let saved = contract::check_plan_target(&plan, target, None, &file).unwrap_err();
        assert_eq!(saved[0].id, "contract-module-target-unsupported");
        let errors = diagnostics(&build(target), 1);
        assert!(
            errors
                .iter()
                .any(|e| e["id"] == "contract-module-target-unsupported"
                    && e["message"]
                        .as_str()
                        .is_some_and(|m| m.contains("@exact/maps") && m.contains(target))),
            "{errors:?}"
        );
    }
    let layers = source.replace(
        "onregionchange=moved",
        r#"onregionchange=moved:
        map-marker id="a" coordinate=MapCenter(latitude=10, longitude=20) label="$249"
        if north > 0:
          map-marker id="b" coordinate=MapCenter(latitude=10, longitude=21) label="$250""#,
    );
    app.write("app.contract", &layers);
    for target in ["android", "web"] {
        let said = String::from_utf8(build(target).stdout).unwrap();
        assert!(said.contains("styleUrl"), "{target}: {said}");
    }
    app.write("app.json", r#"{"app":{"id":"example.places","name":"Places"},"packages":["@exact/maps"],"config":{"@exact/maps":{"styleUrl":"/style.json"}}}"#);
    for target in ["ios", "macos", "android", "web"] {
        diagnostics(&build(target), 0);
    }
    let placed = exact_plan::Plan::decode(&fs::read(&file).unwrap()).unwrap();
    assert_eq!(placed.views.len(), 1);
    use exact_module_schema::{local, Target};
    let inspect = |plan, target| local::inspect(&app.0, plan, target).unwrap();
    let web = inspect(&placed, Target::Web);
    assert_eq!(web.surface.entries.first().unwrap().provider, "maplibre");
    let camera = inspect(&plan, Target::Ios);
    let full = inspect(&placed, Target::Ios);
    assert_eq!(full.surface.entries.first().unwrap().provider, "mapkit");
    assert!(camera.check(&full).is_err());
    full.check(&camera).unwrap();
    let bare_web = inspect(&plan, Target::Web);
    let preview = layers.replace("component App:", "component Preview:");
    let with_preview = |body| {
        app.write("app.contract", &format!("{source}{body}\n{preview}"));
        diagnostics(&build("web"), 0);
        exact_plan::Plan::decode(&fs::read(&file).unwrap()).unwrap()
    };
    let unused = with_preview("      if false:\n        Preview()\n");
    assert_eq!(inspect(&unused, Target::Ios), camera);
    assert_eq!(inspect(&unused, Target::Web), bare_web);
    assert_ne!(bare_web.surface, web.surface);
    assert_ne!(bare_web.implementations, web.implementations);
    let used = with_preview("      Preview()\n");
    assert_eq!(inspect(&used, Target::Web), web);
    plan.views[0].extension = plan.views[0].tag;
    let stale = contract::check_plan_target(&plan, "ios", None, &file).unwrap_err();
    assert_eq!(stale[0].id, "contract-use-standard-unavailable");
    for invalid in [
        layers.replace("map-marker", "map-circle"),
        layers.replace("zoom=12", "zoom=12 markers=[]"),
        layers.replace("coordinate=", "typo="),
        layers.replace("label=\"$249\"", "label=249"),
        source.replace("zoom=12", ""),
        source.replace("zoom=12", "zoom=\"near\""),
        source
            .replace("MapRegion):", "number):")
            .replace("region.bounds.north", "region"),
    ] {
        app.write("app.contract", &invalid);
        diagnostics(&build("ios"), 1);
    }
}

#[test]
fn a_loop_and_its_conditions_give_a_map_their_children() {
    let app = App::new("map-loop");
    let manifest = r#"{"app":{"id":"example.shops","name":"Shops"},"packages":["@exact/maps"],"config":{"@exact/maps":{"styleUrl":"/style.json"}}}"#;
    app.write("app.json", manifest);
    fs::create_dir_all(app.0.join("assets")).unwrap();
    for name in ["pin.png", "pin-on.png"] {
        app.write(&format!("assets/{name}"), "picture");
    }
    let source = r##"use Map, MapCenter, MapMarker from "@exact/maps"
type Shop = { id: string, name: string, at: MapCenter, near: MapCenter[], open: bool, picture: string? }
fn map(n: number) -> number = n
component App:
  state shops: Shop[] = []
  state chosen = ""
  state old: MapMarker[] = []
  action choose(id: string):
    chosen = id
    old = [MapMarker(id="old", coordinate=MapCenter(latitude=1, longitude=2), label="Old")]
  view:
    column:
      map center=MapCenter(latitude=1, longitude=2) zoom=12 width=300 height=320 markerpress=choose:
        map-marker id="home" coordinate=MapCenter(latitude=1, longitude=2) label="Home"
        for shop, index in shops key=shop.id:
          if shop.open:
            map-marker coordinate=shop.at label=`${index + map(1)}` title=shop.name image=(shop.id == chosen ? "assets/pin-on.png" : "assets/pin.png") anchor="bottom"
          else:
            map-marker coordinate=shop.at label=shop.name image=shop.picture
          for near in shop.near key=`${shop.id}-${near.latitude}`:
            map-polyline coordinates=[shop.at, near] color="#d42e12" width=4 zIndex=1
      map center=MapCenter(latitude=1, longitude=2) zoom=12 width=300 height=320 markers=old
"##;
    let path = app.0.join("app.contract");
    let refusal = |source: &str, target: &str| {
        app.write("app.contract", source);
        let mut session = contract::CompileSession::default();
        let checked = session.check_target(&path, Some(target), &mut Default::default());
        let checked = checked.and_then(|app| {
            let contract::PortCompiled::Ordinary(plan, map) = app else {
                unreachable!("the app has no port");
            };
            contract::check_plan_target(&plan, target, Some(&map), &path)
        });
        checked.map_or_else(|errors| errors[0].to_string(), |()| String::new())
    };
    for target in ["ios", "macos", "android", "web"] {
        assert_eq!(refusal(source, target), "", "{target}");
    }
    for (from, to, says) in [
        ("assets/pin.png", "assets/pun.png", "not a file of the app"),
        (
            "assets/pin.png",
            "https://example.com/pin.png",
            "not a file of the app",
        ),
        ("assets/pin.png", "symbol:heart", "symbol:sf/"),
        (r#"anchor="bottom""#, r#"anchor="top""#, "anchor"),
        ("image=shop.picture", "image=index", "image"),
        ("key=shop.id", "key=shop.at", "id"),
        (
            "        for shop, index",
            "        text \"No\"\n        for shop, index",
            "under map",
        ),
        (
            "zoom=12 width=300 height=320 markers=old",
            "zoom=12 mapType=\"mute\" markers=old",
            "mapType",
        ),
    ] {
        let wrong = source.replacen(from, to, 1);
        assert_ne!(wrong, source, "{from}");
        let message = refusal(&wrong, "ios");
        assert!(message.contains(says), "{to}: {message}");
    }
    let muted = source.replace("markers=old", "markers=old mapType=\"muted\"");
    assert_eq!(refusal(&muted, "ios"), "");
    for target in ["android", "web"] {
        assert!(refusal(&muted, target).contains("styleUrl"), "{target}");
    }
}

#[test]
fn a_map_takes_points_from_a_file() {
    use exact_module_schema::local::maps::Level;
    let app = App::new("map-points");
    app.write("app.json", r#"{"app":{"id":"example.shops","name":"Shops"},"packages":["@exact/maps"],"config":{"@exact/maps":{"styleUrl":"/style.json"}}}"#);
    let point = |more: &str| {
        format!(
            r#"{{"type":"FeatureCollection","features":[{{"type":"Feature"{more},"geometry":{{"type":"Point","coordinates":[2,1]}},"properties":{{}}}}]}}"#
        )
    };
    app.write("assets/shops.geojson", &point(r#","id":"a""#));
    app.write("assets/unnamed.geojson", &point(""));
    let source = r##"use Map, MapCenter, MapFilter from "@exact/maps"
component App:
  state chosen = ""
  state kinds: string[] = []
  action choose(id: string):
    chosen = id
  view:
    map center=MapCenter(latitude=1, longitude=2) zoom=12 width=300 height=320 pointpress=choose:
      map-points src="assets/shops.geojson" cluster color="AccentColor" filter=(kinds.length == 0 ? none : some(MapFilter(property="kind", values=kinds)))
      if chosen == "":
        map-points src="https://example.com/more.geojson" color="light-dark(#a92d21, #ff9b90)"
      map-marker id="home" coordinate=MapCenter(latitude=1, longitude=2) label="Home"
"##;
    let path = app.0.join("app.contract");
    let check = |source: &str, target: &str| {
        app.write("app.contract", source);
        let mut session = contract::CompileSession::default();
        let checked = session.check_target(&path, Some(target), &mut Default::default());
        let contract::PortCompiled::Ordinary(plan, map) = checked.map_err(|e| e[0].to_string())?
        else {
            unreachable!("the app has no port");
        };
        contract::check_plan_target(&plan, target, Some(&map), &path)
            .map_err(|e| e[0].to_string())?;
        Ok::<_, String>(Level::of(&plan))
    };
    for target in ["android", "web"] {
        assert_eq!(check(source, target), Ok(Level::Points), "{target}");
    }
    for target in ["ios", "macos"] {
        assert_eq!(check(source, target), Ok(Level::Points), "{target}");
        let without: Vec<_> = source
            .lines()
            .filter(|l| !l.contains("map-points"))
            .collect();
        let without = without.join("\n").replace("if chosen == \"\":", "if chosen == \"\":\n        map-marker id=\"b\" coordinate=MapCenter(latitude=1, longitude=3) label=\"B\"");
        assert_eq!(check(&without, target), Ok(Level::Layers), "{target}");
    }
    for (from, to, says) in [
        ("shops.geojson", "none.geojson", "not a file of the app"),
        (
            "assets/shops.geojson",
            "/assets/shops.geojson",
            "not a file of the app",
        ),
        ("shops.geojson", "unnamed.geojson", "Feature 1 needs an id"),
        ("https://example.com", "http://example.com", "https://"),
        (r#""AccentColor""#, r#""red""#, "light-dark()"),
        ("values=kinds", "values=chosen", "values"),
        ("src=\"assets/shops.geojson\"", "", "src"),
        (" cluster color", " cluster id=\"a\" color", "id"),
    ] {
        let wrong = source.replacen(from, to, 1);
        assert_ne!(wrong, source, "{from}");
        let message = check(&wrong, "web").unwrap_err();
        assert!(message.contains(says), "{to}: {message}");
    }
}

/// The level of the map of an app that shows no points, and whether its plan names their records.
fn map_without_points(
    name: &str,
    child: &str,
    target: &str,
) -> (exact_module_schema::local::maps::Level, bool) {
    let app = App::new(name);
    app.write("app.json", r#"{"app":{"id":"example.shops","name":"Shops"},"packages":["@exact/maps"],"config":{"@exact/maps":{"styleUrl":"/style.json"}}}"#);
    app.write(
        "assets/shops.geojson",
        r#"{"type":"FeatureCollection","features":[]}"#,
    );
    let source = r#"use Map, MapCenter from "@exact/maps"
component App:
  state points = 100
  view:
    column:
      map center=MapCenter(latitude=1, longitude=2) zoom=12 width=300 height=320CHILD
      text `Earn ${points} points`
"#;
    app.write("app.contract", &source.replace("CHILD", child));
    let path = app.0.join("app.contract");
    let mut session = contract::CompileSession::default();
    let checked = session.check_target(&path, Some(target), &mut Default::default());
    let contract::PortCompiled::Ordinary(plan, map) = checked.unwrap() else {
        unreachable!("the app has no port");
    };
    contract::check_plan_target(&plan, target, Some(&map), &path).unwrap();
    let named = plan
        .strings
        .iter()
        .any(|s| s.contains("MapFilter") || s.contains("MapUser"));
    (exact_module_schema::local::maps::Level::of(&plan), named)
}

#[test]
fn points_in_a_branch_that_never_shows_link_no_code() {
    let child = ":\n        if false:\n          map-points src=\"assets/shops.geojson\"";
    for target in ["ios", "macos", "android", "web"] {
        let (level, _) = map_without_points("map-points-hidden", child, target);
        assert_eq!(
            level,
            exact_module_schema::local::maps::Level::Camera,
            "{target}"
        );
    }
}

#[test]
fn the_word_points_brings_no_records_of_points() {
    let (_, named) = map_without_points("map-points-word", "", "web");
    assert!(!named);
}

#[test]
fn maps_draw_a_supplied_position_on_every_provider() {
    use exact_module_schema::local::maps::Level;
    let app = App::new("map-user");
    app.write("app.json", r#"{"app":{"id":"example.position","name":"Position"},"packages":["@exact/maps"],"config":{"@exact/maps":{"styleUrl":"https://example.com/style.json"}}}"#);
    let path = app.write(
        "app.contract",
        "use Places from \"./places.contract\"\ncomponent App:\n  view:\n    Places()\n",
    );
    let source = r#"use Map, MapCenter from "@exact/maps"
type Page = { platform: string }
component Places:
  resource page = exactPage() as shape Page
  derive center = MapCenter(latitude=1, longitude=2)
  view:
    map center=center zoom=12 width=300 height=320:
      if page.platform == "web":
        map-user center=center accuracy=400 heading=90
      else:
        map-marker id="me" coordinate=center label="Me"
"#;
    let check = |program: &str, target: &str| {
        app.write("places.contract", program);
        let mut session = contract::CompileSession::new();
        let compiled = session.check_target(&path, Some(target), &mut Default::default())?;
        let contract::PortCompiled::Ordinary(plan, map) = compiled else {
            unreachable!()
        };
        contract::check_plan_target(&plan, target, Some(&map), &path)?;
        Ok::<_, Vec<contract::CompileError>>(plan)
    };
    let web = check(source, "web").unwrap();
    assert_eq!(Level::of(&web), Level::User);
    assert!(!web.strings.iter().any(|s| s.contains("MapFilter")));
    let unguarded = source
        .replace("  resource page = exactPage() as shape Page\n", "")
        .replace("page.platform == \"web\"", "true");
    let portable = check(&unguarded, "web").unwrap();
    for target in ["ios", "macos", "android"] {
        assert_eq!(Level::of(&check(source, target).unwrap()), Level::Layers);
        assert_eq!(Level::of(&check(&unguarded, target).unwrap()), Level::User);
        contract::check_plan_target(&portable, target, None, &path).unwrap();
    }
    let both = source.replace(
        "        map-user",
        "        map-points src=\"https://example.com/places.geojson\" cluster\n        map-user",
    );
    assert_eq!(
        Level::of(&check(&both, "web").unwrap()),
        Level::PointsAndUser
    );
    for (from, to, says) in [
        ("center=center accuracy", "accuracy", "center"),
        ("heading=90", "heading=\"north\"", "heading"),
        ("coordinate=center", "coordinate=123", "coordinate"),
    ] {
        let errors = check(&unguarded.replace(from, to), "web").unwrap_err();
        assert!(
            errors.iter().any(|e| e.message.contains(says)),
            "{to}: {errors:?}"
        );
    }
}

#[test]
fn a_fallback_to_the_whole_program_links_its_map_layers() {
    let app = App::new("map-fallback");
    app.write(
        "app.json",
        r#"{"app":{"id":"example.fog","name":"Fog"},"packages":["@exact/maps","@exact/shader"],"config":{"@exact/maps":{"styleUrl":"/style.json"}}}"#,
    );
    // Only the selected program sees a literal zero for renderScale and refuses it.
    app.write(
        "app.contract",
        r#"use shader from "@exact/shader"
use Map, MapCenter from "@exact/maps"
type Page = { platform: string }
component App:
  resource page = exactPage() as shape Page
  view:
    column:
      map center=MapCenter(latitude=1, longitude=2) zoom=12 width=300 height=320:
        if page.platform != "web":
          map-user center=MapCenter(latitude=1, longitude=2)
      canvas id="fog" surface=shader(src="assets/fog.wgsl", renderScale=(page.platform == "web" ? 0 : 1)) height=80
"#,
    );
    diagnostics(
        &app.run(&["app.contract", "--target", "web", "--json", "-o", "o.plan"]),
        0,
    );
    let plan = exact_plan::Plan::decode(&fs::read(app.0.join("o.plan")).unwrap()).unwrap();
    assert_eq!(
        exact_module_schema::local::maps::Level::of(&plan),
        exact_module_schema::local::maps::Level::User
    );
}

fn conditional_markers(name: &str, declarations: &str, members: &str) {
    let app = App::new(name);
    app.write(
        "app.json",
        r#"{"app":{"id":"example.places","name":"Places"},"packages":["@exact/maps"]}"#,
    );
    app.write(
        "app.contract",
        &format!(
            r#"use Map, MapCenter from "@exact/maps"
{declarations}
component App:
  state show = true
  derive point = MapCenter(latitude=10, longitude=20)
  {members}
  view:
    map center=point zoom=12 width=300 height=320:
      map-marker id="a" coordinate=point label="$249"
      if show:
        map-marker id="b" coordinate=point label="$250"
"#
        ),
    );
    contract::compile_path(&app.0.join("app.contract")).unwrap();
}

#[test]
fn conditional_markers_with_fn_flat() {
    conditional_markers("markers-fn", "fn flat(n: number) -> number = n", "");
}

#[test]
fn conditional_markers_with_action_flat() {
    conditional_markers("markers-action", "", "action flat:\n    show = false");
}

#[test]
fn barcode_scanner_needs_a_host_its_grant_and_known_formats() {
    let app = App::new("barcode-scanner");
    let manifest = |rest: &str| {
        app.write(
            "app.json",
            &format!(r#"{{"app":{{"id":"example.scan","name":"Scan"}}{rest}}}"#),
        );
    };
    let source = r#"use barcode-scanner, DetectedBarcode, ScannerRefusal from "@exact/barcode-scanner"
component App:
  state status = ""
  action found(code: DetectedBarcode):
    status = `${code.format} ${code.rawValue} ${code.boundingBox.x} ${code.cornerPoints.length}`
  action refuse(refusal: ScannerRefusal):
    status = refusal.message
  view:
    column:
      barcode-scanner formats=["qr_code"] torch=true detect=found unavailable=refuse height=120
      text status
"#;
    let build = || {
        app.run(&[
            "app.contract",
            "--target",
            "ios",
            "--json",
            "-o",
            "out.plan",
        ])
    };
    let package = r#","packages":["@exact/barcode-scanner"]"#;
    let grant = r#","grants":["media.camera"]"#;
    app.write("app.contract", source);
    manifest(&format!("{package}{grant}"));
    let errors = contract::preflight(&app.0, Some("android")).unwrap_err();
    assert_eq!(errors.len(), 1, "{errors:?}");
    assert_eq!(errors[0].code, "manifest-android-permission-missing");
    let purpose = r#","permissions":{"android.permission.CAMERA":"Scan a ticket."}"#;
    manifest(&format!("{package}{grant}{purpose}"));
    contract::preflight(&app.0, Some("android")).unwrap();
    diagnostics(&build(), 0);
    let file = app.0.join("out.plan");
    let mut plan = exact_plan::Plan::decode(&fs::read(&file).unwrap()).unwrap();
    assert_eq!(
        contract::reached_module_slices(&plan),
        [("@exact/barcode-scanner".into(), "core".into())]
    );
    for target in ["ios", "android", "web"] {
        contract::check_plan_target(&plan, target, None, &file).unwrap();
        contract::preflight(&app.0, Some(target)).unwrap();
    }
    for target in ["macos", "linux", "windows", "tvos"] {
        let errors = contract::preflight(&app.0, Some(target)).unwrap_err();
        assert_eq!(errors.len(), 1, "{target}: {errors:?}");
        assert_eq!(errors[0].code, "contract-module-target-unsupported");
        assert!(
            errors[0].remedy.contains("barcode-scanner") && errors[0].remedy.contains("text field"),
            "{errors:?}"
        );
        assert_eq!(
            contract::check_plan_target(&plan, target, None, &file).unwrap_err()[0].id,
            "contract-module-target-unsupported"
        );
    }
    plan.views[0].extension = plan.views[0].tag;
    assert!(contract::check_plan_target(&plan, "ios", None, &file).is_err());

    app.write("app.contract", &source.replace("qr_code", "qrcode"));
    let refused = build();
    assert!(
        !refused.status.success() && String::from_utf8_lossy(&refused.stdout).contains("code_128"),
        "{refused:?}"
    );
    app.write(
        "app.contract",
        &source.replace("torch=true", r#"facing="left""#),
    );
    let refused = build();
    assert!(
        !refused.status.success()
            && String::from_utf8_lossy(&refused.stdout).contains("environment"),
        "{refused:?}"
    );
    app.write("app.contract", source);
    manifest(&format!("{package}{purpose}"));
    let errors = contract::preflight(&app.0, Some("ios")).unwrap_err();
    assert!(
        errors.iter().any(|e| e.remedy.contains("media.camera")),
        "{errors:?}"
    );

    // The list of formats alone asks for no camera.
    let names = r#"use getSupportedFormats, BarcodeFormat from "@exact/barcode-scanner"
fn reads(formats: BarcodeFormat[], wanted: BarcodeFormat) -> bool = formats.some(f => f == wanted)
component App:
  resource formats = getSupportedFormats() as shape BarcodeFormat[]
  view:
    text (reads(formats, "qr_code") ? "QR codes" : "No QR codes")
"#;
    app.write("app.contract", names);
    diagnostics(&build(), 0);
    let plan = exact_plan::Plan::decode(&fs::read(&file).unwrap()).unwrap();
    assert_eq!(
        contract::reached_module_slices(&plan),
        [("@exact/barcode-scanner".into(), "formats".into())]
    );
    for target in ["ios", "android", "web"] {
        contract::preflight(&app.0, Some(target)).unwrap();
    }
    assert_eq!(
        contract::preflight(&app.0, Some("macos")).unwrap_err()[0].code,
        "contract-module-target-unsupported"
    );

    manifest("");
    app.write(
        "app.contract",
        "component App:\n  view:\n    text \"No camera\"\n",
    );
    diagnostics(&build(), 0);
    let plan = exact_plan::Plan::decode(&fs::read(&file).unwrap()).unwrap();
    assert!(contract::reached_module_slices(&plan).is_empty());
}

#[test]
fn a_viewfinder_shares_the_camera_slice_and_framing_is_web_only() {
    let app = App::new("viewfinder");
    app.write(
        "app.json",
        r#"{"app":{"id":"example.scan","name":"Scan"},"packages":["@exact/media"],"grants":["media.camera"],"permissions":{"android.permission.CAMERA":"Photograph a card."},"apple":{"permissions":{"NSCameraUsageDescription":"Photograph a card."}}}"#,
    );
    let source = r#"use Viewfinder as camera-view, takePhoto from "@exact/media"
component Scan:
  state why = ""
  state near = 1
  mutation shot as shape string
  action snap:
    send shot = takePhoto()
  action failed(reason: string):
    why = reason
  view:
    column:
      camera-view facingMode="environment" src=(why == "zoom" ? "" : "object-fit") object-fit="cover" zoom=near unavailable=failed width="100%" height=300 aria-label="Camera"
      button "Take photo" press=snap
      text why
"#;
    let file = app.0.join("out.plan");
    let build = |text: &str| {
        app.write("app.contract", text);
        app.run(&[
            "app.contract",
            "--target",
            "web",
            "--json",
            "-o",
            "out.plan",
        ])
    };
    diagnostics(&build(source), 0);
    let plan = exact_plan::Plan::decode(&fs::read(&file).unwrap()).unwrap();
    assert_eq!(
        contract::reached_module_slices(&plan),
        [("@exact/media".into(), "camera".into())]
    );
    contract::preflight(&app.0, Some("web")).unwrap();
    contract::check_plan_target(&plan, "web", None, &file).unwrap();
    let shared = source.replace(r#" object-fit="cover" zoom=near"#, "");
    diagnostics(&build(&shared), 0);
    let plain = exact_plan::Plan::decode(&fs::read(&file).unwrap()).unwrap();
    for target in ["macos", "linux", "windows", "tvos"] {
        let errors = contract::preflight(&app.0, Some(target)).unwrap_err();
        assert_eq!(errors.len(), 1, "{target}: {errors:?}");
        assert_eq!(errors[0].code, "contract-module-target-unsupported");
        assert!(
            errors[0].remedy.contains("Viewfinder") && errors[0].remedy.contains("web"),
            "{target}: {errors:?}"
        );
        assert!(contract::check_plan_target(&plain, target, None, &file).is_err());
    }
    for target in ["ios", "android"] {
        contract::preflight(&app.0, Some(target)).unwrap();
        contract::check_plan_target(&plain, target, None, &file).unwrap();
        let errors = contract::check_plan_target(&plan, target, None, &file).unwrap_err();
        for prop in ["zoom", "object-fit"] {
            assert!(
                errors.iter().any(|e| e.message.contains(prop)),
                "{errors:?}"
            );
        }
    }
    for (remove, named) in [
        (r#" object-fit="cover""#, "zoom"),
        (" zoom=near", "object-fit"),
    ] {
        for target in ["ios", "android"] {
            app.write("app.contract", &source.replace(remove, ""));
            let errors = contract::CompileSession::new()
                .check_target(
                    &app.0.join("app.contract"),
                    Some(target),
                    &mut Default::default(),
                )
                .err()
                .unwrap();
            assert!(
                errors
                    .iter()
                    .any(|e| e.message.contains(named) && e.message.contains("web")),
                "{errors:?}"
            );
        }
    }

    for (from, to, named) in [
        (r#""environment""#, r#""back""#, "user"),
        (r#""cover""#, r#""fill""#, "contain"),
        ("unavailable=failed", "error=failed", "error"),
        ("facingMode=", "facing=", "facingMode"),
    ] {
        let refused = build(&source.replace(from, to));
        assert!(
            !refused.status.success() && String::from_utf8_lossy(&refused.stdout).contains(named),
            "{to}: {refused:?}"
        );
    }

    app.write(
        "app.contract",
        &shared.replace("takePhoto", "takeStillPhoto"),
    );
    contract::preflight(&app.0, Some("android")).unwrap();
    for target in ["ios", "web", "macos"] {
        let errors = contract::preflight(&app.0, Some(target)).unwrap_err();
        assert!(
            errors
                .iter()
                .any(|error| error.remedy.contains("takeStillPhoto")
                    && error.remedy.contains("takePhoto")),
            "{target}: {errors:?}"
        );
    }

    let still = source
        .replace("Viewfinder as camera-view, ", "")
        .lines()
        .filter(|line| !line.contains("camera-view"))
        .map(|line| format!("{line}\n"))
        .collect::<String>();
    diagnostics(&build(&still), 0);
    let plan = exact_plan::Plan::decode(&fs::read(&file).unwrap()).unwrap();
    assert!(plan.views.is_empty());
    assert_eq!(
        contract::reached_module_slices(&plan),
        [("@exact/media".into(), "camera".into())]
    );
    for target in ["ios", "android"] {
        let errors = contract::check_plan_target(&plan, target, None, &file).unwrap_err();
        assert!(errors.iter().any(|e| e.message.contains("Viewfinder")));
    }
    app.write(
        "app.contract",
        &still.replace("takePhoto", "takeStillPhoto"),
    );
    diagnostics(&app.run(PLAIN), 0);
    let plan = exact_plan::Plan::decode(&fs::read(&file).unwrap()).unwrap();
    let errors = contract::check_plan_target(&plan, "ios", None, &file).unwrap_err();
    let standalone = exact_module_schema::local::standalone_ios_refusals(&plan).collect::<Vec<_>>();
    assert!(
        standalone.is_empty()
            && errors.iter().all(|e| !e.message.contains("Viewfinder"))
            && errors
                .iter()
                .any(|e| e.message.contains("Android") && e.message.contains("takePhoto")),
        "{standalone:?} {errors:?}"
    );
}

#[test]
fn browser_panel_selects_only_the_appkit_slice_and_checks_saved_plans() {
    let app = App::new("browser-panel");
    let source = r#"use Browser as browser-tab from "@exact/webview"
component App:
  view:
    browser-tab src="http://127.0.0.1:8080/" height=120
"#;
    app.write(
        "app.json",
        r#"{"app":{"id":"example.panel","name":"Panel"},"packages":["@exact/webview"]}"#,
    );
    app.write("app.contract", source);
    let build = |target| {
        app.run(&[
            "app.contract",
            "--target",
            target,
            "--json",
            "-o",
            "out.plan",
        ])
    };
    diagnostics(&build("macos"), 0);
    let file = app.0.join("out.plan");
    let mut plan = exact_plan::Plan::decode(&fs::read(&file).unwrap()).unwrap();
    assert_eq!(
        contract::reached_module_slices(&plan),
        [("@exact/webview".into(), "browser".into())]
    );
    contract::check_plan_target(&plan, "macos", None, &file).unwrap();
    for target in ["android", "ios", "web", "linux", "windows", "tvos"] {
        let errors = contract::preflight(&app.0, Some(target)).unwrap_err();
        assert_eq!(errors.len(), 1, "{target}: {errors:?}");
        assert_eq!(errors[0].code, "contract-module-target-unsupported");
        assert!(errors[0].remedy.contains("Browser") && errors[0].remedy.contains("macOS"));
        assert_eq!(
            contract::check_plan_target(&plan, target, None, &file).unwrap_err()[0].id,
            "contract-module-target-unsupported"
        );
    }
    plan.views[0].extension = plan.views[0].tag;
    assert!(contract::check_plan_target(&plan, "macos", None, &file).is_err());
    app.write(
        "app.json",
        r#"{"app":{"id":"example.panel","name":"Empty"}}"#,
    );
    app.write(
        "app.contract",
        "component App:\n  view:\n    text \"No tabs\"\n",
    );
    diagnostics(&build("macos"), 0);
    assert!(contract::reached_module_slices(
        &exact_plan::Plan::decode(&fs::read(&file).unwrap()).unwrap()
    )
    .is_empty());
}
