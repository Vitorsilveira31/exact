//! The opacity of a colour input (LLP 1258.001 D1).

const WELL: &str = r##"component App:
  view:
    input type="color" alpha=true value="#ffff004d" aria-label="Highlight"
"##;

#[test]
fn only_apple_color_pickers_edit_opacity() {
    let path = std::path::Path::new("app.contract");
    for source in [WELL.to_owned(), WELL.replace("\"color\"", "\"COLOR\"")] {
        let (plan, map) = contract::compile_path_source_mapped(path, &source).unwrap();
        let mut session = contract::CompileSession::new();
        session.set_contract_overlay(path, source.as_str());
        for &host in contract::MODULE_TARGETS {
            let built = contract::check_plan_target(&plan, host, Some(&map), path);
            let saved = contract::check_plan_target(&plan, host, None, path);
            let checked = session.check_target(path, Some(host), &mut Default::default());
            if matches!(host, "ios" | "macos") {
                built.unwrap();
                saved.unwrap();
                checked.unwrap();
                continue;
            }
            let refusal = &checked.err().unwrap()[0];
            assert_eq!(refusal.span.line, 3);
            assert!(refusal.message.contains("Remove `alpha`"), "{refusal:?}");
            assert_eq!(built.unwrap_err()[0].message, refusal.message);
            assert_eq!(saved.unwrap_err()[0].message, refusal.message, "{host}");
        }
    }
}

#[test]
fn an_opaque_color_picker_is_the_same_on_every_host() {
    let path = std::path::Path::new("app.contract");
    let source = WELL.replace("alpha=true", "alpha=false");
    let (plan, map) = contract::compile_path_source_mapped(path, &source).unwrap();
    let mut session = contract::CompileSession::new();
    session.set_contract_overlay(path, source.as_str());
    for &host in contract::MODULE_TARGETS {
        contract::check_plan_target(&plan, host, Some(&map), path).unwrap();
        contract::check_plan_target(&plan, host, None, path).unwrap();
        let checked = session.check_target(path, Some(host), &mut Default::default());
        assert!(checked.is_ok(), "{host}: {:?}", checked.err());
    }
}

#[test]
fn a_color_picker_with_opacity_needs_no_video_mask() {
    let app = |alpha: &str| {
        contract::compile(&format!(
            "{}      video:\n        source \"assets/clip.mp4\"{alpha}\n",
            WELL.replace("    input", "    column:\n      input")
        ))
        .unwrap()
    };
    let stacked = exact_core_plan::native_tables::stacked_video;
    assert!(!stacked(&app("")));
    assert!(stacked(&app(" alpha=\"stacked\"")));
}
