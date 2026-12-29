//! Local reminders, the number on the icon and push registration, together and apart.
use super::*;

#[test]
fn standalone_reminders_and_badges_link_only_the_calls_they_make() {
    check_reminder_providers(|host, pkg| {
        let calls = |name| pkg.operations.iter().any(|op| op.name == name);
        // Without `scheduleLocal`, nothing shows in front.
        assert_eq!(!pkg.start.is_empty(), calls("scheduleLocal"));
        let sources = &pkg.providers[0].sources;
        let links = |name| sources.iter().any(|path| path.ends_with(name));
        assert_eq!(links("ExactNotifications.swift"), calls("scheduleLocal"));
        assert_eq!(links("CancelProvider.swift"), calls("cancelLocal"));
        assert_eq!(
            links("SettingsProvider.swift"),
            calls("notificationSettings")
        );
        let badge = calls("setAppBadge");
        assert_eq!(links("BadgeProvider.swift"), badge && host == "ios");
        assert_eq!(links("DockBadge.swift"), badge && host == "macos");
    });
}

#[test]
fn only_an_app_with_a_reminder_path_links_the_tap() {
    let route = root().join("modules/packages/notifications/tests/route");
    let app = tempfile::tempdir().unwrap();
    fs::copy(route.join("app.json"), app.path().join("app.json")).unwrap();
    let entry = app.path().join("app.contract");
    let source = fs::read_to_string(route.join("app.contract")).unwrap();
    let plain = source.replace(r#", tapUrl=path("batch", id)"#, "");
    assert_ne!(source, plain);
    for (source, launch, expected) in [
        (
            &source,
            "",
            &["ReminderTap.swift", "ReminderLaunch.swift"][..],
        ),
        // The launch method of `ModuleLaunch.swift` sets the delegate.
        (&source, "run", &["ReminderTap.swift"]),
        (&plain, "", &[]),
    ] {
        fs::write(&entry, source).unwrap();
        let plan = contract::compile_path(&entry).unwrap();
        let mut packages = ios(&plan, app.path()).unwrap();
        // The interface that a reused host compiles against has no provider.
        assert_eq!(packages.can_register(), expected.is_empty());
        packages.launch = launch.into();
        let mut sources = Vec::new();
        let mut registry = String::new();
        packages.link_notifications(true, &plan, false, &mut registry, &mut sources);
        assert!(!registry.contains("Push"), "{registry}");
        let names: Vec<_> = sources.iter().filter_map(|p| p.file_name()).collect();
        assert_eq!(names, expected);
    }
}

#[test]
fn a_mac_app_with_a_reminder_path_compiles_the_tap_into_its_own_host() {
    let route = root().join("modules/packages/notifications/tests/route");
    let app = tempfile::tempdir().unwrap();
    fs::copy(route.join("app.json"), app.path().join("app.json")).unwrap();
    let entry = app.path().join("app.contract");
    let source = fs::read_to_string(route.join("app.contract")).unwrap();
    let plain = source.replace(r#", tapUrl=path("batch", id)"#, "");
    for (source, linked) in [(source, true), (plain, false)] {
        fs::write(&entry, source).unwrap();
        let packages = macos(&contract::compile_path(&entry).unwrap(), app.path()).unwrap();
        assert_eq!(packages.reminder_paths, linked);
        assert_eq!(packages.can_register(), !linked);
    }
}

/// Exercise each provider alone and in combination on the hosts that support it.
fn check_reminder_providers(check: impl Fn(&str, &Packages)) {
    let schedule = r#"scheduleLocal(id="review", title="Read", body="Chapter 3", at=due, requestPermission=true)"#;
    let cancel = r#"cancelLocal(id="review")"#;
    let (show, clear) = ("setAppBadge(count=3)", "clearAppBadge()");
    check_calls(
        "notificationSettings",
        &["send settings = notificationSettings()"],
        &check,
    );
    check_calls(
        "scheduleLocal, setAppBadge, clearAppBadge, notificationSettings",
        &[
            schedule,
            show,
            clear,
            "send settings = notificationSettings()",
        ],
        &check,
    );
    check_calls("scheduleLocal", &[schedule], &check);
    check_calls("scheduleLocal, cancelLocal", &[schedule, cancel], &check);
    check_calls("cancelLocal", &[cancel], &check);
    check_calls("setAppBadge, clearAppBadge", &[show, clear], &check);
    check_calls(
        "scheduleLocal, cancelLocal, setAppBadge, clearAppBadge",
        &[schedule, cancel, show, clear],
        &check,
    );
}

fn check_calls(names: &str, calls: &[&str], check: &impl Fn(&str, &Packages)) {
    use exact_pkg_notifications::PACKAGE_ID;
    let app = tempfile::tempdir().unwrap();
    let entry = app.path().join("app.contract");
    let settings = names.contains("notificationSettings");
    let (shape, mutation) = if settings {
        (
            "NotificationSettings, ",
            "  mutation settings as shape NotificationSettings\n",
        )
    } else {
        ("", "")
    };
    fs::write(
        &entry,
        format!(
            r#"use {shape}{names} from "{PACKAGE_ID}"
component App:
{mutation}  state due = 1800000000000
  action remind:
    {}
  view:
    button "Notify" press=remind
"#,
            calls.join("\n    ")
        ),
    )
    .unwrap();
    let manifest = app.path().join("app.json");
    let granted = serde_json::json!({
        "app":{"name":"Read","id":"dev.exact.read"},
        "packages":[PACKAGE_ID],
        "grants":["notifications.deliver"]
    })
    .to_string();
    for host in ["ios", "macos"] {
        fs::write(&manifest, &granted).unwrap();
        let contract::PortCompiled::Ordinary(plan, _) =
            contract::compile_path_ported_for_target(&entry, host).unwrap()
        else {
            panic!("expected an ordinary app")
        };
        let load = || {
            if host == "ios" {
                ios(&plan, app.path())
            } else {
                macos(&plan, app.path())
            }
        };
        let pkg = load().unwrap();
        assert!(pkg.calls && !pkg.temporary_files);
        let linked = pkg.operations.iter().map(|op| op.name.as_str());
        assert_eq!(linked.collect::<BTreeSet<_>>(), names.split(", ").collect());
        assert!(!pkg.push_notifications());
        check(host, &pkg);
        fs::write(&manifest, granted.replace("\"notifications.deliver\"", "")).unwrap();
        assert!(load().err().unwrap().contains("notifications.deliver"));
    }
}

#[cfg(target_os = "macos")]
#[test]
#[ignore = "hourly: compiles both Swift providers with Xcode"]
fn standalone_reminders_and_badges_compile_for_both_apple_hosts() {
    check_reminder_providers(|host, pkg| {
        let (sdk_name, triple) = if host == "ios" {
            ("iphonesimulator", "arm64-apple-ios17.0-simulator")
        } else {
            ("macosx", "arm64-apple-macos14.0")
        };
        let sdk = std::process::Command::new("xcrun")
            .args(["--sdk", sdk_name, "--show-sdk-path"])
            .output()
            .unwrap();
        let sdk = String::from_utf8(sdk.stdout).unwrap();
        let out = tempfile::tempdir().unwrap();
        let ctx = Build {
            out: out.path(),
            cache: out.path(),
            resources: out.path(),
            sdk: sdk.trim(),
            sdk_name,
            triple,
            has_exact_modules: false,
        };
        pkg.attach(&ctx, &mut Vec::new()).unwrap();
    });
}

#[test]
fn apns_registration_needs_its_own_grant_and_can_share_local_reminders() {
    use exact_pkg_notifications::PACKAGE_ID;
    let app = tempfile::tempdir().unwrap();
    let entry = app.path().join("app.contract");
    let manifest = app.path().join("app.json");
    for local in [false, true] {
        let (additional, schedule) = if local {
            (
                ", scheduleLocal",
                "    scheduleLocal(id=\"test\", title=\"Ready\")\n",
            )
        } else {
            ("", "")
        };
        let source = format!(
            r#"use PushSubscription, subscribePush, unsubscribePush{additional} from "{PACKAGE_ID}"
component App:
  mutation registered as shape PushSubscription
  action enable:
{schedule}    send registered = subscribePush()
  action disable:
    unsubscribePush()
  view:
    column:
      button "Enable" press=enable
      button "Disable" press=disable
"#
        );
        fs::write(&entry, source).unwrap();
        let mut grants = vec!["notifications.push"];
        if local {
            grants.push("notifications.deliver");
        }
        let mut json = serde_json::json!({
            "app":{"name":"Reader","id":"dev.exact.reader"},
            "packages":[PACKAGE_ID], "grants":grants
        });
        fs::write(&manifest, json.to_string()).unwrap();
        let contract::PortCompiled::Ordinary(plan, _) =
            contract::compile_path_ported_for_target(&entry, "ios").unwrap()
        else {
            panic!()
        };
        let package = ios(&plan, app.path()).unwrap();
        assert!(package.push_notifications());
        let mut sources = Vec::new();
        let mut registry = String::new();
        package.link_notifications(true, &plan, false, &mut registry, &mut sources);
        assert!(sources.iter().any(|s| s.ends_with("ReminderTap.swift")));
        assert!(sources
            .iter()
            .any(|s| s.ends_with("PushPresentation.swift")));
        assert!(registry.contains("exactQuietPushWhenShown = false"));
        assert_eq!(package.operations.len(), if local { 3 } else { 2 });
        assert!(package
            .operations
            .iter()
            .any(|op| op.name == "subscribePush"));
        json["grants"] = serde_json::json!(["notifications.deliver"]);
        fs::write(&manifest, json.to_string()).unwrap();
        assert!(ios(&plan, app.path())
            .err()
            .unwrap()
            .contains("notifications.push"));
    }
}

#[test]
fn quiet_push_requires_routes_and_push_registration() {
    let app = tempfile::tempdir().unwrap();
    let entry = app.path().join("app.contract");
    let manifest = app.path().join("app.json");
    let source = "component App:\n  view:\n    text \"Inbox\"\n";
    let routes = "routes nav:\n  home \"/\"\n";
    let mut json = serde_json::json!({
        "app":{"id":"dev.exact.reader","name":"Reader"},
        "quiet_push_when_shown":true
    });
    fs::write(&manifest, json.to_string()).unwrap();
    for (prefix, host, fix) in [
        ("", "ios", "Declare routes"),
        (routes, "ios", "subscribePush"),
        (routes, "android", "subscribePush"),
        (routes, "macos", "Only iOS"),
        (routes, "web", "Only iOS"),
    ] {
        fs::write(&entry, format!("{prefix}{source}")).unwrap();
        let errors = contract::compile_path_ported_for_target(&entry, host)
            .err()
            .unwrap();
        assert!(
            errors
                .iter()
                .any(|e| e.message.contains("quiet_push_when_shown") && e.message.contains(fix)),
            "{errors:?}"
        );
    }
    json["quiet_push_when_shown"] = false.into();
    fs::write(&manifest, json.to_string()).unwrap();
    fs::write(&entry, source).unwrap();
    for host in ["android", "macos", "web", "ios", "linux", "windows"] {
        contract::compile_path_ported_for_target(&entry, host).unwrap();
    }
    let plan = contract::compile_path(&entry).unwrap();
    let package = ios(&plan, app.path()).unwrap();
    let mut registry = String::new();
    let mut sources = Vec::new();
    package.link_notifications(true, &plan, false, &mut registry, &mut sources);
    assert!(sources.is_empty() && registry.is_empty());
}

#[test]
fn reminder_click_links_the_delegate_without_a_route() {
    let app = root().join("modules/packages/notifications/tests/clicks");
    let entry = app.join("app.contract");
    for host in ["ios", "macos"] {
        let contract::PortCompiled::Ordinary(plan, _) =
            contract::compile_path_ported_for_target(&entry, host).unwrap()
        else {
            panic!()
        };
        let packages = if host == "ios" {
            ios(&plan, &app)
        } else {
            macos(&plan, &app)
        }
        .unwrap();
        assert!(packages.reminder_paths && !packages.can_register());
        let mut sources = vec![];
        packages.link_notifications(true, &plan, false, &mut String::new(), &mut sources);
        assert!(sources
            .iter()
            .any(|s| s.ends_with("NotificationClicks.swift")));
    }
    let errors = contract::compile_path_ported_for_target(&entry, "web")
        .err()
        .unwrap();
    assert!(format!("{errors:?}").contains("notificationclick"));
}

/// An app that registers for push without `notification_actions` compiles nothing of the buttons.
#[test]
fn only_declared_push_buttons_link_their_sender() {
    let fixture = root().join("modules/packages/notifications/tests");
    for (app, declared) in [("push-route", false), ("push-answer", true)] {
        let manifest = contract::Manifest::read(&fixture.join(app)).unwrap();
        let (mut registry, mut sources) = (String::new(), Vec::new());
        crate::build::push_answers::link(&manifest, "org.example", &mut registry, &mut sources)
            .unwrap();
        let names: Vec<_> = sources
            .iter()
            .filter_map(|s| s.file_name()?.to_str())
            .collect();
        if declared {
            assert_eq!(names, ["PushAnswer.swift", "Send.swift"]);
            let sender = "SealedRequest(origins: [\"http://127.0.0.1:8787\"], \
                          secrets: [\"session\"], service: \"org.example/exact.secrets\")";
            assert!(registry.contains(sender), "{registry}");
        } else {
            assert!(names.is_empty() && registry.is_empty());
        }
    }
}
