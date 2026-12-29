use std::fs;

#[test]
fn seeded_macos_account_selects_one_archive_and_its_own_startup() {
    use super::{compile_presented_app, emit_links, host_sources, root, MacosAppConfig};
    let work = tempfile::tempdir().unwrap();
    let mut account = None;
    for name in ["notes/release", "hello", "notes", "notes/fixtures/local"] {
        let dir = root().join("apps").join(name);
        let app = compile_presented_app(&dir, None, false).unwrap();
        let expected = name == "notes/release";
        for release in [false, true] {
            let mut config = MacosAppConfig::load(&dir).unwrap();
            let mut selected = app.select(&mut config, release);
            let local = name == "notes/fixtures/local";
            assert_eq!(selected.origin, local || expected, "{name}");
            assert_eq!(selected.archive_plan.piece == "origin", local, "{name}");
            if selected.origin {
                assert!(!selected.no_std && !selected.tier2 && !selected.custom_fonts);
                assert!(!selected.archive_plan.ibex_carrier && !selected.archive_plan.tier2);
            }
            if expected {
                assert_eq!(config.url_schemes, ["com.exact.notebookauth"]);
                assert!(!selected.transport && !selected.worker_engine && !selected.multi_window);
                account = selected.account.clone();
            }
            let matches = |s: &super::SelectedPlan| {
                let (header, swift) = emit_links(s);
                let paths = host_sources(s, work.path(), false);
                let has = |file: &str| paths.iter().any(|p| p.ends_with(file));
                [
                    s.archive_plan.piece == "account-origin",
                    has("AccountStartup.swift"),
                    has("AccountOriginHost.swift"),
                    has("AuthHost.swift"),
                    header.contains("exact_account_origin_begin"),
                    swift.contains("MacAccountStartup.begin"),
                    swift.contains(super::ACCOUNT_SIGNING_REMEDY),
                    swift.contains("let queryAppScrollQuiet = exact_account_view_scroll_quiet"),
                    swift.contains("closeAuthHost(host)"),
                    swift.contains("com.exact.notebookauth:/oauth"),
                ]
                .into_iter()
                .all(|found| found == expected)
                    && (!expected
                        || (!has("OriginStartup.swift")
                            && !swift.contains("exact_origin_view_")
                            && !swift.contains("MacTransportHost")))
            };
            assert!(matches(&selected), "{name}, release={release}");
            if selected.origin {
                selected.haptic_commands = true;
                let owner = if expected { "account" } else { "origin" };
                let drain = format!("let takeHapticCommands = exact_{owner}_view_take_haptics\n");
                assert!(emit_links(&selected).1.contains(&drain), "{name}");
            }
            // Drop the hooks from the account build or leak them into another product.
            selected.account = if expected { None } else { account.clone() };
            assert!(!matches(&selected), "{name}");
        }
    }
}

/// Add a link or a button that runs the given action to the release editor.
#[cfg(test)]
fn editor_with(app: &std::path::Path, line: &str) -> std::path::PathBuf {
    if line.starts_with("link ") {
        return editor_control(
            app,
            "",
            &format!("        {line}:\n          text \"Other\"\n"),
        );
    }
    editor_control(
        app,
        &format!("  action other:\n    {line}\n"),
        "        button \"Other\" press=other\n",
    )
}

fn editor_control(app: &std::path::Path, action: &str, control: &str) -> std::path::PathBuf {
    let notes = super::root().join("apps/notes/release");
    fs::copy(notes.join("app.json"), app.join("app.json")).unwrap();
    let mut source = fs::read_to_string(notes.join("app.contract")).unwrap();
    for (at, more) in [
        ("  action signOut:\n", action),
        ("        button \"Sign out\"", control),
    ] {
        assert_eq!(source.matches(at).count(), 1);
        source = source.replace(at, &format!("{more}{at}"));
    }
    let path = app.join("app.contract");
    fs::write(&path, source).unwrap();
    path
}

/// Account windows sample the language at launch and use no local collection observer.
#[test]
fn a_macos_account_app_links_the_regional_settings_only_for_its_tables() {
    use super::{compile_presented_app, MacosAppConfig};
    let app = tempfile::tempdir().unwrap();
    let path = editor_with(app.path(), "draftText = wall.formatLocale");
    let source = fs::read_to_string(&path).unwrap();
    let clock = "type Clock = {";
    assert!(source.contains(clock));
    fs::write(
        &path,
        source.replace(clock, "type Clock = { formatLocale: string,"),
    )
    .unwrap();
    for tables in [false, true] {
        if tables {
            fs::create_dir(app.path().join("strings")).unwrap();
            fs::write(app.path().join("strings/en.json"), "{}").unwrap();
            fs::write(app.path().join("strings/de.json"), "{}").unwrap();
        }
        let compiled = contract::compile_path_collection_mapped(&path).unwrap();
        crate::admit::admit_collection(&compiled).unwrap();
        let presented = compile_presented_app(app.path(), None, false).unwrap();
        for release in [false, true] {
            let mut config = MacosAppConfig::load(app.path()).unwrap();
            let selected = presented.select(&mut config, release);
            assert!(selected.account.is_some());
            assert_eq!(selected.archive_plan.localized, tables);
            let (header, swift) = super::emit_links(&selected);
            assert_eq!(swift.contains("func exactMacLocale("), tables);
            assert!(!header.contains("exact_origin_view_refresh_wall_clock"));
        }
    }
}

/// The windows of an account app share its origin, and an app with one window links nothing for it.
#[test]
fn a_macos_account_app_that_can_open_another_window_shares_its_origin() {
    use super::{compile_presented_app, emit_links, host_sources, MacosAppConfig};
    let work = tempfile::tempdir().unwrap();
    for (line, several) in [
        ("nav = push(nav, path(\"note\", \"other\"))", false),
        ("openWindow(path(\"note\", \"other\"), reuse=false)", true),
        (r#"link href="/notes/42" target="_blank""#, true),
    ] {
        let app = tempfile::tempdir().unwrap();
        let path = editor_with(app.path(), line);
        let compiled = contract::compile_path_collection_mapped(&path).unwrap();
        crate::admit::admit_collection(&compiled).unwrap();
        let presented = compile_presented_app(app.path(), None, false).unwrap();
        for release in [false, true] {
            let mut config = MacosAppConfig::load(app.path()).unwrap();
            let selected = presented.select(&mut config, release);
            let (header, swift) = emit_links(&selected);
            let sources = host_sources(&selected, work.path(), false);
            if line.starts_with("link ") {
                assert!(!selected.hrefs, "account links must reach Core as presses");
            }
            let begins = |name: &str| swift.contains(&format!("{name}.begin(in: host)"));
            let found = [
                selected.archive_plan.account_windows,
                ["AccountWindows.swift", "MacAccountWindows.swift"]
                    .iter()
                    .all(|name| sources.iter().any(|p| p.ends_with(name))),
                header.contains("exact_account_origin_open_window"),
                begins("MacAccountWindows"),
                swift.contains("MacAccountWindows.open(askedBy: host)"),
                !begins("MacAccountStartup"),
                !swift.contains("exact_account_origin_mount("),
                !swift.contains("func drainAppWindowIntents(_ host: SessionView) {}"),
            ];
            assert_eq!(found, [several; 8], "{line}, release={release}");
        }
    }
}

/// An app with a collection reports the insets of its scroll views to its own view.
#[test]
fn a_macos_collection_app_binds_the_scroll_entries_of_its_own_view() {
    use super::{compile_presented_app, emit_links, MacosAppConfig};
    let asks = "draftText = (match scrollMetrics(\"list\") { case some(m) => `${m.scrollTop}`, case none => \"\" })";
    for (line, reads) in [(asks, true), ("draftText = \"\"", false)] {
        let app = tempfile::tempdir().unwrap();
        let path = editor_with(app.path(), line);
        let compiled = contract::compile_path_collection_mapped(&path).unwrap();
        crate::admit::admit_collection(&compiled).unwrap();
        let presented = compile_presented_app(app.path(), None, false).unwrap();
        let mut config = MacosAppConfig::load(app.path()).unwrap();
        let mut selected = presented.select(&mut config, true);
        for owner in ["account", "origin"] {
            if owner == "origin" {
                selected.account = None;
            }
            let (header, swift) = emit_links(&selected);
            assert_eq!(swift.contains("func macControlMetrics("), owner == "origin");
            for entry in ["next_scroll_sample", "update_scroll_geometry"] {
                let own = format!("exact_{owner}_view_{entry}");
                let bound = format!("let exact_session_{entry} = {own}\n");
                let found = [
                    swift.contains(&bound),
                    header.contains(&format!("int32_t {own}(")),
                    swift.contains("final class MacScrollGeometry"),
                ];
                assert_eq!(found, [selected.scroll; 3], "{owner} {entry} reads={reads}");
            }
        }
    }
}

/// Document windows and a window that stays when it closes need what the account's windows lack,
/// and so does a window's name.
#[test]
fn a_macos_account_app_is_refused_the_windows_that_it_cannot_have() {
    for placement in [r#"window="tab""#, r#"window="separate""#] {
        let app = tempfile::tempdir().unwrap();
        let path = editor_with(app.path(), &format!(r#"link href="/notes/42" {placement}"#));
        let compiled = contract::compile_path_collection_mapped(&path).unwrap();
        let error = crate::admit::admit_collection(&compiled).unwrap_err();
        assert!(
            error.contains(placement) && error.contains(r#"target="_blank""#),
            "{error}"
        );
    }
    for link in [
        r#"link href="https://example.org/" target="_blank""#,
        r#"link href="/notes/42""#,
    ] {
        let app = tempfile::tempdir().unwrap();
        let path = editor_with(app.path(), link);
        let compiled = contract::compile_path_collection_mapped(&path).unwrap();
        let error = crate::admit::admit_collection(&compiled).unwrap_err();
        assert!(error.contains("internal link"), "{error}");
    }
    let opens = "openWindow(path(\"note\", \"other\"))";
    let stays = "nav = push(nav, path(\"note\", \"other\"))";
    let kept = |on: bool| {
        (
            "\"window\": {",
            format!("\"window\": {{ \"keepRunning\": {on},"),
        )
    };
    let documents = r#""launch_handler": { "client_mode": "navigate-new" }, "auth": {"#;
    let same = || ("\"auth\": {", "\"auth\": {".to_owned());
    let named = [
        (
            "type Clock = {",
            "type Page = {\n  name: string,\n}\n\ntype Clock = {",
        ),
        (
            "  mutation signInAttempt",
            "  resource page = exactPage() as shape Page\n  mutation signInAttempt",
        ),
        (
            "        button \"Sign out\"",
            "        text page.name\n        button \"Sign out\"",
        ),
    ];
    for (line, manifest, name, why) in [
        (opens, kept(false), false, ""),
        (opens, kept(true), false, "supports plain windows"),
        (
            opens,
            ("\"auth\": {", documents.into()),
            false,
            "supports plain windows",
        ),
        (opens, same(), true, "Remove `exactPage().name`"),
        (stays, same(), true, ""),
    ] {
        let app = tempfile::tempdir().unwrap();
        let path = editor_with(app.path(), line);
        let file = app.path().join("app.json");
        let text = fs::read_to_string(&file).unwrap();
        assert_eq!(text.matches(manifest.0).count(), 1, "{}", manifest.0);
        fs::write(&file, text.replace(manifest.0, &manifest.1)).unwrap();
        if name {
            let mut source = fs::read_to_string(&path).unwrap();
            for (at, more) in named {
                assert_eq!(source.matches(at).count(), 1, "{at}");
                source = source.replace(at, more);
            }
            fs::write(&path, source).unwrap();
        }
        let compiled = contract::compile_path_collection_mapped(&path).unwrap();
        let refused = crate::admit::admit_collection(&compiled)
            .err()
            .unwrap_or_default();
        assert_eq!(
            refused.is_empty(),
            why.is_empty(),
            "{line} {manifest:?}: {refused}"
        );
        assert!(refused.contains(why), "{refused}");
    }
}

#[test]
fn seeded_macos_capture_entitlements_remain_independent_of_apple_sign_in() {
    let mut packages = super::local::Packages::default();
    for camera in [false, true] {
        for microphone in [false, true] {
            packages.entitlements.clear();
            let mut keys = String::new();
            for (granted, name) in [
                (microphone, "com.apple.security.device.audio-input"),
                (camera, "com.apple.security.device.camera"),
            ] {
                if granted {
                    packages.entitlements.insert(name);
                    keys += &format!("<key>{name}</key><true/>");
                }
            }
            packages.apple_sign_in = false;
            assert_eq!(
                crate::plist::module_entitlements(&packages, "test.probe", true, &[]),
                format!(
                    r#"<?xml version="1.0" encoding="UTF-8"?><plist version="1.0"><dict>{keys}</dict></plist>"#
                )
            );
            packages.apple_sign_in = true;
            let xml = crate::plist::module_entitlements(&packages, "test.probe", true, &[]);
            assert!(xml.contains(&keys));
            assert_eq!(xml.matches("com.apple.developer.applesignin").count(), 1);
        }
    }
}

#[cfg(target_os = "macos")]
#[test]
fn seeded_macos_grants_require_external_signing_before_staging() {
    let app = tempfile::tempdir().unwrap();
    let root = app.path();
    let module = root.join("modules/probe");
    fs::create_dir_all(module.join("macos")).unwrap();
    fs::write(module.join("macos/Probe.swift"), "").unwrap();
    fs::write(
        module.join("module.contract"),
        "module:\n  requires signin.apple\n  async read() -> string\n",
    )
    .unwrap();
    let manifest = root.join("app.json");
    let approved = r#"{"app":{"id":"test.probe","name":"Probe"},"packages":["local/probe"],"grants":["signin.apple"]}"#;
    fs::write(&manifest, approved).unwrap();
    let entry = root.join("app.contract");
    fs::write(&entry, "component App:\n  view:\n    text \"Hello\"\n").unwrap();

    // A file in place of the output directory stops admitted builds before Xcode.
    let build = |release, unsigned, signing_identity| {
        super::build_app(
            root,
            &super::MacosBuildOptions {
                release,
                unsigned,
                signing_identity,
                out_dir: Some(entry.clone()),
                ..Default::default()
            },
        )
        .unwrap_err()
    };
    let staging = build(false, false, None);
    assert!(staging.contains("app.contract/work"), "{staging}");
    let mut unused: serde_json::Value = serde_json::from_str(approved).unwrap();
    unused["host"]["macos"]["resources"] = serde_json::json!([
        {"from":"missing.txt", "to":"Resources/hello.txt"}
    ]);
    fs::write(&manifest, unused.to_string()).unwrap();
    let plan = |release, bundle_id_override| {
        let mut result = serde_json::json!({});
        let mut blockers = Vec::new();
        let options = super::MacosBuildOptions {
            unsigned: true,
            bundle_id_override,
            release,
            ..Default::default()
        };
        super::record_signing_plan(&mut result, root, &options, false, &mut blockers).unwrap();
        assert!(blockers.is_empty());
        result
    };
    assert!(plan(false, None).get("entitlements").is_none());
    fs::write(
        &entry,
        r#"use read from "local/probe"
component App:
  mutation answer as shape string
  action start:
    send answer = read()
  view:
    button "Read" press=start
"#,
    )
    .unwrap();
    fs::write(&manifest, approved.replace("\"signin.apple\"", "")).unwrap();
    let missing = build(false, false, None);
    assert!(
        missing.contains("[manifest-grant-missing]") && missing.contains("signin.apple"),
        "{missing}"
    );

    let mut mixed: serde_json::Value = serde_json::from_str(approved).unwrap();
    mixed["host"]["macos"]["appGroups"] = serde_json::json!(["ABC1234567.shared"]);
    fs::write(&manifest, mixed.to_string()).unwrap();
    let mut blockers = Vec::new();
    let mut result = serde_json::json!({});
    super::record_signing_plan(&mut result, root, &Default::default(), false, &mut blockers)
        .unwrap();
    assert_eq!(blockers, [build(false, false, None)]);
    fs::write(&manifest, approved).unwrap();
    let result = plan(false, None);
    let xml = result["entitlements"].as_str().unwrap();
    assert!(xml.contains(
        "<key>com.apple.developer.applesignin</key><array><string>Default</string></array>"
    ));
    assert_eq!(xml.matches("<key>").count(), 1);
    for release in [false, true] {
        assert_eq!(build(release, true, None), staging);
    }
    for why in [
        build(false, false, None),
        build(true, false, None),
        build(true, false, Some("Example".into())),
        super::build_or_stamp_dev_host(root, &entry).unwrap_err(),
    ] {
        for detail in [
            "--unsigned",
            "provisioning profile",
            "Mac development",
            "Mac App Store",
            "Developer ID",
            r#"com.apple.developer.applesignin = ["Default"]"#,
        ] {
            assert!(why.contains(detail), "{why}");
        }
    }
    fs::write(
        module.join("module.contract"),
        "module:\n  requires device.icloud-documents\n  async read() -> string\n",
    )
    .unwrap();
    for (grant, container) in [
        (
            "device.icloud-documents iCloud.org.shared",
            "iCloud.org.shared",
        ),
        ("device.icloud-documents", "iCloud.test.probe"),
    ] {
        fs::write(&manifest, approved.replace("signin.apple", grant)).unwrap();
        let result = plan(false, None);
        let xml = result["entitlements"]
            .as_str()
            .expect("iCloud signing plan");
        for key in [
            "icloud-container-identifiers",
            "ubiquity-container-identifiers",
        ] {
            assert!(xml.contains(&format!("<key>com.apple.developer.{key}</key><array><string>{container}</string></array>")), "{xml}");
        }
        let overridden = plan(false, Some("org.example.alt".into()));
        assert_eq!(
            overridden["entitlements"],
            xml.replace("iCloud.test.probe", "iCloud.org.example.alt")
        );
        assert!(xml.contains("<string>CloudDocuments</string>"));
        assert!(xml.contains("<string>Development</string>"));
        assert_eq!(
            plan(true, None)["entitlements"],
            xml.replace("Development", "Production")
        );
        assert_eq!(build(true, true, None), staging);
        for why in [
            build(false, false, None),
            super::build_or_stamp_dev_host(root, &entry).unwrap_err(),
        ] {
            assert!(
                why.contains("--unsigned") && why.contains("iCloud Documents"),
                "{why}"
            );
        }
    }
    for documents in [false, true] {
        let mut grants = vec!["device.cloudkit"];
        if documents {
            grants.push("device.icloud-documents");
        }
        let requires = grants.join("\n  requires ");
        fs::write(
            module.join("module.contract"),
            format!("module:\n  requires {requires}\n  async read() -> string\n"),
        )
        .unwrap();
        grants[0] = "device.cloudkit iCloud.org.shared";
        fs::write(
            &manifest,
            approved.replace(
                "[\"signin.apple\"]",
                &serde_json::to_string(&grants).unwrap(),
            ),
        )
        .unwrap();
        let plan = plan(true, None);
        let xml = plan["entitlements"].as_str().unwrap();
        for value in ["CloudKit", "iCloud.org.shared", "Production"] {
            assert!(xml.contains(&format!("<string>{value}</string>")), "{xml}");
        }
        assert_eq!(xml.contains("CloudDocuments"), documents);
        assert_eq!(xml.contains("iCloud.test.probe"), documents);
        assert_eq!(xml.matches("icloud-services").count(), 1);
        assert!(build(false, false, None).contains("CloudKit"));
        assert_eq!(build(true, true, None), staging);
    }
}

#[test]
fn a_plan_names_the_signing_that_an_account_app_refuses() {
    let app = super::root().join("apps/notes/release");
    for identity in [None, Some("test".to_owned())] {
        let options = super::MacosBuildOptions {
            release: true,
            signing_identity: identity.clone(),
            ..Default::default()
        };
        let mut blockers = Vec::new();
        super::record_signing_plan(
            &mut serde_json::json!({}),
            &app,
            &options,
            false,
            &mut blockers,
        )
        .unwrap();
        assert_eq!(blockers.len(), usize::from(identity.is_some()));
        assert!(blockers.iter().all(|why| why.contains("--unsigned")));
    }
}

#[cfg(target_os = "macos")]
#[test]
fn seeded_macos_account_refuses_identity_only_signing_before_staging() {
    let output = tempfile::NamedTempFile::new().unwrap();
    let options = super::MacosBuildOptions {
        release: true,
        signing_identity: Some("test".into()),
        out_dir: Some(output.path().into()),
        ..Default::default()
    };
    let dir = super::root().join("apps/notes/release");
    let why = super::build_app(&dir, &options).unwrap_err();
    assert!(
        why.contains("Sign-in unavailable") && why.contains("provisioning profile"),
        "{why}"
    );
    assert!(why.contains("--unsigned"), "{why}");
}

#[cfg(target_os = "macos")]
#[test]
fn seeded_macos_account_requires_a_private_keychain_group() {
    let dir = tempfile::tempdir().unwrap();
    let main = dir.path().join("main.swift");
    fs::write(
        &main,
        r#"
import Foundation
import Security

// Give the ad hoc probe a valid private group. Only its code signature should refuse it.
func SecTaskCopyValuesForEntitlements(
  _ task: SecTask, _ names: CFArray, _ error: UnsafeMutablePointer<Unmanaged<CFError>?>?
) -> CFDictionary? {
  ["com.apple.application-identifier": app] as CFDictionary
}
let id = "com.exact.notes"
let app = "PREFIX." + id
let allows = MacAccountSigning.privateGroup
precondition(!MacAccountSigning.allows(id))
precondition(allows(id, app, nil))
precondition(allows(id, app, [app]))
precondition(!allows(id, nil, nil))
precondition(!allows(id, "PREFIX.other." + id, nil))
precondition(!allows(id, app, ["PREFIX.shared", app]))
precondition(!allows(id, app, ["PREFIX.shared"]))
precondition(!allows(id, app, app))
"#,
    )
    .unwrap();
    let probe = dir.path().join("probe");
    let compiled = std::process::Command::new("xcrun")
        .args(["swiftc", "../../apple/auth/swift/AccountSigning.swift"])
        .arg(main)
        .arg("-o")
        .arg(&probe)
        .status()
        .unwrap();
    assert!(compiled.success());
    assert!(std::process::Command::new(probe)
        .status()
        .unwrap()
        .success());
}

/// The account startup's `startup` sources with the check `main`, as one program; none when they do not
/// compile.
#[cfg(target_os = "macos")]
fn account_check(
    dir: &std::path::Path,
    startup: &[std::path::PathBuf],
    main: &str,
) -> std::path::PathBuf {
    let plist = dir.join("Info.plist");
    let id =
        "<plist><dict><key>CFBundleIdentifier</key><string>com.exact.notes</string></dict></plist>";
    fs::write(&plist, id).unwrap();
    let probe = dir.join(main);
    let linker = ["-sectcreate", "__TEXT", "__info_plist"];
    let compiled = std::process::Command::new("xcrun")
        .args(["swiftc", "tests/account/Doubles.swift"])
        .arg(format!("tests/account/{main}.swift"))
        .args(startup)
        .args(linker.iter().flat_map(|arg| ["-Xlinker", arg]))
        .arg("-Xlinker")
        .arg(plist)
        .arg("-o")
        .arg(&probe)
        .status()
        .unwrap();
    assert!(compiled.success(), "{main}");
    probe
}

#[cfg(target_os = "macos")]
fn exits(probe: &std::path::Path, mode: &str) -> Option<i32> {
    let mut command = std::process::Command::new(probe);
    command.arg(mode).status().unwrap().code()
}

#[cfg(target_os = "macos")]
const STARTUP: &str = "../../apple/account-origin/swift/AccountStartup.swift";

#[cfg(target_os = "macos")]
#[test]
fn seeded_macos_account_retires_the_view_before_another_login() {
    let dir = tempfile::tempdir().unwrap();
    let probe = account_check(dir.path(), &[STARTUP.into()], "Mount");
    assert_eq!(exits(&probe, "unsigned"), Some(0));
    assert_eq!(exits(&probe, "swap"), Some(0));
    assert_eq!(exits(&probe, "keep-old-view"), Some(2));
}

/// Every window's page is gone before the origin may answer a change of login, and none goes back
/// to a place of the login that ended.
#[cfg(target_os = "macos")]
#[test]
fn seeded_macos_account_windows_leave_together() {
    let sources = ["AccountWindows.swift", "MacAccountWindows.swift"].map(|name| {
        let path = std::path::Path::new("../../apple/account-origin/swift").join(name);
        (name, fs::read_to_string(path).unwrap())
    });
    let gone = "    exact_account_origin_views_gone(origin)\n";
    let place = "      windows[id]?.url = \"/\"\n";
    for (from, to, code) in [
        ("", "", Some(0)),
        ("    left()\n", &*format!("    left()\n{gone}"), Some(2)),
        (place, "", Some(3)),
        ("    if windows.isEmpty { finish() }\n", "", Some(4)),
        ("    sheets.forEach(endSheet)\n", "", Some(2)),
        ("    Self.registry()?.forgetRequests()\n", "", Some(2)),
        (
            "    while let session = host.session, !host.retired {\n",
            "    guard let session = host.session else { return }\n    while true {\n",
            Some(5),
        ),
    ] {
        let dir = tempfile::tempdir().unwrap();
        let mut startup = vec![STARTUP.into()];
        let mut found = 0;
        for (name, source) in &sources {
            found += source.matches(from).count();
            startup.push(dir.path().join(name));
            fs::write(startup.last().unwrap(), source.replacen(from, to, 1)).unwrap();
        }
        assert!(from.is_empty() || found == 1, "{found} of {from:?}");
        let probe = account_check(dir.path(), &startup, "Windows");
        assert_eq!(exits(&probe, "swap"), code, "without {from:?}");
    }
}

#[test]
fn staged_bundle_declares_the_apps_languages() {
    use super::{compile_presented_app, MacosAppConfig};
    use serde_json::json;

    let work = tempfile::tempdir().unwrap();
    let app = work.path();
    let contents = app.join("Contents");
    fs::create_dir_all(contents.join("Resources")).unwrap();
    fs::write(
        app.join("app.contract"),
        "component App:\n  view:\n    text \"Shop\"\n",
    )
    .unwrap();
    let stage = |keys, expected: &[&str]| {
        let doc = json!({
            "app": {"id": "com.example.shop", "name": "Shop"}, "lang": "de",
            "host": {"macos": {"infoPlist": keys}}
        });
        fs::write(app.join("app.json"), doc.to_string()).unwrap();
        let config = MacosAppConfig::load(app).unwrap();
        let presented = compile_presented_app(app, None, false).unwrap();
        presented.stage(app, &contents, &config).unwrap();
        let xml = fs::read_to_string(contents.join("Info.plist")).unwrap();
        let strings: String = expected
            .iter()
            .map(|tag| format!("<string>{tag}</string>"))
            .collect();
        let languages = format!("<key>CFBundleLocalizations</key><array>{strings}</array>");
        let region = format!(
            "<key>CFBundleDevelopmentRegion</key><string>{}</string>",
            expected[0]
        );
        assert_eq!(xml.matches("<key>CFBundleLocalizations</key>").count(), 1);
        assert!(xml.contains(&languages) && xml.contains(&region), "{xml}");
    };
    stage(json!({}), &["de"]);
    fs::create_dir(app.join("strings")).unwrap();
    for tag in ["en", "ja"] {
        fs::write(app.join(format!("strings/{tag}.json")), "{}").unwrap();
    }
    stage(json!({}), &["en", "ja"]);
    stage(
        json!({"CFBundleLocalizations": ["fr", "ja"]}),
        &["fr", "ja"],
    );
}

#[test]
fn seeded_an_app_sets_only_the_keys_that_the_mac_build_does_not_write() {
    use crate::{plist::render_plan_plist, MacosAppConfig};
    let app = |keys: serde_json::Value| {
        let doc = serde_json::json!({
            "app": {"id": "com.example.shop", "name": "Shop"}, "lang": "de",
            "protocol_handlers": [{"protocol": "shop", "url": "/open?u=%s"}],
            "host": {"macos": {
                "activationPolicy": "accessory", "infoPlist": keys,
                "appTransportSecurity": {"allowsLocalNetworking": true}, "workspace": {
                    "panes": ["a", "b"], "dividers": ["c"], "rows": "d",
                    "documentField": "e", "documentTitle": "f"
                },
                "document": {"name": "List", "type": "com.example.list", "extension": "list"}
            }}
        });
        MacosAppConfig::parse_json(&doc.to_string(), "shop")
    };
    let keys = serde_json::json!({
        "SKIncludeConsumableInAppPurchaseHistory": true, "Sdk": {"Limit": 3}
    });
    let plan = contract::compile("component App:\n  view:\n    text \"Shop\"\n").unwrap();
    let mut packages = exact_apple_tool::build::native_views::local::Packages::default();
    packages.callbacks.insert("shop-login".into());
    let config = app(keys.clone()).unwrap();
    let render = |languages: &[String]| {
        render_plan_plist(&config, true, &plan, &packages, Some("d"), true, languages).unwrap()
    };
    let region = "<key>CFBundleDevelopmentRegion</key>";
    let undeclared = render(&[]);
    assert!(undeclared.contains(&format!("{region}\n  <string>de</string>")));
    assert!(!undeclared.contains("CFBundleLocalizations"));
    let xml = render(&["en".into(), "ja".into()]);
    assert_eq!(xml.matches(region).count(), 1);
    let work = tempfile::tempdir().unwrap();
    let path = work.path().join("Info.plist");
    fs::write(&path, xml).unwrap();
    let json = std::process::Command::new("/usr/bin/plutil")
        .args(["-convert", "json", "-o", "-"])
        .arg(&path)
        .output()
        .unwrap();
    let written: serde_json::Value = serde_json::from_slice(&json.stdout).unwrap();
    let written = written.as_object().unwrap();
    for (key, value) in keys.as_object().unwrap() {
        assert_eq!(written.get(key), Some(value));
    }
    for wrong in ["true", r#"{"allowsLocalNetwork":true}"#] {
        let doc = format!(r#"{{"host":{{"macos":{{"appTransportSecurity":{wrong}}}}}}}"#);
        let error = MacosAppConfig::parse_json(&doc, "shop").unwrap_err();
        assert!(error.contains("host.macos.appTransportSecurity"), "{error}");
    }
    let local = serde_json::json!({"NSAllowsLocalNetworking": true});
    assert_eq!(written["NSAppTransportSecurity"], local);
    assert!(written.len() > 18, "{written:?}");
    assert_eq!(written["CFBundleDevelopmentRegion"], "en");
    // An app's own list of languages replaces the derived one before rendering.
    let localizations = "CFBundleLocalizations";
    assert_eq!(written[localizations], serde_json::json!(["en", "ja"]));
    let fixed = |key: &&String| *key != localizations && keys.get(key).is_none();
    for key in written.keys().filter(fixed) {
        let error = app(serde_json::json!({(key.clone()): "x"})).err();
        assert!(error.is_some(), "an app can replace {key}");
    }
}

#[test]
fn app_group_checks_the_team_reported_by_codesign() {
    let verify = |output: &str| super::plan::verify_team("ABC1234567.shared", output);
    verify("Identifier=test.probe\nTeamIdentifier=ABC1234567\nSealed Resources=none").unwrap();
    for output in [
        "TeamIdentifier=XYZ1234567",
        "Signature=adhoc\nTeamIdentifier=not set",
        "",
    ] {
        assert!(verify(output).is_err());
    }
}

#[test]
fn a_macos_account_picture_reports_its_size_to_the_account_view() {
    use super::{compile_presented_app, emit_links, root, MacosAppConfig};
    let dir = tempfile::tempdir().unwrap();
    let notes = root().join("apps/notes/release");
    fs::copy(notes.join("app.json"), dir.path().join("app.json")).unwrap();
    let source = fs::read_to_string(notes.join("app.contract"))
        .unwrap()
        .replace("whoAmI() -> Profile", "whoAmI() -> Image")
        .replace(" as shape Profile else empty(subject=\"\")", "")
        .replace(
            "if current(profile) && profile.subject == account.subject:",
            "if current(profile):",
        )
        .replace(
            "text `Profile ${profile.subject}`",
            "image profile.src alt=\"Profile\" width=40 height=40",
        );
    fs::write(dir.path().join("app.contract"), source).unwrap();
    let app = compile_presented_app(dir.path(), None, false).unwrap();
    let mut config = MacosAppConfig::load(dir.path()).unwrap();
    let (header, swift) = emit_links(&app.select(&mut config, true));
    assert!(header.contains("exact_account_view_image_sizes("));
    assert!(swift.contains("entries.picture = store.receive"));
    assert!(!swift.contains("exact_origin_view_"));
}

/// @ref LLP 1016.004 D8
#[test]
fn only_a_live_read_links_the_protocol_of_a_reply() {
    use super::{
        compile_presented_app, host_sources, root, select::select_for_plan, MacosAppConfig,
    };

    let config = MacosAppConfig::defaults_for("News");
    let account = root().join("apps/notes/release");
    let account = compile_presented_app(&account, None, false).unwrap();
    for live in ["", "  live\n"] {
        let news = format!(
            "source news() -> string:\n  url \"https://news.example/now\"\n{live}component App:\n  resource now = news() else empty()\n  view:\n    text now\n"
        );
        let news = contract::compile(&news).unwrap();
        let news = select_for_plan(&news, &config, true);
        assert_eq!(news.live_reads, !live.is_empty());
        let mut signed_in = account.select(&mut config.clone(), true);
        signed_in.live_reads = news.live_reads;
        for (selected, own, other) in [
            (news, "CarrierProtocol", "AccountOriginProtocol"),
            (signed_in, "AccountOriginProtocol", "CarrierProtocol"),
        ] {
            let sources = host_sources(&selected, std::path::Path::new(""), false);
            let has = |name| sources.iter().any(|p| p.ends_with(format!("{name}.swift")));
            assert!(!has(other), "{own}");
            assert_eq!([has(own), has("ReplyProtocol")], [selected.live_reads; 2]);
            #[cfg(target_os = "macos")]
            if selected.live_reads {
                super::tests::typecheck_sources(&config, selected, None);
            }
        }
    }
}
