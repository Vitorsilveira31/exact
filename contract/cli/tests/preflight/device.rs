//! The hosts and permissions of the reads in `@exact/device`.
use super::*;

#[test]
fn network_changes_need_no_grant_and_name_supported_hosts() {
    let app = App::new();
    app.write(
        "app.contract",
        r#"use networkChanges, NetworkState from "@exact/device"
component App:
  resource link = networkChanges() as shape NetworkState
  view:
    text `${link.connection} ${link.revision}`
"#,
    );
    let mut manifest = json!({
        "app": {"id": "example.path", "name": "Path"},
        "packages": ["@exact/device"]
    });
    app.manifest(&manifest);
    for host in ["ios", "macos", "web"] {
        contract::preflight(&app.0, Some(host)).unwrap();
    }
    let errors = contract::preflight(&app.0, Some("android")).unwrap_err();
    assert!(
        errors
            .iter()
            .any(|e| e.remedy.contains("android.permission.ACCESS_NETWORK_STATE")),
        "{errors:?}"
    );
    manifest["permissions"] =
        json!({"android.permission.ACCESS_NETWORK_STATE": "Send your edit when you reconnect."});
    app.manifest(&manifest);
    contract::preflight(&app.0, Some("android")).unwrap();
    for host in ["linux", "windows", "tvos"] {
        let errors = contract::preflight(&app.0, Some(host)).unwrap_err();
        assert!(
            errors
                .iter()
                .any(|e| e.remedy.contains("networkChanges") && e.remedy.contains("web")),
            "{errors:?}"
        );
    }
}

#[test]
fn exit_reasons_need_no_permission_and_say_where_they_work() {
    let app = App::new();
    app.write(
        "app.contract",
        r#"use exitReasons, ExitReason from "@exact/device"
component App:
  resource exits = exitReasons() as shape ExitReason[] else empty()
  view:
    text `${exits.length}`
"#,
    );
    app.manifest(&json!({
        "app": {"id": "example.exits", "name": "Exits"},
        "packages": ["@exact/device"]
    }));
    contract::preflight(&app.0, Some("android")).unwrap();
    for (host, why) in [
        ("ios", "MetricKit in an app-owned Swift module"),
        ("macos", "MetricKit in an app-owned Swift module"),
        ("web", "A browser keeps no such record"),
        ("linux", "this platform keeps no such record"),
        ("windows", "this platform keeps no such record"),
    ] {
        let errors = contract::preflight(&app.0, Some(host)).unwrap_err();
        assert_eq!(errors.len(), 1, "{host}: {errors:?}");
        let remedy = &errors[0].remedy;
        assert!(remedy.contains("exitReasons works on Android"), "{remedy}");
        assert!(remedy.contains(why), "{remedy}");
        assert!(remedy.contains(r#"page.platform == "android""#), "{remedy}");
    }
}

#[test]
fn an_aliased_read_names_the_platform_that_has_it() {
    let app = App::new();
    app.manifest(&json!({
        "app": {"id": "example.exits", "name": "Exits"},
        "packages": ["@exact/device"]
    }));
    let path = app.0.join("app.contract");
    let source = r#"use exitReasons as history, ExitReason from "@exact/device"
fn exitReasons() -> string = "Exits"
component App:
  resource exits = history() as shape ExitReason[] else empty()
  view:
    text `${exitReasons()} ${exits.length}`
"#;
    let (plan, map) = contract::compile_path_source_mapped(&path, source).unwrap();
    for host in ["linux", "windows", "tvos"] {
        let errors = contract::check_plan_target(&plan, host, Some(&map), &path).unwrap_err();
        assert_eq!(errors[0].span.line, 1, "{errors:?}");
        assert!(
            errors[0].message.contains("exitReasons works on Android"),
            "{errors:?}"
        );
    }
}

#[test]
fn a_refused_device_app_reads_only_about_the_calls_it_makes() {
    let app = App::new();
    let network = r#"use networkChanges, NetworkState from "@exact/device"
component App:
  resource link = networkChanges() as shape NetworkState
  view:
    text `${link.connection}`
"#;
    let both = r#"use exitReasons, networkChanges, ExitReason, NetworkState from "@exact/device"
component App:
  resource exits = exitReasons() as shape ExitReason[] else empty()
  resource link = networkChanges() as shape NetworkState
  view:
    text `${exits.length} ${link.connection}`
"#;
    app.manifest(&json!({
        "app": {"id": "example.exits", "name": "Exits"},
        "packages": ["@exact/device"],
        "permissions": {"android.permission.ACCESS_NETWORK_STATE": "Sends edits again."}
    }));
    for host in ["linux", "windows"] {
        for (source, exits) in [(network, false), (both, true)] {
            app.write("app.contract", source);
            let errors = contract::preflight(&app.0, Some(host)).unwrap_err();
            assert_eq!(errors.len(), 1, "{host}: {errors:?}");
            let remedy = &errors[0].remedy;
            assert!(
                remedy.contains("Read the device and its network on iOS"),
                "{remedy}"
            );
            assert_eq!(remedy.contains("exitReasons works on"), exits, "{remedy}");
        }
    }
}
