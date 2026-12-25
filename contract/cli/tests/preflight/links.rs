use super::*;

#[test]
fn an_android_link_names_a_host_and_plain_paths() {
    let app = App::new();
    app.write(
        "app.contract",
        "component App\n  view\n    text \"Links\"\n",
    );
    let check = |key: &str, value: Value| {
        let mut manifest = json!({"app": {"id": "example.links", "name": "Links"}});
        manifest[key] = value;
        app.manifest(&manifest);
        contract::preflight(&app.0, Some("android"))
    };
    let link = |entry: &str| {
        let entry: Value = serde_json::from_str(entry).unwrap();
        check("host", json!({"android": {"appLinks": [entry]}}))
    };
    link(r#"{"host": "example.com"}"#).unwrap();
    link(r#"{"host": "www.example.com", "pathPrefixes": ["/", "/a/b.c/"], "paths": ["/d"]}"#)
        .unwrap();
    for (entry, field) in [
        (r#""www.example.com""#, ""),
        (r#"{"pathPrefixes": ["/items/"]}"#, "/host"),
        (r#"{"host": "https://example.com"}"#, "/host"),
        (r#"{"host": "example.com:8443"}"#, "/host"),
        (r#"{"host": "*.example.com"}"#, "/host"),
        (r#"{"host": "example.com", "path": "/about"}"#, "/path"),
        (r#"{"host": "example.com", "paths": []}"#, "/paths"),
        (r#"{"host": "example.com", "paths": ["about"]}"#, "/paths/0"),
        (
            r#"{"host": "example.com", "pathPrefixes": ["/items"]}"#,
            "/pathPrefixes/0",
        ),
    ] {
        let errors = link(entry).unwrap_err();
        assert_eq!(errors.len(), 1, "{errors:?}");
        let pointer = format!("/host/android/appLinks/0{field}");
        assert_eq!(errors[0].pointer, pointer);
    }
    // The keys of Exact 2 lead to this one.
    for key in ["handle_links", "link_scopes"] {
        let errors = check(key, json!("preferred")).unwrap_err();
        assert_eq!(errors.len(), 1, "{errors:?}");
        assert!(errors[0].remedy.contains("host.android.appLinks"), "{key}");
    }
}
