//! Hosts that show a scroll's shadows past its clip, and the refusal on the others.

#[test]
fn hosts_that_cannot_widen_a_scrolls_clip_refuse_it() {
    let source = r#"component App:
  view:
    scroll overflow-x="scroll" overflow-y="hidden" -exact-scroll-clip-margin=8:
      view width=175 height=120
"#;
    let path = std::path::Path::new("app.contract");
    let (plan, map) = contract::compile_path_source_mapped(path, source).unwrap();
    let mut session = contract::CompileSession::new();
    session.set_contract_overlay(path, source);
    for &host in contract::MODULE_TARGETS {
        let built = contract::check_plan_target(&plan, host, Some(&map), path);
        let saved = contract::check_plan_target(&plan, host, None, path);
        let checked = session.check_target(path, Some(host), &mut Default::default());
        if matches!(host, "web" | "android" | "ios" | "macos") {
            built.unwrap();
            saved.unwrap();
            checked.unwrap();
            continue;
        }
        let refusal = &checked.err().unwrap()[0];
        assert_eq!(refusal.span.line, 3);
        for part in [host, "`-exact-scroll-clip-margin`", "padding-bottom=8"] {
            assert!(refusal.message.contains(part), "{refusal}");
        }
        assert_eq!(saved.unwrap_err()[0].message, refusal.message);
        assert_eq!(built.unwrap_err()[0].message, refusal.message);
    }
}

#[test]
fn the_margin_belongs_to_a_scroll_with_one_axis() {
    let sideways = r#"overflow-x="scroll" overflow-y="hidden""#;
    let page = |tag: &str, words: &str| {
        format!("component App:\n  view:\n    {tag} {words}:\n      text \"Card\"\n")
    };
    let margin = |value: &str| format!("{sideways} -exact-scroll-clip-margin={value}");
    for value in ["0", "8", "64"] {
        contract::compile(&page("scroll", &margin(value))).unwrap();
    }
    for (tag, words) in [
        ("scroll", margin("-1")),
        ("scroll", margin("65")),
        ("scroll", margin("\"8px\"")),
        ("scroll", format!("{} border-radius=4", margin("8"))),
        ("column", margin("8")),
        (
            "scroll",
            r#"overflow="scroll" -exact-scroll-clip-margin=8"#.into(),
        ),
    ] {
        let said = contract::compile(&page(tag, &words)).unwrap_err();
        let said = format!("{said:?}");
        assert!(
            said.contains("-exact-scroll-clip-margin"),
            "{tag} {words}: {said}"
        );
    }
}

#[test]
fn scroller_style_is_a_macos_scroll_preference() {
    let path = std::path::Path::new("app.contract");
    let source = "component App\n  view\n    scroll height=120 -exact-scroller-style=\"overlay\"\n      text \"Notes\"\n";
    for value in ["overlay", "system"] {
        let source = source.replace("overlay", value);
        let (plan, map) = contract::compile_path_source_mapped(path, &source).unwrap();
        for &host in contract::MODULE_TARGETS {
            for locations in [None, Some(&map)] {
                let result = contract::check_plan_target(&plan, host, locations, path);
                if host == "macos" {
                    result.unwrap();
                } else {
                    let error = &result.unwrap_err()[0];
                    assert!(
                        error.message.contains("Remove `-exact-scroller-style`"),
                        "{error}"
                    );
                    if locations.is_some() {
                        assert_eq!(error.span.line, 3);
                    }
                }
            }
        }
    }
    for bad in [
        source.replace("overlay", "legacy"),
        source.replace("scroll ", "column "),
    ] {
        assert!(contract::compile(&bad).is_err());
    }
}
