use super::{command_refusal, emit, select};
use exact_core_plan::{AdmissionHost, HOST_COMMANDS};

fn compile(call: &str) -> exact_plan::Plan {
    contract::compile(&format!(
        "component App:\n  action go:\n    {call}\n  view:\n    column:\n      text \"Status\" id=\"status\"\n      button press=go:\n        text \"Open\"\n"
    ))
    .unwrap()
}

fn uikit_mask(plan: &exact_plan::Plan) -> u32 {
    let product = exact_core_link::emit_uikit(plan, false, false, true, false).unwrap();
    let mask = product.split_once("property_mask: ").unwrap().1;
    mask.split(',').next().unwrap().parse().unwrap()
}

#[test]
fn only_uikit_reports_url_availability_and_handoffs() {
    let open = compile("openURL(\"https://example.com/\")");
    let reply = compile("openURL(\"https://example.com/\", \"status\")");
    let query = compile(r#"canOpenURL("reader:1", "status")"#);
    let hello = contract::compile_path(&crate::root().join("apps/hello/app.contract")).unwrap();
    let missing = |host: AdmissionHost, plan: &exact_plan::Plan| {
        let admission = exact_core_link::DYNAMIC.admit_on(host, plan, |_, _| {});
        admission.unwrap().missing
    };
    for host in [
        AdmissionHost::UIKit,
        AdmissionHost::AppKit,
        AdmissionHost::AndroidCanvas,
    ] {
        assert!(!missing(host, &open).contains_key("command.openURL"));
        let refused = missing(host, &reply);
        let unsupported = host != AdmissionHost::UIKit;
        assert_eq!(refused.contains_key("command.openURL.reply"), unsupported);
        assert_eq!(
            missing(host, &query).contains_key("command.canOpenURL"),
            unsupported
        );
        assert!(!refused.contains_key("command.openURL"), "{refused:?}");
    }
    for plan in [&query, &reply] {
        assert_ne!(uikit_mask(plan) & HOST_COMMANDS, 0);
    }
    for args in [r#""reader:1""#, r#""reader:1", 1"#, r#"1, "status""#] {
        let source = format!(
            "component App:\n  action go:\n    canOpenURL({args})\n  view:\n    text \"Go\"\n"
        );
        let err = contract::compile(&source).err().unwrap();
        assert!(
            contract::format_compile_errors(std::slice::from_ref(&err)).contains("canOpenURL"),
            "{err:?}"
        );
    }
    for plan in [&open, &reply] {
        assert!(missing(AdmissionHost::Portable, plan).contains_key("command.openURL"));
        let terminal =
            exact_core_link::terminal().admit_on(AdmissionHost::Portable, plan, |_, _| {});
        let gaps = terminal.unwrap().missing;
        assert!(
            !gaps.keys().any(|key| key.starts_with("command.openURL")),
            "{gaps:?}"
        );
    }
    exact_core_link::admit_ios(&open, false).unwrap();
    assert_ne!(uikit_mask(&open) & HOST_COMMANDS, 0);
    assert_eq!(uikit_mask(&hello) & HOST_COMMANDS, 0);
    let product = exact_core_link::emit_appkit(&open, false, false, true, false).unwrap();
    let mask = product.split_once("property_mask: ").unwrap().1;
    let mask: u32 = mask.split(',').next().unwrap().parse().unwrap();
    assert_ne!(mask & HOST_COMMANDS, 0);
    assert!(
        exact_core_link::emit_appkit(&reply, false, false, true, false)
            .unwrap_err()
            .contains("command.openURL.reply")
    );
}

#[test]
fn only_a_plan_that_opens_a_url_links_its_hook_and_the_command_drain() {
    let open = compile("openURL(\"exact3:///\")");
    let reply = compile("openURL(\"exact3:///\", \"status\")");
    let query = compile(r#"canOpenURL("reader:1", "status")"#);
    let hello = contract::compile_path(&crate::root().join("apps/hello/app.contract")).unwrap();
    for (plan, selected, answers) in [
        (&open, true, false),
        (&reply, true, true),
        (&query, true, true),
        (&hello, false, false),
    ] {
        let (mut header, mut registry, mut sources) = (String::new(), String::new(), Vec::new());
        emit(
            None,
            select(plan, false, false, false).unwrap(),
            &mut sources,
            &mut header,
            &mut registry,
        );
        let linked = |name| sources.iter().any(|path| path.ends_with(name));
        assert_eq!(linked("OpenURL.swift"), selected);
        assert_eq!(linked("URLResult.swift"), answers);
        assert_eq!(linked("FieldCommands.swift"), selected);
        assert_eq!(
            header.contains("exact_session_take_host_commands"),
            selected
        );
        assert_eq!(
            registry.contains("exact_session_acknowledge_host_commands"),
            selected
        );
    }
}

#[test]
fn url_replies_require_the_captured_session() {
    let open = compile("openURL(\"https://example.com/\")");
    let reply = compile("openURL(\"https://example.com/\", \"status\")");
    let share = compile("share(text=\"Hi\")");
    let key = |plan, canvas, origin| command_refusal(plan, canvas, origin).map(|(key, _)| key);
    let query = compile(r#"canOpenURL("reader:1", "status")"#);
    assert_eq!(key(&reply, false, false), None);
    assert_eq!(key(&query, false, false), None);
    assert_eq!(key(&open, false, false), None);
    assert_eq!(key(&share, false, false), None);
    for (canvas, origin) in [(true, false), (false, true)] {
        assert_eq!(key(&query, canvas, origin), Some("command.canOpenURL"));
        assert_eq!(key(&reply, canvas, origin), Some("command.openURL.reply"));
        assert_eq!(key(&open, canvas, origin), Some("command.openURL"));
        assert_eq!(key(&share, canvas, origin), Some("command.share"));
    }

    let app = crate::root().join("apple/tool/tests/companion");
    super::super::resident::Resident::preflight("companion", &app).unwrap();
}
