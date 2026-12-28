//! CSS values and shorthands as authors write them.
use super::*;

#[test]
fn css_grid_rows_compile_with_the_closed_kernel_grammar() {
    contract::compile(
        r#"component App
  state alternate = false
  view
    box display="grid" grid-template-columns=(alternate ? "repeat(2, minmax(80px, 1fr))" : "100px 1fr 25%") grid-template-rows="40px auto" grid-auto-flow="column dense" justify-items="center"
      box grid-column="-3 / span 2" grid-row="2 / -1"
"#,
    )
    .unwrap();

    for (name, value) in [
        ("grid-template-columns", "auto"),
        ("grid-template-rows", "25%"),
        ("grid-column", "2"),
        ("grid-row", "auto / span 2"),
        ("grid-template-columns", "100PX"),
        (
            "grid-template-columns",
            "repeat(auto-fit, minmax(80px, 1fr))",
        ),
        ("grid-template-columns", "fit-content(40px)"),
        ("grid-auto-flow", "DENSE"),
        ("justify-items", "SAFE CENTER"),
        ("grid-template-columns", "[\\\\31 foo] 40px"),
        ("grid-column", "\\\\31 foo / 2"),
        ("grid-row", "2 /* gap */ / span 2"),
        ("grid-template-columns", "1e2%"),
    ] {
        let source = format!("component App\n  view\n    box {name}=\"{value}\"\n");
        contract::compile(&source).unwrap_or_else(|e| panic!("{name}={value}: {e}"));
    }

    contract::compile("component App\n  view\n    box grid-column=2\n").unwrap();

    for (name, value, message) in [
        (
            "grid-template-columns",
            "repeat(2, repeat(2, 40px))",
            "kernel can lay out",
        ),
        (
            "grid-template-rows",
            "minmax(1fr, 20px)",
            "kernel can lay out",
        ),
        ("grid-column", "0 / auto", "nonzero or named line"),
        ("grid-row", "span 0", "nonzero or named line"),
    ] {
        let source = format!("component App\n  view\n    box {name}=\"{value}\"\n");
        let error = contract::compile(&source).unwrap_err();
        assert_eq!(error.id, "lower-attr-value", "{name}={value}: {error:?}");
        assert!(error.message.contains(message), "{name}={value}: {error:?}");
    }

    for (name, value) in [
        ("grid-template-columns", "subgrid [rails]"),
        ("grid-template-columns", "10em 1fr"),
        ("grid-column", "inherit"),
        ("grid-column", "calc(1 + 1)"),
        ("justify-items", "last baseline"),
        ("justify-items", "left legacy"),
        ("grid-template-columns", "repeat(10001, 1px)"),
        ("grid-column", "10001"),
        (
            "grid-template-columns",
            "minmax(auto, f\\\\69 t-content(40px))",
        ),
    ] {
        let source = format!("component App\n  view\n    box {name}=\"{value}\"\n");
        let error = contract::compile(&source).unwrap_err();
        assert_eq!(error.id, "lower-attr-value", "{name}={value}: {error:?}");
    }
}

#[test]
fn percentage_corner_radii_survive_boot_and_dynamic_updates() {
    let plan = contract::compile(
        r#"
component Corners:
  state round = false
  action flip:
    round = !round
  view:
    button press=flip testId="box" width=160 height=80 border-radius=(round ? "50%" : "4px") aria-label="Box":
      view testId="static" border-radius="25%"
"#,
    )
    .unwrap();
    let mut r = Runner::boot(
        plan,
        NoData,
        Kernel::with_monospace(),
        Default::default(),
        "/",
    )
    .unwrap();
    let style = |r: &Runner<NoData>, name: &str| {
        let k = r.kernel();
        let n = k.node_by_key(k.find_by_test_id(name)[0]).unwrap();
        (n.id, n.style.border_radius_top_left.clone())
    };
    let (id, initial) = style(&r, "box");
    assert_eq!(initial, Dimension::Points(4.0));
    assert_eq!(style(&r, "static").1, Dimension::Percent(25.0));
    r.dispatch(id, crate::exact_runner::Event::Press).unwrap();
    assert_eq!(style(&r, "box").1, Dimension::Percent(50.0));
}

#[test]
fn corner_radii_refuse_negative_nonfinite_lengths_percentages_and_auto() {
    for value in ["-1px", "-1%", "auto", "3e38in"] {
        let source = format!("component Corners\n  view\n    view border-radius=\"{value}\"\n");
        assert!(contract::compile(&source).is_err(), "{value}");
    }
}

#[test]
fn overflow_auto_is_a_scroll_container_on_either_axis() {
    let r = boot("component App\n  view\n    column\n      box overflow=\"auto\" testId=\"both\"\n      box overflow-x=\"auto\" testId=\"x\"\n      box overflow-y=\"auto\" testId=\"y\"\n");
    use exact_kernel_style::Overflow;
    assert_eq!(style_of(&r, "both").overflow_x, Overflow::Auto);
    assert_eq!(style_of(&r, "both").overflow_y, Overflow::Auto);
    for name in ["both", "x", "y"] {
        assert!(matches!(
            style_of(&r, name).overflow_x,
            Overflow::Auto | Overflow::Visible
        ));
    }
}

#[test]
fn css_flex_shorthands_lower_in_order_to_the_longhands() {
    for (value, grow, shrink, basis) in [
        ("none", 0.0, 0.0, Dimension::Auto),
        ("auto", 1.0, 1.0, Dimension::Auto),
        ("0 1 auto", 0.0, 1.0, Dimension::Auto),
        ("2", 2.0, 1.0, Dimension::Percent(0.0)),
        ("2 3", 2.0, 3.0, Dimension::Percent(0.0)),
        ("2 3 40px", 2.0, 3.0, Dimension::Points(40.0)),
        ("25%", 1.0, 1.0, Dimension::Percent(25.0)),
        ("40px 2 3", 2.0, 3.0, Dimension::Points(40.0)),
        ("1 1 0", 1.0, 1.0, Dimension::Points(0.0)),
    ] {
        let r = boot(&format!(
            "component App\n  view\n    column\n      box testId=\"item\" flex=\"{value}\"\n"
        ));
        let s = style_of(&r, "item");
        assert_eq!(
            (s.flex_grow, s.flex_shrink, s.flex_basis.clone()),
            (grow, shrink, basis),
            "{value}"
        );
    }
    let r = boot("component App\n  state on = true\n  view\n    column\n      box testId=\"item\" flex=(on ? \"none\" : \"2 3 40px\") flex-shrink=4\n");
    assert_eq!(style_of(&r, "item").flex_shrink, 4.0);
    for value in ["-1", "1 -2 auto", "1 2 3px garbage", "1 2 3"] {
        assert_eq!(refused(&format!("flex=\"{value}\"")).id, "lower-attr-value");
    }
    // A computed basis is the longhands': the refusal says so, and
    // the longhands take it.
    let e = contract::compile(
        "component App\n  state w = 200\n  view\n    row\n      view flex=`0 0 ${w}px`\n",
    )
    .unwrap_err();
    assert!(
        e.message
            .contains("write the longhands, as in `flex-grow=1 flex-shrink=1 flex-basis=w`"),
        "{e}"
    );
    let r = boot("component App\n  state w = 200\n  view\n    row\n      view flex-grow=1 flex-shrink=0 flex-basis=`${w}px` testId=\"item\"\n");
    let s = style_of(&r, "item");
    assert_eq!(
        (s.flex_grow, s.flex_shrink, s.flex_basis.clone()),
        (1.0, 0.0, Dimension::Points(200.0))
    );
}

#[test]
fn a_zero_minimum_scroller_can_shrink_under_a_bounded_column() {
    // A scroll container's automatic minimum is zero: a bare `scroll` is one.
    for scroll in ["scroll flex-shrink=1 min-height=0", "scroll"] {
        for bound in ["height=200", "max-height=200", "max-height=\"100%\""] {
            contract::compile(&format!("component App\n  view\n    column {bound}\n      {scroll}\n        box height=1000\n")).unwrap();
        }
        for parent in ["column", "box height=200"] {
            let src = format!("component App\n  view\n    {parent}\n      {scroll}\n");
            let e = contract::compile(&src).unwrap_err();
            assert_eq!(e.id, "lower-scroll-unbounded");
        }
    }
}

#[test]
fn viewport_units_are_admitted_on_dimension_rows() {
    for unit in exact_kernel_style::ViewportUnit::ALL {
        let r = boot(&format!(
            "component App\n  view\n    box width=\"50{}\" padding-top=\"5{}\" testId=\"item\"\n",
            unit.name(),
            unit.name()
        ));
        assert_eq!(style_of(&r, "item").width, Dimension::Viewport(unit, 50.0));
    }
}

#[test]
fn a_css_width_transition_names_the_engine_limit_not_a_syntax_error() {
    let e = refused("transition=\"width 200ms ease\"");
    assert_eq!(e.id, "lower-attr-value");
    assert!(
        e.message.contains("`width` is a CSS layout property"),
        "{e}"
    );
    assert!(e.message.contains("layout per frame"), "{e}");
    assert!(
        e.message.contains("opacity") && e.message.contains("border-color"),
        "{e}"
    );
    // Each layout property's refusal leads with the row that animates it
    // (LLP 1063 D6), and every example it gives compiles; an inset's needs a
    // positioned box, so it is not a no-op on a static one.
    for p in "width min-width margin flex-basis gap right left top bottom".split(' ') {
        let m = refused(&format!("transition=\"{p} 200ms ease\"")).message;
        assert!(
            m.find("-exact-layout-transition") < m.find("opacity"),
            "{m}"
        );
        let examples: Vec<&str> = m.split('`').filter(|s| s.starts_with("box ")).collect();
        assert_eq!(examples.len(), 1, "{m}");
        let inset = matches!(p, "right" | "left" | "top" | "bottom");
        assert_eq!(examples[0].contains("position=\"absolute\""), inset, "{m}");
        let app = format!("component App\n  state small = false\n  view\n    box position=\"relative\" height=200\n      {}\n", examples[0]);
        contract::compile(&app).unwrap_or_else(|e| panic!("{p}: {e}"));
    }
    assert!(!e.message.contains("not a CSS"), "{e}");
    let malformed = refused("transition=\"opacity 20ms gibberish\"").message;
    assert!(
        malformed.contains("components: `gibberish` is neither a time"),
        "{malformed}"
    );
    let unitless = refused("transition=\"opacity 0.3\"").message;
    assert!(unitless.contains("`0.3` is not a time"), "{unitless}");
    for v in [
        "opacity 200ms ease",
        "border-color 200ms ease",
        "stroke-dashoffset 200ms linear",
        "height 200ms ease",
    ] {
        contract::compile(&format!(
            "component App\n  view\n    box transition=\"{v}\"\n"
        ))
        .unwrap();
    }
}

#[test]
fn cursor_keywords_are_css_and_inherit() {
    for value in exact_kernel_style::StyleId::Cursor.enum_names() {
        let r = boot(&format!(
            "component App\n  view\n    box cursor=\"{value}\"\n      box testId=\"child\"\n"
        ));
        let key = r.kernel().find_by_test_id("child")[0];
        let node = r.kernel().node_by_key(key).unwrap();
        assert_eq!(
            node.computed(exact_kernel_style::StyleId::Cursor),
            exact_kernel_style::RowValue::Enum(value)
        );
    }
}

#[test]
fn css_font_fallback_lists_keep_every_member_in_order() {
    let plan = contract::compile("component App\n  view\n    text \"Fallback\" font-family=\"Inter, system-ui, sans-serif\"\n").unwrap();
    let stack = plan.stacks.last().unwrap();
    let members: Vec<_> = stack
        .members
        .iter()
        .map(|id| plan.stack_member(id).kind)
        .collect();
    assert_eq!(
        members,
        [
            exact_plan::StackMemberKind::Family,
            exact_plan::StackMemberKind::SystemUi,
            exact_plan::StackMemberKind::SansSerif
        ]
    );
    let family = plan.familie(
        plan.stack_member(stack.members.iter().next().unwrap())
            .family
            .unwrap(),
    );
    assert_eq!(plan.str(family.name), "Inter");
    assert_eq!(family.faces.len, 0, "a local family needs no bundled asset");
}

#[test]
fn css_border_and_decoration_shorthands_reset_and_preserve_choices() {
    let source = r##"style Card
  border="2px solid #123456"
component App
  state done = false
  action finish
    done = true
  view
    column
      button "Finish" press=finish testId="finish"
      text "Card" class=Card border-top="thick #abcdef" border-bottom="solid" text-decoration=(done ? "underline line-through" : "none") testId="card"
"##;
    let mut runner = boot(source);
    let card = runner.kernel().find_by_test_id("card")[0];
    let style = runner.kernel().node_by_key(card).unwrap().style;
    assert_eq!(style.border_width_top, 5.0);
    assert_eq!(
        style.border_style_top,
        exact_kernel_style::BorderStyle::None
    );
    assert_eq!(style.border_width_right, 2.0);
    assert_eq!(
        style.border_style_right,
        exact_kernel_style::BorderStyle::Solid
    );
    assert_eq!(style.border_width_bottom, 3.0);
    assert_eq!(
        style.border_color_bottom, None,
        "omitted color resets to currentcolor"
    );
    let button = runner.kernel().find_by_test_id("finish")[0];
    runner
        .dispatch(
            runner.kernel().node_by_key(button).unwrap().id,
            crate::exact_runner::Event::Press,
        )
        .unwrap();
    assert_eq!(
        runner
            .kernel()
            .node_by_key(card)
            .unwrap()
            .style
            .text_decoration_line,
        exact_kernel_style::TextDecorationLine::UnderlineLineThrough
    );
}

#[test]
fn css_native_interaction_gaps_are_named_precisely() {
    for (name, value, reason) in [
        ("user-select", "contain", "selection ownership"),
        ("border", "1px double red", "native painters"),
        ("text-decoration", "underline wavy", "drawn solid"),
    ] {
        let source = format!("component App\n  view\n    text \"x\" {name}=\"{value}\"\n");
        let error = contract::compile(&source).unwrap_err().to_string();
        assert!(error.contains(reason), "{error}");
        assert!(!error.contains("unknown attribute"), "{error}");
    }
    contract::compile("component App\n  view\n    textarea rows=3 maxlength=5 resize=\"none\" user-select=\"none\" aria-label=\"Text\"\n").unwrap();
    contract::compile("component App\n  view\n    text \"x\" user-select=\"all\"\n").unwrap();
}

#[test]
fn css_flex_factor_order_and_intrinsic_basis_refusals_are_precise() {
    let source = |value: &str| format!("component App\n  view\n    box flex=\"{value}\"\n");
    assert!(
        contract::compile(&source("0 auto 1")).is_err(),
        "grow and shrink must be adjacent in CSS"
    );
    contract::compile(&source("20px 0 1")).unwrap();
    contract::compile(&source("NONE")).unwrap();
    for basis in ["content", "min-content", "max-content", "fit-content"] {
        let error = contract::compile(&source(&format!("1 1 {basis}")))
            .unwrap_err()
            .to_string();
        assert!(
            error.contains("intrinsic basis sizing") && error.contains("CSS flex-basis"),
            "{error}"
        );
    }
}

#[test]
fn both_decoration_lines_are_written_as_css_in_either_order() {
    let r = boot("component App\n  view\n    column\n      text \"a\" text-decoration-line=\"underline line-through\" testId=\"a\"\n      text \"b\" text-decoration-line=\"line-through underline\" testId=\"b\"\n");
    for id in ["a", "b"] {
        assert_eq!(
            style_of(&r, id).text_decoration_line,
            exact_kernel_style::TextDecorationLine::UnderlineLineThrough,
            "{id}"
        );
    }
    let e = refused("text-decoration-line=\"underline-line-through\"");
    assert!(
        e.message.contains("is spelled `underline line-through`"),
        "{e}"
    );
    let e = refused("text-decoration=\"underline-line-through\"");
    assert!(
        e.message.contains("is spelled `underline line-through`"),
        "{e}"
    );
}

/// CSS Text Decoration 3 §2.4: the shorthand's parts in any order, and it resets the colour.
#[test]
fn a_decoration_takes_one_colour_and_other_apps_keep_their_plan() {
    let page =
        |attrs: &str| format!("component App\n  view\n    text \"a\" testId=\"a\" {attrs}\n");
    let ink = |attrs: &str| {
        let props = style_of(&boot(&page(attrs)), "a");
        (props.text_decoration_line, props.text_decoration_color)
    };
    use exact_kernel_style::TextDecorationLine::{Underline, UnderlineLineThrough};
    let green =
        exact_kernel_style::Color::parse("#245c46").map(exact_kernel_style::ColorValue::from);
    for (attrs, wanted) in [
        ("text-decoration=\"underline #245c46\"", (Underline, green)),
        (
            "text-decoration=\"#245c46 line-through underline\"",
            (UnderlineLineThrough, green),
        ),
        (
            "text-decoration-line=\"underline\" text-decoration-color=\"#245c46\"",
            (Underline, green),
        ),
        ("text-decoration=\"underline\"", (Underline, None)),
        (
            "text-decoration-color=\"#245c46\" text-decoration=\"underline\"",
            (Underline, None),
        ),
        (
            "text-decoration=\"underline\" text-decoration-color=\"#245c46\"",
            (Underline, green),
        ),
    ] {
        assert_eq!(ink(attrs), wanted, "{attrs}");
    }
    let bytes = |attrs: &str| contract::compile(&page(attrs)).unwrap().encode();
    assert_eq!(
        bytes("text-decoration=\"underline\""),
        bytes("text-decoration-line=\"underline\"")
    );
    for attrs in [
        "text-decoration=\"underline red blue\"",
        "text-decoration=\"underline 2px\"",
        "text-decoration=\"underline dotted red\"",
    ] {
        let error = refused(attrs).message;
        assert!(error.contains("and one colour"), "{attrs}: {error}");
    }
    let error = contract::compile("decoration Wrong\n  text-decoration=\"underline red\"\ncomponent App\n  view\n    text \"a\"\n").unwrap_err().to_string();
    assert!(error.contains("takes no colour of its own"), "{error}");
}

/// A host that draws no line colour takes these styles, and an app that has none pays for none.
#[test]
fn a_choice_without_a_line_colour_binds_the_line_only() {
    let plan = |styles: &str, attrs: &str| {
        let source =
            format!("{styles}component App\n  state on = false\n  view\n    text \"a\" {attrs}\n");
        contract::compile(&source).unwrap_or_else(|e| panic!("{source}: {e}"))
    };
    let choice = |a: &str, b: &str| {
        let styles = format!("style A:\n  {a}\n\nstyle B:\n  {b}\n\n");
        plan(&styles, "class=(on ? A : B)")
    };
    let line = |line: &str| format!("text-decoration-line=\"{line}\"");
    let written = choice(&line("underline"), &line("line-through"));
    let split = choice("text-decoration=\"underline\"", &line("line-through"));
    assert_eq!(split.encode(), written.encode());

    let coloured = |plan: &exact_plan::Plan| {
        let row = exact_kernel_style::StyleId::TextDecorationColor as u16;
        (plan.bindings.iter()).any(|b| b.kind == exact_plan::BindingKind::Style && b.id == row)
    };
    assert!(!coloured(&split));
    // The other arm, or the text itself, has a colour that the shorthand resets.
    assert!(coloured(&choice(
        "text-decoration=\"underline\"",
        "text-decoration-color=\"#245c46\""
    )));
    let media = |sheet: &str| {
        let styles = format!("style A:\n  {sheet}\n  @media (max-width: 600px):\n    text-decoration=\"underline\"\n\n");
        plan(&styles, "class=A")
    };
    assert!(!coloured(&media("opacity=1")));
    assert!(!coloured(&media(&line("line-through"))));
    assert!(coloured(&media("text-decoration-color=\"#245c46\"")));
}

/// CSS's `background` shorthand names the longhand Contract takes.
#[test]
fn the_background_shorthand_names_background_color() {
    let e = refused("background=\"#eee\" width=1 height=1");
    assert!(
        e.message.contains(
            "CSS's `background` shorthand is not taken here: a colour is `background-color`"
        ),
        "{e}"
    );
}

#[test]
fn a_computed_decoration_and_a_class_take_the_css_pair_in_either_order_and_case() {
    let mut r = boot("style Both\n  text-decoration-line=\"Line-Through Underline\"\nstyle Plain\n  opacity=1\n\ncomponent App\n  state n = 0\n  state deco = \"line-through underline\"\n  action next\n    let was = n\n    n = n + 1\n    deco = was == 0 ? \"underline\" : \"overline\"\n  view\n    column\n      button \"Next\" press=next testId=\"next\"\n      text \"a\" text-decoration-line=deco testId=\"a\"\n      text \"b\" class=(n == 0 ? Both : Plain) testId=\"b\"\n");
    let line = |r: &Runner<NoData>, id| style_of(r, id).text_decoration_line;
    use exact_kernel_style::TextDecorationLine as L;
    assert_eq!(line(&r, "a"), L::UnderlineLineThrough);
    assert_eq!(line(&r, "b"), L::UnderlineLineThrough);
    let next = r
        .kernel()
        .node_by_key(r.kernel().find_by_test_id("next")[0])
        .unwrap()
        .id;
    r.dispatch(next, crate::exact_runner::Event::Press).unwrap();
    assert_eq!(line(&r, "a"), L::Underline);
    assert_eq!(
        line(&r, "b"),
        L::None,
        "the class without the row clears it"
    );
    r.dispatch(next, crate::exact_runner::Event::Press).unwrap();
    assert_eq!(
        line(&r, "a"),
        L::None,
        "a value no host draws clears the row"
    );
}
