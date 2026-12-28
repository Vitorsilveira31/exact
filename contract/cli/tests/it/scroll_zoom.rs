//! Hosts whose `scroll` zooms its child, and the refusal on the others.

#[test]
fn hosts_without_a_zoom_refuse_it_and_say_what_works() {
    let source = "component App:\n  view:\n    scroll height=200 -exact-max-zoom=4:\n      column width=\"100%\" height=\"100%\"\n";
    let path = std::path::Path::new("app.contract");
    let (plan, map) = contract::compile_path_source_mapped(path, source).unwrap();
    let mut session = contract::CompileSession::new();
    session.set_contract_overlay(path, source);
    for &host in contract::MODULE_TARGETS {
        let built = contract::check_plan_target(&plan, host, Some(&map), path);
        let saved = contract::check_plan_target(&plan, host, None, path);
        let checked = session.check_target(path, Some(host), &mut Default::default());
        if matches!(host, "web" | "android") {
            built.unwrap();
            saved.unwrap();
            checked.unwrap();
            continue;
        }
        let refusal = &checked.err().unwrap()[0];
        assert_eq!(refusal.span.line, 3);
        let works = match host {
            "ios" => "photo-transform",
            _ => "a larger `width` and `height`",
        };
        for part in [
            &*format!("`{host}` does not zoom a `scroll` yet"),
            "Remove `-exact-max-zoom`",
            works,
        ] {
            assert!(refusal.message.contains(part), "{refusal}");
        }
        assert_eq!(saved.unwrap_err()[0].message, refusal.message);
        assert_eq!(built.unwrap_err()[0].message, refusal.message);
    }
}
