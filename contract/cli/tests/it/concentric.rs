//! `border-radius="-exact-concentric"`: where it can stand and what a target without it says.
use contract::{compile, compile_path_ported_for_target};

fn app(style: &str) -> String {
    format!(
        "style Fits:\n  border-radius=\"-exact-concentric\"\ncomponent App:\n  state round = true\n  state picks = [\"a\"]\n  action flip:\n    round = !round\n  view:\n    column border-radius=24 padding=8:\n      column {style} testId=\"inner\":\n        button \"Flip\" press=flip\n"
    )
}

const FOLLOWING: [&str; 7] = [
    r#"border-radius="-exact-concentric""#,
    r#"border-radius="max(24px, -exact-concentric)""#,
    r#"border-radius="4px max(24px, -exact-concentric)""#,
    r#"border-top-left-radius="-exact-concentric""#,
    r#"border-radius=(round ? "-exact-concentric" : 0)"#,
    r#"border-radius=(match first(picks) { case some(p) => "-exact-concentric", case none => "8px" })"#,
    "class=Fits",
];

#[test]
fn native_targets_fit_a_corner_and_the_others_say_what_to_write() {
    let files = crate::diagnostics::App::new("concentric");
    for (index, style) in FOLLOWING.into_iter().enumerate() {
        let source = app(style);
        let path = files.write(&format!("app{index}.contract"), &source);
        for target in ["ios", "macos", "android", "linux", "windows"] {
            let compiled = compile_path_ported_for_target(&path, target);
            let Ok(contract::PortCompiled::Ordinary(plan, _)) = compiled else {
                panic!("{style} for {target}: {:?}", compiled.err());
            };
            let (links, host) = contract::target_links(target, &plan);
            let missing = links.admit_on(host, &plan, |_, _| {}).unwrap().missing;
            assert!(missing.is_empty(), "{style} for {target}: {missing:?}");
        }
        let errors = compile_path_ported_for_target(&path, "web").err().unwrap();
        assert_eq!(errors.len(), 1, "{style}: {errors:?}");
        assert!(
            errors[0].message.contains("`border-radius=16`"),
            "{}",
            errors[0]
        );
        assert!(errors[0].span.line > 0, "{style}");
        // A saved plan without its sources is refused too.
        let saved = compile(&source).unwrap_or_else(|e| panic!("{style}: {e}"));
        let checked = contract::check_plan_target(&saved, "web", None, &path);
        assert!(checked.is_err(), "{style}");
    }
    // The name as the text of an app asks for nothing.
    let plain = app(r#"border-radius=(round ? 4 : 0) aria-label="max(-exact-concentric)""#);
    let path = files.write("plain.contract", &plain);
    for target in ["web", "ios"] {
        let compiled = compile_path_ported_for_target(&path, target);
        assert!(compiled.is_ok(), "{target}: {:?}", compiled.err());
    }
}

#[test]
fn a_terminal_refuses_a_corner_that_follows() {
    let source = |radius: &str| {
        format!("component App:\n  view:\n    column border-radius={radius}:\n      text \"One\"\n")
    };
    contract::compile_terminal(&source("\"8px\"")).unwrap();
    for radius in [
        r#""-exact-concentric""#,
        r#""-Exact-Concentric""#,
        r#"(match some(1) { case some(n) => "-exact-concentric", case none => "8px" })"#,
    ] {
        let error = contract::compile_terminal(&source(radius)).unwrap_err();
        assert_eq!(error.id, "terminal-refused", "{radius}");
        assert!(error.message.contains("`border-radius=16`"), "{error}");
    }
}

#[test]
fn a_native_button_has_a_radius_of_its_own() {
    for radius in [
        r#""-exact-concentric""#,
        r#""max(24px, -exact-concentric)""#,
        r#"(round ? "-exact-concentric" : 0)"#,
        r#"(match first(picks) { case some(p) => "-exact-concentric", case none => "8px" })"#,
    ] {
        let source = app("").replace(
            "press=flip",
            &format!("press=flip appearance=\"auto\" border-radius={radius}"),
        );
        let error = compile(&source).unwrap_err().to_string();
        assert!(error.contains("gives each corner its own"), "{error}");
    }
}

#[test]
fn only_a_corner_follows_the_box_around() {
    for style in [
        r#"width="-exact-concentric""#,
        r#"padding="-exact-concentric""#,
        r#"border-radius="max(1em, -exact-concentric)""#,
        r#"border-radius="min(4px, -exact-concentric)""#,
    ] {
        assert!(compile(&app(style)).is_err(), "{style}");
    }
}
