//! Hosts that typeset a text by its `lang`, and the refusal on the others.

#[test]
fn hosts_that_ignore_a_language_refuse_it() {
    let source = "component App:\n  view:\n    column:\n      text \"骨\" lang=\"ja\"\n";
    let path = std::path::Path::new("app.contract");
    let (plan, map) = contract::compile_path_source_mapped(path, source).unwrap();
    let mut session = contract::CompileSession::new();
    session.set_contract_overlay(path, source);
    for &host in contract::MODULE_TARGETS {
        let built = contract::check_plan_target(&plan, host, Some(&map), path);
        let saved = contract::check_plan_target(&plan, host, None, path);
        let checked = session.check_target(path, Some(host), &mut Default::default());
        if matches!(
            host,
            "web" | "ios" | "macos" | "android" | "linux" | "windows"
        ) {
            built.unwrap();
            saved.unwrap();
            checked.unwrap();
            continue;
        }
        let refusal = &checked.err().unwrap()[0];
        assert_eq!(refusal.span.line, 4);
        for part in [
            host,
            "Remove `lang`",
            "The web, iOS, macOS, Linux, Android and Windows",
        ] {
            assert!(refusal.message.contains(part), "{refusal}");
        }
        assert_eq!(saved.unwrap_err()[0].message, refusal.message);
        assert_eq!(built.unwrap_err()[0].message, refusal.message);
    }
}
