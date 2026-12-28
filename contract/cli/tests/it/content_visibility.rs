use super::*;

#[test]
fn content_visibility_and_contain_intrinsic_height_lower_admitted_values() {
    use exact_kernel_style::{ContentVisibility, Dimension, StyleId};
    let source = r#"style FastRow:
  content-visibility="auto"
  contain-intrinsic-height="auto 36px"

component App:
  state active = true
  action flip:
    active = !active
  view:
    column:
      view testId="cv-visible" content-visibility="visible" contain-intrinsic-height="none"
      view testId="cv-auto" class=FastRow
      view testId="cih-zero" contain-intrinsic-height="auto 0px"
      view testId="cih-frac" contain-intrinsic-height="auto 36.5px"
      view testId="cv-unset" content-visibility="unset" contain-intrinsic-height="unset"
      view testId="bound"
        content-visibility=(active ? "auto" : "visible")
        contain-intrinsic-height=(active ? "auto 48px" : "none")
"#;
    let plan = contract::compile(source).unwrap();
    let mut r = Runner::boot(
        plan,
        NoData,
        Kernel::with_monospace(),
        Default::default(),
        "/",
    )
    .unwrap();
    let style_of = |r: &Runner<NoData>, id: &str| {
        let k = r.kernel();
        k.node_by_key(k.find_by_test_id(id)[0])
            .unwrap()
            .style
            .clone()
    };

    let visible = style_of(&r, "cv-visible");
    assert!(visible.mask.has(StyleId::ContentVisibility));
    assert_eq!(visible.rare.content_visibility, ContentVisibility::Visible);
    assert!(visible.mask.has(StyleId::ContainIntrinsicHeight));
    assert_eq!(visible.rare.contain_intrinsic_height, Dimension::Auto);

    let auto = style_of(&r, "cv-auto");
    assert_eq!(auto.rare.content_visibility, ContentVisibility::Auto);
    assert_eq!(auto.rare.contain_intrinsic_height, Dimension::Points(36.0));

    let zero = style_of(&r, "cih-zero");
    assert_eq!(zero.rare.contain_intrinsic_height, Dimension::Points(0.0));

    let frac = style_of(&r, "cih-frac");
    assert_eq!(frac.rare.contain_intrinsic_height, Dimension::Points(36.5));

    let unset = style_of(&r, "cv-unset");
    assert!(!unset.mask.has(StyleId::ContentVisibility));
    assert!(!unset.mask.has(StyleId::ContainIntrinsicHeight));

    let bound_on = style_of(&r, "bound");
    assert_eq!(bound_on.rare.content_visibility, ContentVisibility::Auto);
    assert_eq!(
        bound_on.rare.contain_intrinsic_height,
        Dimension::Points(48.0)
    );

    r.act("flip", vec![]).unwrap();
    let bound_off = style_of(&r, "bound");
    assert_eq!(
        bound_off.rare.content_visibility,
        ContentVisibility::Visible
    );
    assert_eq!(bound_off.rare.contain_intrinsic_height, Dimension::Auto);
}

#[test]
fn content_visibility_and_contain_intrinsic_height_refusals_name_rule_and_location() {
    for named_style in [false, true] {
        let wrap = |decl: &str| {
            if named_style {
                format!("style Row\n  {decl}\ncomponent App\n  view\n    view class=Row\n")
            } else {
                format!("component App\n  view\n    view {decl}\n")
            }
        };
        let line = if named_style { 2 } else { 3 };

        for hidden_decl in [
            "content-visibility=\"hidden\"",
            "content-visibility=\"HIDDEN\"",
        ] {
            let hidden = contract::compile(&wrap(hidden_decl)).unwrap_err();
            assert_eq!(hidden.id, "lower-attr-value", "{hidden_decl}");
            assert_eq!(hidden.span.line, line, "{hidden_decl}");
            assert!(
                hidden.message.to_ascii_lowercase().contains("hidden"),
                "{hidden}"
            );
            assert!(hidden.message.contains("find-in-page"), "{hidden}");
            assert!(hidden.message.contains("accessibility tree"), "{hidden}");
        }

        let bogus = contract::compile(&wrap("content-visibility=\"bogus\"")).unwrap_err();
        assert_eq!(bogus.id, "lower-attr-value");
        assert_eq!(bogus.span.line, line);
        assert!(
            bogus.message.contains("\"visible\", \"auto\"") && !bogus.message.contains("hidden"),
            "{bogus}"
        );

        for bare in [
            "contain-intrinsic-height=\"36px\"",
            "contain-intrinsic-height=36",
            "contain-intrinsic-height=\"2rem\"",
        ] {
            let err = contract::compile(&wrap(bare)).unwrap_err();
            assert_eq!(err.id, "lower-attr-value", "{bare}: {err}");
            assert_eq!(err.span.line, line, "{bare}: {err}");
            assert!(err.message.contains("auto <n>px"), "{bare}: {err}");
            assert!(
                err.message.contains("forgets a row's real height")
                    && err.message.contains("scroll position"),
                "{bare}: {err}"
            );
        }

        for invalid in [
            "contain-intrinsic-height=\"auto\"",
            "contain-intrinsic-height=\"auto auto\"",
            "contain-intrinsic-height=\"auto none\"",
            "contain-intrinsic-height=\"auto -36px\"",
            "contain-intrinsic-height=\"auto -1rem\"",
            "contain-intrinsic-height=\"auto -10vh\"",
            "contain-intrinsic-height=\"auto 50%\"",
            "contain-intrinsic-height=\"auto calc(50% + 4px)\"",
            "contain-intrinsic-height=\"auto 36px 48px\"",
            "contain-intrinsic-height=\"36px 48px\"",
        ] {
            let err = contract::compile(&wrap(invalid)).unwrap_err();
            assert_eq!(err.id, "lower-attr-value", "{invalid}: {err}");
            assert_eq!(err.span.line, line, "{invalid}: {err}");
        }

        let size = contract::compile(&wrap("contain-intrinsic-size=\"auto 36px\"")).unwrap_err();
        assert_eq!(size.id, "lower-unknown-attr");
        assert_eq!(size.span.line, line);
        assert!(
            size.message.contains("contain-intrinsic-height") && size.message.contains("width"),
            "{size}"
        );

        for sibling in [
            "contain-intrinsic-width=\"auto 100px\"",
            "contain-intrinsic-block-size=\"auto 36px\"",
            "contain-intrinsic-inline-size=\"auto 100px\"",
        ] {
            let err = contract::compile(&wrap(sibling)).unwrap_err();
            assert_eq!(err.id, "lower-unknown-attr", "{sibling}: {err}");
            assert_eq!(err.span.line, line, "{sibling}: {err}");
            assert!(
                err.message.contains("contain-intrinsic-height"),
                "{sibling}: {err}"
            );
        }
    }

    // Hidden inside an inactive ternary branch is still refused.
    let branch_hidden = contract::compile(
        "component App\n  state flag = false\n  view\n    view content-visibility=(flag ? \"hidden\" : \"auto\")\n",
    )
    .unwrap_err();
    assert_eq!(branch_hidden.id, "lower-attr-value");
    assert_eq!(branch_hidden.span.line, 4);
    assert!(
        branch_hidden.message.contains("accessibility tree"),
        "{branch_hidden}"
    );

    // Non-literal bound expressions are refused by name.
    for (decl, name) in [
        ("content-visibility=v", "content-visibility"),
        ("contain-intrinsic-height=v", "contain-intrinsic-height"),
    ] {
        let err = contract::compile(&format!(
            "component App\n  state v = \"auto\"\n  view\n    view {decl}\n"
        ))
        .unwrap_err();
        assert_eq!(err.id, "lower-attr-value", "{decl}: {err}");
        assert_eq!(err.span.line, 4, "{decl}: {err}");
        assert!(err.message.contains(name), "{decl}: {err}");
    }
}

#[test]
fn vocab_answers_for_content_visibility_and_contain_intrinsic_height() {
    for (name, expected) in [
        ("content-visibility", &["visible", "auto", "hidden"][..]),
        (
            "contain-intrinsic-height",
            &["none", "auto <n>px", "default none"][..],
        ),
    ] {
        let out = std::process::Command::new(env!("CARGO_BIN_EXE_contract"))
            .args(["vocab", name])
            .output()
            .unwrap();
        assert!(out.status.success(), "{name}: {:?}", out.status);
        let text = String::from_utf8(out.stdout).unwrap();
        for needle in expected {
            assert!(
                text.contains(needle),
                "{name}: missing `{needle}` in:\n{text}"
            );
        }
        if name == "contain-intrinsic-height" {
            assert!(
                !text.contains("default auto"),
                "{name}: must not advertise wire default `auto`:\n{text}"
            );
        }
    }
    let json_out = std::process::Command::new(env!("CARGO_BIN_EXE_contract"))
        .args(["vocab", "--json", "contain-intrinsic-height"])
        .output()
        .unwrap();
    assert!(json_out.status.success(), "{:?}", json_out.status);
    let doc: serde_json::Value = serde_json::from_slice(&json_out.stdout).unwrap();
    assert_eq!(doc["attribute"]["rows"][0]["default"], "none", "{doc}");
}
