fn emitted(style: &str) -> Result<String, String> {
    let source = format!("component App\n  view\n    column {style}\n");
    let plan = contract::compile(&source).map_err(|e| e.to_string())?;
    exact_core_link::emit(&plan).map_err(|e| e.to_string())
}

#[test]
fn a_corner_holds_the_displays_radius_in_its_paint_operation() {
    let bits = f32::to_bits;
    for (radius, by, plus, least, without, percent) in [
        (
            "env(-exact-display-corner-radius, 7px)",
            1.,
            0.,
            0.,
            7.,
            false,
        ),
        (
            "env(-exact-display-corner-radius, 25%)",
            1.,
            0.,
            0.,
            25.,
            true,
        ),
        (
            "calc(env(-exact-display-corner-radius, 7px) * 2 + 1px)",
            2.,
            1.,
            0.,
            15.,
            false,
        ),
        (
            "max(9px, env(-exact-display-corner-radius))",
            1.,
            0.,
            9.,
            0.,
            false,
        ),
    ] {
        let links = emitted(&format!("border-radius=\"{radius}\"")).unwrap();
        for corner in 0..4 {
            let row = format!(
                "display({corner}, exact_core_plan::paint::DisplayRadius {{ by: {}, plus: {}, least: {}, without: {}, percent: {percent} }})",
                bits(by), bits(plus), bits(least), bits(without)
            );
            assert!(links.contains(&row), "{radius}: {row}");
        }
        assert!(links.contains("enable_insets"), "{radius}");
    }
    assert!(!emitted("border-radius=7")
        .unwrap()
        .contains("enable_insets"));
}

/// A corner is `max(by * display + plus, least)`, and what does not fit in that is refused.
#[test]
fn a_corner_refuses_an_expression_it_cannot_hold() {
    for radius in [
        "min(9px, env(-exact-display-corner-radius, 0px))",
        "clamp(1px, env(-exact-display-corner-radius, 0px), 9px)",
        "calc(env(-exact-display-corner-radius, 25%) + 1px)",
        "calc(env(-exact-display-corner-radius, 0px) + 1vw)",
        "calc(env(-exact-display-corner-radius, 0px) + env(-exact-display-corner-radius, 0px))",
        "env(-exact-display-corner-radius, 1em)",
        "env(-exact-display-corner-radius 1, 0px)",
        "env(-exact-display-corner, 0px)",
    ] {
        assert!(
            emitted(&format!("border-radius=\"{radius}\"")).is_err(),
            "{radius}"
        );
    }
}
