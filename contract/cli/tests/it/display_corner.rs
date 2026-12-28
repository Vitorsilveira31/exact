//! `env(-exact-display-corner-radius)`: iOS refuses the name, because its host does not report
//! the corner. The other targets take the fallback until a host reports one.
use contract::{compile, compile_path_ported_for_target};

fn app(style: &str) -> String {
    format!(
        "style Fits:\n  border-radius=\"env(-exact-display-corner-radius, 0px)\"\ncomponent App:\n  state round = true\n  action flip:\n    round = !round\n  view:\n    column {style}:\n      button \"Flip\" press=flip\n"
    )
}

#[test]
fn ios_names_the_radius_it_does_not_report() {
    let files = crate::diagnostics::App::new("display-corner");
    for (index, style) in [
        r#"border-radius="env(-exact-display-corner-radius, 0px)""#,
        r#"border-radius="ENV( -exact-display-corner-radius )""#,
        r#"border-radius="env(/* glass */ -exact-display-corner-radius, 0px)""#,
        r#"border-radius="env(\\2d exact-display-corner-radius, 0px)""#,
        r#"border-radius="max(16px, env(-exact-display-corner-radius, 0px) - 8px)""#,
        r#"border-top-left-radius="calc(env(-exact-display-corner-radius, 8px) - 8px)""#,
        r#"border-radius=(round ? "env(-exact-display-corner-radius, 0px)" : 0)"#,
        r#"padding-bottom="env(-exact-display-corner-radius, 0px)""#,
        "class=Fits",
    ]
    .into_iter()
    .enumerate()
    {
        let source = app(style);
        let path = files.write(&format!("app{index}.contract"), &source);
        for target in ["android", "web", "linux", "macos", "windows"] {
            let compiled = compile_path_ported_for_target(&path, target);
            let Ok(contract::PortCompiled::Ordinary(plan, _)) = compiled else {
                panic!("{style} for {target}: {:?}", compiled.err());
            };
            let (links, host) = contract::target_links(target, &plan);
            let missing = links.admit_on(host, &plan, |_, _| {}).unwrap().missing;
            assert!(missing.is_empty(), "{style} for {target}: {missing:?}");
        }
        let errors = compile_path_ported_for_target(&path, "ios").err().unwrap();
        assert_eq!(errors.len(), 1, "{style}: {errors:?}");
        let message = &errors[0].message;
        for part in ["`env(-exact-display-corner-radius)`", "`border-radius=44`"] {
            assert!(message.contains(part), "{style}: {message}");
        }
        assert!(errors[0].span.line > 0, "{style}");
        // A saved plan without its sources is refused too.
        let saved = compile(&source).unwrap_or_else(|e| panic!("{style}: {e}"));
        assert!(contract::check_plan_target(&saved, "ios", None, &path).is_err());
    }
    // The name as the text of an app reads nothing.
    let plain = app(r#"border-radius=4 aria-label="env(-exact-display-corner-radius)""#);
    let path = files.write("plain.contract", &plain);
    let compiled = compile_path_ported_for_target(&path, "ios");
    assert!(compiled.is_ok(), "{:?}", compiled.err());
}

#[test]
fn a_terminal_takes_the_fallback() {
    let radius = r#"border-radius="env(-exact-display-corner-radius, 8px)""#;
    contract::compile_terminal(&format!(
        "component App:\n  view:\n    column {radius}:\n      text \"One\"\n"
    ))
    .unwrap();
}

#[test]
fn a_native_button_takes_every_radius_that_is_the_same_in_all_corners() {
    let button = |radius: &str| {
        let style = format!("press=flip appearance=\"auto\" border-radius=\"{radius}\"");
        compile(&app("").replace("press=flip", &style))
    };
    for radius in [
        "env(-exact-display-corner-radius, 8px)",
        "ENV( -exact-display-corner-radius , 8px )",
        "max(16px, env(-exact-display-corner-radius, 0px) - 8px)",
        "calc(env(-exact-display-corner-radius, 8px) / 2)",
    ] {
        button(radius).unwrap_or_else(|e| panic!("{radius}: {e}"));
    }
    for radius in [
        "8px 4px",
        "8px/4px",
        "env(-exact-display-corner-radius, 8px) 4px",
        "calc(8px / 2) / 4px",
    ] {
        let error = button(radius).unwrap_err();
        assert_eq!(error.id, "lower-button-style-attr", "{radius}: {error}");
    }
}
