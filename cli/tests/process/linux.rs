use std::{fs, os::unix::fs::PermissionsExt, process::Command};

#[test]
fn seeded_persist_requires_the_plain_presenter_to_verify_the_package() {
    let dir = tempfile::tempdir_in(env!("CARGO_TARGET_TMPDIR")).unwrap();
    let root = dir.path();
    let cli = root.join("exact");
    fs::hard_link(env!("CARGO_BIN_EXE_exact"), &cli).unwrap();
    let plain = exact_linux_api::Provider::Plain;
    let presenter = root.join(plain.runner());
    let script = format!(
        r#"#!/bin/sh
case "$1" in
    --protocol) echo '{}' ;;
    --verify) echo 'unsupported settings' >&2; exit 1 ;;
    *) exit 2 ;;
esac
"#,
        plain.protocol()
    );
    fs::write(&presenter, script).unwrap();
    fs::set_permissions(&presenter, fs::Permissions::from_mode(0o700)).unwrap();
    fs::write(
        root.join("app.json"),
        r#"{"app":{"id":"org.example.counter","name":"Counter"}}"#,
    )
    .unwrap();
    let build = |suffix: &str| {
        let source = format!("component App:\n  state n = 0{suffix}\n  view:\n    text `${{n}}`\n");
        fs::write(root.join("app.contract"), source).unwrap();
        Command::new(&cli)
            .current_dir(root)
            .args(["build", "linux", "--json"])
            .output()
            .unwrap()
    };
    assert!(build("").status.success());
    let refused = build(" persist");
    assert!(!refused.status.success());
    let reply: serde_json::Value = serde_json::from_slice(&refused.stdout).unwrap();
    assert!(
        reply["findings"][0]["message"]
            .as_str()
            .unwrap()
            .contains("unsupported settings"),
        "{reply}"
    );
}

#[test]
fn seeded_an_optional_part_needs_a_presenter_that_links_it() {
    let dir = tempfile::tempdir_in(env!("CARGO_TARGET_TMPDIR")).unwrap();
    let root = dir.path();
    let cli = root.join("exact");
    fs::hard_link(env!("CARGO_BIN_EXE_exact"), &cli).unwrap();
    let app = r#"{"app":{"id":"org.example.parts","name":"Parts"}}"#;
    fs::write(root.join("app.json"), app).unwrap();
    let commands = exact_linux_api::Provider::Commands;
    let build = |provider: exact_linux_api::Provider, view: &str, answer: &str| {
        let script = format!("#!/bin/sh\necho '{}{answer}'\n", provider.protocol());
        let presenter = root.join(provider.runner());
        fs::write(&presenter, script).unwrap();
        fs::set_permissions(&presenter, fs::Permissions::from_mode(0o700)).unwrap();
        let source = format!("component App:\n  view:\n    column:\n      {view}\n");
        let source = match view.contains("countdown") {
            true => source
                .replace(
                    "component",
                    "source due() -> string:\n  url \"https://a.test/\"\ncomponent",
                )
                .replace("  view", "  resource next = due() as shape string\n  view"),
            false => source,
        };
        fs::write(root.join("app.contract"), source).unwrap();
        let output = Command::new(&cli)
            .current_dir(root)
            .args(["build", "linux", "--json"])
            .output()
            .unwrap();
        String::from_utf8(output.stdout).unwrap()
    };
    let desktop = exact_linux_api::Provider::Plain;
    let file = r#"button "Away" -exact-menu="file""#;
    let status = r#"button "Away" -exact-menu="status""#;
    let canvas = r#"canvas surface=meter width=100 height=40"#;
    let page = r#"iframe "https://example.invalid/" sandbox="" height=200"#;
    let reads = exact_linux_api::Provider::Reads;
    let countdown = r#"time datetime=1700000300000 format="countdown""#;
    for (provider, view, answer) in [
        (reads, countdown, "+clock"),
        (commands, file, ""),
        (commands, file, "+tray+reader"),
        (commands, status, "+tray"),
        (commands, status, "+tray+reader"),
        (desktop, page, "+reader"),
        (desktop, page, "+tray+reader"),
    ] {
        let reply = build(provider, view, answer);
        assert!(reply.contains(provider.runner()), "{reply}");
        assert!(!reply.contains("Cargo feature"), "{reply}");
    }
    for (provider, view, answer, feature) in [
        (commands, status, "", "`tray`"),
        (commands, status, "+reader", "`tray`"),
        (reads, countdown, "+tray", "`wall-clock`"),
        (desktop, page, "", "`reader`"),
        (desktop, page, "+tray", "`reader`"),
        (desktop, canvas, "+tray+reader", "`surfaces`"),
    ] {
        let rows = if view == canvas {
            r#","surfaces":{"meter":"meter::Meter"}"#
        } else {
            ""
        };
        let app = format!("{}{rows}}}", &app[..app.len() - 1]);
        fs::write(root.join("app.json"), app).unwrap();
        let refused = build(provider, view, answer);
        let repair = format!("Install it again with the {feature} Cargo feature");
        assert!(refused.contains(&repair), "{refused}");
    }
}

#[test]
fn a_presenter_that_reports_no_failed_import_is_refused() {
    let dir = tempfile::tempdir_in(env!("CARGO_TARGET_TMPDIR")).unwrap();
    let root = dir.path();
    let cli = root.join("exact");
    fs::hard_link(env!("CARGO_BIN_EXE_exact"), &cli).unwrap();
    let app = r#"{"app":{"id":"org.example.import","name":"Import"}}"#;
    fs::write(root.join("app.json"), app).unwrap();
    let source = r#"component App:
  state problem = ""
  action failed(message: string):
    problem = message
  view:
    column:
      input type="file" error=failed aria-label="Import"
      text problem
"#;
    fs::write(root.join("app.contract"), source).unwrap();
    let commands = exact_linux_api::Provider::Commands;
    let current = commands.protocol();
    let word = current.split('/').nth(1).unwrap();
    let build = |protocol: &str| {
        let presenter = root.join(commands.runner());
        fs::write(&presenter, format!("#!/bin/sh\necho '{protocol}'\n")).unwrap();
        fs::set_permissions(&presenter, fs::Permissions::from_mode(0o700)).unwrap();
        let output = Command::new(&cli)
            .current_dir(root)
            .args(["build", "linux", "--json"])
            .output()
            .unwrap();
        let reply = String::from_utf8(output.stdout).unwrap();
        (output.status.success(), reply)
    };
    let (built, reply) = build(&current);
    assert!(built, "{reply}");
    // `gtk4-v17` is the last word of the presenters without the event.
    let (built, reply) = build(&current.replace(word, "gtk4-v17"));
    assert!(!built, "{reply}");
    assert!(
        reply.contains("install the matching Linux toolchain"),
        "{reply}"
    );
}

#[test]
fn seeded_a_game_needs_no_part_for_app_surfaces() {
    let dir = tempfile::tempdir_in(env!("CARGO_TARGET_TMPDIR")).unwrap();
    let root = dir.path();
    let cli = root.join("exact");
    fs::hard_link(env!("CARGO_BIN_EXE_exact"), &cli).unwrap();
    let game = concat!(env!("CARGO_MANIFEST_DIR"), "/../apps/chronobounce");
    for file in ["app.contract", "app.json"] {
        fs::copy(format!("{game}/{file}"), root.join(file)).unwrap();
    }
    let world = exact_linux_api::World::ChronoBounce;
    let protocol = exact_linux_api::Provider::World(world).protocol();
    let presenter = root.join(world.runner());
    fs::write(&presenter, format!("#!/bin/sh\necho '{protocol}'\n")).unwrap();
    fs::set_permissions(&presenter, fs::Permissions::from_mode(0o700)).unwrap();
    let files = presenter.with_extension("files");
    fs::create_dir(&files).unwrap();
    for name in world.files() {
        fs::write(files.join(name), "").unwrap();
    }
    let output = Command::new(&cli)
        .current_dir(root)
        .args(["build", "linux", "--json"])
        .output()
        .unwrap();
    let reply = String::from_utf8(output.stdout).unwrap();
    assert!(output.status.success(), "{reply}");
}
