//! Hosts that show a stand-in for a picture, and the refusal on the others.
use contract::{check_plan_target, compile_path_source_mapped, uses_image_data, MODULE_TARGETS};
use std::path::Path;

fn image(more: &str) -> String {
    format!("component App:\n  view:\n    image \"https://example.com/a.png\" width=40 height=40 alt=\"Photo\" {more}\n")
}

#[test]
fn hosts_without_a_stand_in_refuse_it_and_say_what_works() {
    let path = Path::new("app.contract");
    for more in [
        "placeholder=\"https://example.com/b.png\"",
        "fadeDuration=250",
    ] {
        let source = image(more);
        let (plan, map) = compile_path_source_mapped(path, &source).unwrap();
        let mut session = contract::CompileSession::new();
        session.set_contract_overlay(path, source.as_str());
        for &host in MODULE_TARGETS {
            let built = check_plan_target(&plan, host, Some(&map), path);
            let saved = check_plan_target(&plan, host, None, path);
            let checked = session.check_target(path, Some(host), &mut Default::default());
            if matches!(host, "web" | "android" | "linux") {
                built.unwrap();
                saved.unwrap();
                checked.unwrap();
                continue;
            }
            let refusal = &checked.err().unwrap()[0];
            assert_eq!(refusal.span.line, 3);
            for part in [
                &*format!("`{host}` does not show a stand-in"),
                "Remove `placeholder` and `fadeDuration`",
                "a smaller `image` under this one",
            ] {
                assert!(refusal.message.contains(part), "{refusal}");
            }
            let fades = refusal.message.contains("`opacity` from its `load`");
            assert_eq!(fades, matches!(host, "ios" | "macos"), "{refusal}");
            assert_eq!(saved.unwrap_err()[0].message, refusal.message);
            assert_eq!(built.unwrap_err()[0].message, refusal.message);
        }
    }
}

/// What the refusal says to write instead.
#[test]
fn a_smaller_image_under_a_fading_one_runs_where_a_stand_in_does_not() {
    let source = r#"component App:
  state ready = false
  action shown:
    ready = true
  view:
    view width=40 height=40:
      image "https://example.com/b.png" width=40 height=40 alt=""
      image "https://example.com/a.png" position="absolute" top=0 left=0 width=40 height=40 alt="Photo" opacity=(ready ? 1 : 0) transition="opacity 250ms" load=shown
"#;
    let path = Path::new("app.contract");
    let (plan, map) = compile_path_source_mapped(path, source).unwrap();
    for host in ["ios", "macos"] {
        check_plan_target(&plan, host, Some(&map), path).unwrap();
    }
}

#[test]
fn a_stand_in_that_is_a_data_address_brings_the_decoder() {
    let path = Path::new("app.contract");
    let uses = |more: &str| {
        let (plan, _) = compile_path_source_mapped(path, &image(more)).unwrap();
        uses_image_data(&plan)
    };
    assert!(uses("placeholder=\"data:image/png;base64,AAAA\""));
    assert!(!uses("placeholder=\"https://example.com/b.png\""));
}
