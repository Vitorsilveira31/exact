//! LLP 1017 P6: named styles, proven on the kernel's rows after boot.
use crate::exact_runner::Kernel;
use crate::exact_runner::{DataError, DataSource, Runner};
use crate::style_snapshot::{project, style};
use exact_kernel_style::{Color, Dimension, WhiteSpace};
use exact_plan::Value;
use std::path::Path;
mod css;

#[derive(Default)]
pub(super) struct NoData;
impl DataSource for NoData {
    fn query(&mut self, source: &str, _: &[Value]) -> Result<Value, DataError> {
        Err(DataError::UnknownSource(source.into()))
    }
}
fn corpus(name: &str) -> String {
    let path = Path::new(env!("CARGO_MANIFEST_DIR"))
        .join("../corpus")
        .join(name);
    std::fs::read_to_string(&path).unwrap_or_else(|e| panic!("{}: {e}", path.display()))
}
#[test]
fn a_class_applies_its_style_and_the_nodes_own_attribute_wins() {
    let r = boot(&corpus("styles.contract"));
    let k = r.kernel();
    let style_of = |id: &str| {
        let key = k.find_by_test_id(id)[0];
        k.node_by_key(key).unwrap().style.clone()
    };
    let card = style_of("card");
    assert_eq!(card.padding_top, Dimension::Points(16.0));
    assert_eq!(card.padding_left, Dimension::Points(16.0));
    assert_eq!(
        card.border_radius_top_left,
        exact_kernel_style::Dimension::Points(16.0)
    );
    assert_eq!(card.row_gap, 10.0);
    assert_eq!(
        card.background_color,
        Some(Color::parse_hex("#ffffffd9").unwrap().into()),
        "`rgba(255, 255, 255, 0.85)` is `#ffffffd9`"
    );
    let tight = style_of("tight");
    assert_eq!(tight.padding_top, Dimension::Points(4.0));
    assert_eq!(tight.padding_bottom, Dimension::Points(4.0));
    assert_eq!(
        tight.border_radius_top_left,
        exact_kernel_style::Dimension::Points(16.0)
    );
    assert_eq!(
        tight.background_color,
        Some(Color::parse_hex("#000000").unwrap().into())
    );
    // A `calc()` of a percentage and a length is one row, not text.
    assert_eq!(style_of("calc").width, Dimension::Calc(100.0, -89.0));
    assert_eq!(tight.white_space, WhiteSpace::Nowrap);
}
#[test]
fn a_class_chooses_between_two_styles_by_state() {
    let plan = contract::compile(&corpus("styles.contract")).unwrap();
    let plan = contract::bake(plan, NoData).unwrap();
    let mut r = Runner::boot(
        plan,
        NoData,
        Kernel::with_monospace(),
        Default::default(),
        "/",
    )
    .unwrap();
    let chip = |r: &Runner<NoData>| {
        let k = r.kernel();
        let node = k.node_by_key(k.find_by_test_id("chip")[0]).unwrap();
        (node.id, node.style.clone())
    };
    let (chip_id, idle) = chip(&r);
    assert_eq!(
        idle.background_color,
        Some(Color::parse_hex("#cccccc").unwrap().into())
    );
    assert_eq!(idle.opacity, 0.5);
    // Only `Active` sets padding: the kernel's default while `Idle` is chosen.
    assert_eq!(idle.padding_top, Dimension::Points(0.0));
    r.dispatch(chip_id, crate::exact_runner::Event::Press)
        .unwrap();
    let (_, active) = chip(&r);
    assert_eq!(
        active.background_color,
        Some(Color::parse_hex("#0000ff").unwrap().into())
    );
    assert_eq!(active.opacity, 1.0);
    assert_eq!(active.padding_top, Dimension::Points(12.0));
    assert_eq!(active.padding_left, Dimension::Points(12.0));
    r.dispatch(chip_id, crate::exact_runner::Event::Press)
        .unwrap();
    let (_, again) = chip(&r);
    assert_eq!(again.opacity, 0.5);
    assert_eq!(again.padding_top, Dimension::Points(0.0));
}

#[test]
fn a_shared_style_follows_each_buttons_destructive_flag() {
    let mut r = boot(
        r#"style Tool:
  appearance="none"
  :disabled:
    opacity=0.25
  :destructive:
    opacity=0.5
  :checked:
    opacity=0.75

component App:
  state remove = false
  action toggle:
    remove = !remove
  view:
    column:
      button "Edit" class=Tool press=toggle testId="edit"
      button "Apply" class=Tool press=toggle destructive=remove testId="apply"
      button "Selected" class=Tool press=toggle destructive=remove aria-pressed=true testId="selected"
      button "Delete" class=Tool press=toggle destructive=true disabled=true testId="off"
"#,
    );
    let edit = r.kernel().find_by_test_id("edit")[0];
    for opacity in [1.0, 0.5, 1.0] {
        assert_eq!(style_of(&r, "edit").opacity, 1.0);
        assert_eq!(style_of(&r, "apply").opacity, opacity);
        assert_eq!(style_of(&r, "selected").opacity, 0.75);
        assert_eq!(style_of(&r, "off").opacity, 0.25);
        let id = r.kernel().node_by_key(edit).unwrap().id;
        r.dispatch(id, crate::exact_runner::Event::Press).unwrap();
    }
}

#[test]
fn destructive_style_color_yields_to_checked_then_disabled() {
    let source = r##"style Tool:
  appearance="none" padding=8
  :disabled:
    color="#0000ff"
  :checked:
    color="#00ff00"
  :destructive:
    color="#ff0000"

component App:
  state step = 0
  action advance:
    step = step + 1
  view:
    button "Tool" testId="tool" class=Tool press=advance destructive=(step > 0)
      aria-pressed=(step >= 2) disabled=(step == 3)
"##;
    let mut r = boot(source);
    let key = r.kernel().find_by_test_id("tool")[0];
    for color in ["#ff0000", "#00ff00", "#0000ff"] {
        let id = r.kernel().node_by_key(key).unwrap().id;
        r.dispatch(id, crate::exact_runner::Event::Press).unwrap();
        assert_eq!(
            style_of(&r, "tool").text_color,
            Color::parse_hex(color).unwrap().into()
        );
    }
}

#[test]
fn destructive_style_costs_no_choice_for_a_literal() {
    let style = "style Tool:\n  appearance=\"none\" padding=8\n";
    let state = "  :destructive:\n    color=\"-exact-system-red\"\n";
    let view = "\ncomponent App:\n  view:\n    button \"Delete\" class=Tool";
    for (role, ink) in [
        ("", ""),
        (" destructive=false", ""),
        (" destructive=true", " color=\"-exact-system-red\""),
    ] {
        let direct = format!("{style}{view}{role}{ink}\n");
        let folded = format!("{style}{state}{view}{role}\n");
        let expected = contract::compile(&direct).unwrap().encode();
        assert_eq!(
            contract::compile(&folded).unwrap().encode(),
            expected,
            "{role}"
        );
        for source in [direct, folded] {
            let (mapped, map) =
                contract::compile_path_source_mapped(Path::new("app.contract"), &source).unwrap();
            assert_eq!(mapped.encode(), expected, "{role}");
            assert_eq!(map.selection_keys().count(), 0, "{role}");
        }
    }
}

#[test]
fn destructive_style_requires_a_button() {
    let invalid = r#"style Tool:
  :destructive:
    color="red"

component App:
  view:
    text "Delete" class=Tool
"#;
    let error = contract::compile(invalid).unwrap_err();
    assert_eq!(error.id, "lower-state-target");
    assert!(error.message.contains("remove `:destructive`"));
}

#[test]
fn literal_destructive_style_normalizes_an_unset_arm() {
    let source = r#"component App:
  state off = false
  view:
    button "Delete" destructive=true appearance="none":
      :destructive:
        color=(off ? none : "red")
"#;
    let button = source.split_once(":\n      :destructive:").unwrap().0;
    let direct = format!("{button} color=(!off ? \"red\" : none)\n");
    let expected = contract::compile(&direct).unwrap().encode();
    assert_eq!(contract::compile(source).unwrap().encode(), expected);
    let path = std::path::Path::new("app.contract");
    let (mapped, _) = contract::compile_path_source_mapped(path, source).unwrap();
    assert_eq!(mapped.encode(), expected);
    let partial = source.replace(
        "off ? none : \"red\"",
        "match some(off) { case some(x) => \"red\", case none => none }",
    );
    assert_eq!(
        contract::compile(&partial).unwrap_err().id,
        "lower-state-row"
    );
}

#[test]
fn a_style_is_refused_with_the_css_name_for_an_old_spelling() {
    let src =
        "style Card\n  radius=16\ncomponent A\n  view\n    column class=Card\n      text \"a\"\n";
    let e = contract::compile(src).unwrap_err();
    assert_eq!(e.id, "lower-unknown-attr");
    assert!(e.message.contains("`border-radius`"), "{e}");
}
#[test]
fn attribute_typos_suggest_only_unambiguous_accepted_spellings() {
    for (typo, correct, value) in [
        ("widht", "width", "100"),
        ("align-item", "align-items", "\"center\""),
        ("paddng", "padding", "12"),
        ("opaccity", "opacity", "0.5"),
        ("backgrounf-color", "background-color", "\"#123456\""),
    ] {
        for style in [false, true] {
            let source = if style {
                format!(
                    "style Card\n  {typo}={value}\ncomponent App\n  view\n    view class=Card\n"
                )
            } else {
                format!("component App\n  view\n    view {typo}={value}\n")
            };
            let error = contract::compile(&source).unwrap_err();
            assert_eq!(error.id, "lower-unknown-attr");
            assert!(
                error
                    .message
                    .ends_with(&format!("; did you mean `{correct}`?")),
                "{error}"
            );
            assert_eq!(error.span.line, if style { 2 } else { 3 });
            contract::compile(&source.replace(typo, correct)).unwrap();
        }
    }
    for name in [
        "overflow-z",
        "unrelated-property",
        "éwidth",
        "xy",
        &"w".repeat(65),
    ] {
        let source = format!("component App\n  view\n    view {name}=1\n");
        let error = contract::compile(&source).unwrap_err();
        assert!(!error.message.contains("did you mean"), "{error}");
    }
    let error = contract::compile(
        "style Card\n  tesId=\"x\"\ncomponent App\n  view\n    view class=Card\n",
    )
    .unwrap_err();
    assert!(
        !error.message.contains("did you mean"),
        "style must not suggest props: {error}"
    );
    let error = contract::compile("component App\n  view\n    view tesId=\"x\"\n").unwrap_err();
    assert!(error.message.contains("did you mean `testId`"), "{error}");
}
#[test]
fn enum_refusals_list_accepted_values_and_each_suggestion_compiles() {
    use exact_kernel_style::StyleId;
    for (attr, row, invalid) in [
        ("align-items", StyleId::AlignItems, "middle"),
        ("display", StyleId::Display, "flexbox"),
        ("overflow", StyleId::OverflowX, "truncate"),
        ("object-fit", StyleId::ObjectFit, "stretch"),
        ("font-style", StyleId::FontStyle, "slanted"),
        ("position", StyleId::PositionType, "pinned"),
        ("border-style", StyleId::BorderStyleTop, "double"),
        ("align-self", StyleId::AlignSelf, "middle"),
        (
            "overscroll-behavior",
            StyleId::OverscrollBehaviorX,
            "bounce",
        ),
        (
            "overscroll-behavior-x",
            StyleId::OverscrollBehaviorX,
            "bounce",
        ),
        (
            "overscroll-behavior-y",
            StyleId::OverscrollBehaviorY,
            "bounce",
        ),
        ("scrollbar-width", StyleId::ScrollbarWidth, "wide"),
        ("scroll-behavior", StyleId::ScrollBehavior, "instant"),
        (
            "background-attachment",
            StyleId::BackgroundAttachment,
            "local",
        ),
        ("touch-action", StyleId::TouchAction, "swipe"),
        ("cursor", StyleId::Cursor, "hand"),
        ("dynamic-range-limit", StyleId::DynamicRangeLimit, "high"),
    ] {
        for named_style in [false, true] {
            let source = if named_style {
                format!("style Card\n  {attr}=\"{invalid}\"\ncomponent App\n  view\n    view class=Card testId=\"target\"\n")
            } else {
                format!("component App\n  view\n    view {attr}=\"{invalid}\" testId=\"target\"\n")
            };
            let error = contract::compile(&source).unwrap_err();
            assert_eq!(error.id, "lower-attr-value");
            assert_eq!(error.span.line, if named_style { 2 } else { 3 });
            let values = error.message.split_once("expected one of ").unwrap().1;
            let values = values.split_once("; ").map_or(values, |(list, _)| list);
            let expected = row
                .enum_names()
                .iter()
                .map(|name| format!("{name:?}"))
                .collect::<Vec<_>>()
                .join(", ");
            assert_eq!(values, expected);
            // Use the actual diagnostic's choices as authored literals.
            for value in values.split(", ") {
                let corrected = source.replace(&format!("\"{invalid}\""), value);
                let plan =
                    contract::compile(&corrected).unwrap_or_else(|e| panic!("{corrected}: {e}"));
                let r = Runner::boot(
                    plan,
                    NoData,
                    Kernel::with_monospace(),
                    Default::default(),
                    "/",
                )
                .unwrap();
                let k = r.kernel();
                let style = &k.node_by_key(k.find_by_test_id("target")[0]).unwrap().style;
                assert!(style.mask.has(row), "authored row must reach the kernel");
                let exact_kernel_style::RowValue::Enum(actual) = style.get(row) else {
                    panic!("expected enum row")
                };
                assert_eq!(format!("{actual:?}"), value, "{corrected}");
            }
        }
    }
    let error =
        contract::compile("component App\n  view\n    view wrap-flow=\"start\"\n").unwrap_err();
    assert_eq!(error.id, "lower-attr-value");
    assert!(error.message.contains("Write one of auto, both"), "{error}");
    assert!(
        !error.message.contains("expected one of"),
        "narrow authoring rule remains authoritative"
    );
}
#[test]
fn nowrap_and_tabular_nums_reach_the_kernel_and_other_numeric_keywords_are_refused_by_name() {
    // @ref LLP 1053 §0 G4, G5
    let source = "component App\n  state tab = true\n  view\n    text \"111\" testId=\"target\" white-space=\"nowrap\" font-variant-numeric=(tab ? \"tabular-nums\" : \"normal\")\n";
    let plan = contract::compile(source).unwrap();
    let r = Runner::boot(
        plan,
        NoData,
        Kernel::with_monospace(),
        Default::default(),
        "/",
    )
    .unwrap();
    let k = r.kernel();
    let style = &k.node_by_key(k.find_by_test_id("target")[0]).unwrap().style;
    assert_eq!(style.white_space, exact_kernel_style::WhiteSpace::Nowrap);
    assert_eq!(style.font_variant_numeric, 1);
    for word in ["oldstyle-nums", "slashed-zero", "tabular-nums slashed-zero"] {
        let error = contract::compile(&format!(
            "component App\n  view\n    text \"1\" font-variant-numeric=\"{word}\"\n"
        ))
        .unwrap_err();
        assert_eq!(error.id, "lower-attr-value");
        assert!(
            error
                .message
                .contains("implements only `normal` and `tabular-nums`"),
            "{error}"
        );
    }
    let error = contract::compile(
        "component App\n  view\n    text \"1\" font-variant-numeric=\"tabular\"\n",
    )
    .unwrap_err();
    assert!(
        error
            .message
            .ends_with("expected one of \"normal\", \"tabular-nums\""),
        "{error}"
    );
}
/// A size that is no text size category is refused at its word, also where a state chooses it.
#[test]
fn a_text_size_limit_takes_the_text_size_categories() {
    let source = |value: &str| {
        format!(
            "component App:\n  state held = true\n  view:\n    row -exact-max-text-size={value}:\n      text \"12:04\"\n"
        )
    };
    for value in ["\"xxx-large\"", "(held ? \"accessibility-1\" : \"none\")"] {
        contract::compile(&source(value)).unwrap();
    }
    for (value, word) in [
        ("\"huge\"", "huge"),
        ("(held ? \"huge\" : \"none\")", "huge"),
        ("\"XXX-Large\"", "XXX-Large"),
    ] {
        let error = contract::compile(&source(value)).unwrap_err();
        assert!(error.message.contains(word), "{error}");
        assert!(error.message.contains("\"xxx-large\""), "{error}");
        assert_eq!(error.span.line, 4, "{error}");
    }
}

#[test]
fn text_wrap_shorthand_and_longhand_reach_the_kernel() {
    let source = "component App:\n  view:\n    column text-wrap=\"balance\":\n      text \"Settle every thread in this section and keep the newest one open\" testId=\"balanced\"\n      text \"Plain\" text-wrap-style=\"auto\" testId=\"auto\"\n      text \"Pretty\" text-wrap=\"pretty\" testId=\"pretty\"\n";
    let r = boot(source);
    let row = exact_kernel_style::StyleId::TextWrapStyle;
    for (id, expected) in [
        ("balanced", "balance"),
        ("auto", "auto"),
        ("pretty", "pretty"),
    ] {
        let node = r
            .kernel()
            .node_by_key(r.kernel().find_by_test_id(id)[0])
            .unwrap();
        let style = node.computed_style(exact_kernel_style::StyleMask::INHERITED);
        assert_eq!(style.get(row), exact_kernel_style::RowValue::Enum(expected));
    }
}
#[test]
fn auto_enum_literals_in_branches_keep_dimension_refusals_separate() {
    let source = "component App\n  state chosen = true\n  view\n    view testId=\"target\" align-self=(chosen ? \"auto\" : \"center\") width=\"auto\"\n";
    let plan = contract::compile(source).unwrap();
    let r = Runner::boot(
        plan,
        NoData,
        Kernel::with_monospace(),
        Default::default(),
        "/",
    )
    .unwrap();
    let k = r.kernel();
    let style = &k.node_by_key(k.find_by_test_id("target")[0]).unwrap().style;
    assert_eq!(style.align_self, exact_kernel_style::AlignSelf::Auto);
    assert_eq!(style.width, Dimension::Auto);
    let error =
        contract::compile("component App\n  view\n    view padding=\"auto\"\n").unwrap_err();
    assert_eq!(error.id, "lower-attr-value");
    assert!(
        error.message.ends_with("`auto` is not admitted here"),
        "{error}"
    );
}

pub(super) fn boot(src: &str) -> Runner<NoData> {
    let plan = contract::bake(contract::compile(src).unwrap(), NoData).unwrap();
    Runner::boot(
        plan,
        NoData,
        Kernel::with_monospace(),
        Default::default(),
        "/",
    )
    .unwrap()
}

pub(super) fn style_of(r: &Runner<NoData>, id: &str) -> exact_kernel_style::StyleProps {
    let k = r.kernel();
    k.node_by_key(k.find_by_test_id(id)[0])
        .unwrap()
        .style
        .clone()
}

fn refused(attrs: &str) -> contract::CompileError {
    contract::compile(&format!("component App\n  view\n    view {attrs}\n")).unwrap_err()
}

/// LLP 1053 G1: CSS `aspect-ratio` — `auto`, a ratio, or both.
#[test]
fn aspect_ratio_takes_the_css_grammar() {
    use exact_kernel_style::ratio::AspectRatio;
    let r = boot("component App\n  state wide = true\n  view\n    column\n      view aspect-ratio=\"16 / 9\" testId=\"a\"\n      view aspect-ratio=1.5 testId=\"b\"\n      view aspect-ratio=\"auto 4/3\" testId=\"c\"\n      view aspect-ratio=\"auto\" testId=\"d\"\n      view aspect-ratio=(wide ? \"2/1\" : \"1\") testId=\"e\"\n");
    for (id, css) in [
        ("a", "16/9"),
        ("b", "1.5"),
        ("c", "auto 4/3"),
        ("d", "auto"),
        ("e", "2/1"),
    ] {
        assert_eq!(
            style_of(&r, id).rare.aspect_ratio,
            AspectRatio::parse(css).unwrap(),
            "{id}"
        );
    }
    for value in ["-1", "\"16:9\"", "\"auto auto\"", "\"50%\"", "\"1 / -2\""] {
        let e = refused(&format!("aspect-ratio={value}"));
        assert_eq!(e.id, "lower-attr-value", "{value}: {e}");
    }
    assert!(refused("aspect-ratio=\"16:9\"")
        .message
        .contains("auto 4 / 3"));
}

#[test]
fn an_intrinsic_flex_basis_is_refused_in_any_case() {
    for word in ["max-content", "Max-Content", "FIT-CONTENT", "Content"] {
        for attrs in [
            format!("flex-basis=\"{word}\""),
            format!("flex=\"1 1 {word}\""),
        ] {
            let e = refused(&attrs);
            assert_eq!(e.id, "lower-flex-basis", "{attrs}: {e}");
        }
    }
}

/// An atom's lengths and line keywords have the case rules of a box's `border` and `outline`.
#[test]
fn an_atoms_borders_and_lengths_read_any_case() {
    use exact_kernel_style::PropId;
    let source = |rows: &str| {
        format!("atom mention prefix=\"@\"\n  {rows}\ncomponent App\n  view\n    text \"@a\" testId=\"a\" markup=\"markdown\" atoms=\"mention\"\n")
    };
    let tables = |rows: &str| {
        let r = boot(&source(rows));
        let k = r.kernel();
        let node = k.node_by_key(k.find_by_test_id("a")[0]).unwrap();
        [PropId::Atoms, PropId::AtomStyles].map(|id| format!("{:?}", node.props.get(id)))
    };
    for (upper, lower) in [
        ("border=\"1PX SOLID red\"", "border=\"1px solid red\""),
        ("border=\"Thin Solid red\"", "border=\"thin solid red\""),
        ("border=\"NONE\"", "border=\"none\""),
        ("outline=\"2PX Solid red\"", "outline=\"2px solid red\""),
        ("outline=\"None\"", "outline=\"none\""),
        (
            "padding-inline=\"0.5EM\" border-radius=\"4Px\"",
            "padding-inline=\"0.5em\" border-radius=\"4px\"",
        ),
    ] {
        assert_eq!(tables(upper), tables(lower), "{upper}");
    }
    assert_ne!(
        tables("border=\"1px solid red\""),
        tables("border=\"none\"")
    );
    for rows in [
        "border=\"1QX SOLID red\"",
        "outline=\"1qx solid red\"",
        "border=\"-2PX SOLID red\"",
        "border=\"-2px solid red\"",
    ] {
        let e = contract::compile(&source(rows)).unwrap_err();
        assert_eq!(e.id, "lower-atom-style", "{rows}: {e}");
    }
}

/// LLP 1053 G3: `flex-grow` is the longhand (`flex-basis` stays `auto`);
/// the later of `flex` and `flex-grow` sets the grow factor, as the later
/// CSS declaration wins; a negative factor is refused.
#[test]
fn flex_grow_is_a_longhand_and_the_later_binding_wins() {
    let r = boot("component App\n  view\n    row\n      view flex-grow=1 testId=\"grow\"\n      view flex=1 flex-grow=3 testId=\"flex-then-grow\"\n      view flex-grow=3 flex=1 testId=\"grow-then-flex\"\n");
    let grow = style_of(&r, "grow");
    assert_eq!(
        (grow.flex_grow, grow.flex_shrink, grow.flex_basis.clone()),
        (1.0, 1.0, Dimension::Auto)
    );
    let a = style_of(&r, "flex-then-grow");
    assert_eq!(
        (a.flex_grow, a.flex_basis.clone()),
        (3.0, Dimension::Percent(0.0))
    );
    let b = style_of(&r, "grow-then-flex");
    assert_eq!(
        (b.flex_grow, b.flex_basis.clone()),
        (1.0, Dimension::Percent(0.0))
    );
    for attrs in ["flex-grow=-1", "flex-shrink=-1", "flex=-2"] {
        let e = refused(attrs);
        assert_eq!(e.id, "lower-attr-value", "{attrs}: {e}");
        assert!(e.message.contains("nonnegative"), "{e}");
    }
}

/// LLP 1053: `direction` is CSS `direction` (inherited), no longer an old
/// spelling of `flex-direction`.
#[test]
fn direction_is_css_direction() {
    use exact_kernel_style::Direction;
    let r = boot("component App\n  view\n    column direction=\"rtl\" testId=\"outer\"\n      text \"שלום\" testId=\"inner\"\n");
    assert_eq!(style_of(&r, "outer").direction, Direction::Rtl);
    let k = r.kernel();
    let inner = k.node_by_key(k.find_by_test_id("inner")[0]).unwrap();
    assert_eq!(
        inner
            .computed_style(exact_kernel_style::StyleMask::INHERITED)
            .direction,
        Direction::Rtl
    );
    let e = refused("direction=\"row\"");
    assert_eq!(e.id, "lower-attr-value");
    assert!(e.message.contains("\"ltr\", \"rtl\""), "{e}");
    let e = refused("flexDirection=\"row\"");
    assert!(e.message.contains("`flex-direction`"), "{e}");
}

/// CSS's `transparent` is a colour wherever a colour is: a literal, a
/// computed value, a `light-dark()` arm and a border side.
#[test]
fn transparent_is_a_colour() {
    let src = "component A:\n  state on = false\n  action flip:\n    on = !on\n  view:\n    column:\n      button testId=\"flip\" press=flip width=10 height=10 aria-label=\"Flip\"\n      box testId=\"box\"\n        background-color=\"transparent\"\n        color=(on ? \"#ff0000\" : \"TRANSPARENT\")\n        border-color=\"transparent currentcolor\"\n      text \"a\" testId=\"text\" background-color=\"light-dark(transparent, #000000)\"\n";
    let plan = contract::compile(src).unwrap_or_else(|e| panic!("{e}"));
    let plan = contract::bake(plan, NoData).unwrap();
    let mut r = Runner::boot(
        plan,
        NoData,
        Kernel::with_monospace(),
        Default::default(),
        "/",
    )
    .unwrap();
    let clear = Color::rgba(0, 0, 0, 0);
    fn style(r: &Runner<NoData>, id: &str) -> exact_kernel_style::StyleProps {
        let k = r.kernel();
        k.node_by_key(k.find_by_test_id(id)[0])
            .unwrap()
            .style
            .clone()
    }
    let b = style(&r, "box");
    assert_eq!(b.background_color, Some(clear.into()));
    assert_eq!(b.text_color, clear.into());
    assert_eq!(b.border_colors(clear.into())[0], clear.into());
    assert_eq!(
        style(&r, "text").background_color,
        Some(exact_kernel_style::ColorValue::LightDark(
            clear,
            Color::parse_hex("#000000").unwrap()
        ))
    );
    let flip = {
        let k = r.kernel();
        k.node_by_key(k.find_by_test_id("flip")[0]).unwrap().id
    };
    r.dispatch(flip, crate::exact_runner::Event::Press).unwrap();
    assert_eq!(
        style(&r, "box").text_color,
        Color::parse_hex("#ff0000").unwrap().into()
    );
}

/// LLP 1066: `background-image` takes `none` or one gradient — as an
/// attribute, in a `style`, and in a conditional — and what no host draws
/// is refused at compile time, by name.
#[test]
fn background_image_takes_one_gradient_and_refuses_the_rest_by_name() {
    use exact_kernel_style::gradient::BackgroundImage;
    let fade = "linear-gradient(transparent, light-dark(#ffffff, #000000) 40%)";
    let r = project(&format!("style Veil\n  background-image=\"{fade}\"\n\ncomponent App\n  state on = true\n  view\n    column\n      view class=Veil testId=\"a\"\n      view background-image=(on ? \"radial-gradient(circle at top, #000, #fff)\" : \"none\") testId=\"b\"\n      view background-image=\"none\" testId=\"c\"\n"));
    assert_eq!(
        style(&r, "a").background_image,
        BackgroundImage::parse(fade).unwrap()
    );
    assert!(style(&r, "a")
        .background_image
        .gradient()
        .unwrap()
        .is_scheme_aware());
    assert_eq!(
        style(&r, "b").background_image,
        BackgroundImage::parse("radial-gradient(circle at top, #000, #fff)").unwrap()
    );
    assert_eq!(style(&r, "c").background_image.gradient(), None);
    for (value, says) in [
        (
            "repeating-conic-gradient(#000, #fff)",
            "repeating-conic-gradient() is not implemented",
        ),
        ("url(a.png)", "an image as a background is not implemented"),
        (
            "linear-gradient(#000, #fff), linear-gradient(#000, #fff), linear-gradient(#000, #fff), linear-gradient(#000, #fff), linear-gradient(#fff, #000)",
            "at most four background layers",
        ),
        ("linear-gradient(red, blurple)", "a stop's colour is"),
        (
            "linear-gradient(#000 10, #fff)",
            "a stop's position is a percentage",
        ),
    ] {
        let e = refused(&format!("background-image=\"{value}\""));
        assert_eq!(e.id, "lower-attr-value", "{value}: {e}");
        assert!(e.message.contains(says), "{value}: {e}");
    }
    let e =
        refused("background-image=(true ? \"none\" : \"repeating-conic-gradient(#000, #fff)\")");
    assert!(e.message.contains("conic"), "{e}");
    // A computed value's own text (a grid the web painted and the Mac dropped): the function
    // it names is refused on every target.
    let e = refused(
        "background-image=`repeating-radial-gradient(#0001 0 1px, transparent 1px ${10}px)`",
    );
    assert_eq!(e.id, "lower-attr-value", "{e}");
    assert!(
        e.message
            .contains("repeating-radial-gradient() is not implemented"),
        "{e}"
    );
    let e = refused("mask-image=(true ? `url(${\"a\"}.png)` : \"none\")");
    assert!(e.message.contains("image as a background"), "{e}");
    let hatch = project("component App\n  state stop = 5.657\n  view\n    view testId=\"hatch\" background-image=`repeating-linear-gradient(-45deg, transparent 0 4.243px, #e6e6e6 4.243px ${stop}px)`\n");
    assert!(
        style(&hatch, "hatch")
            .background_image
            .gradient()
            .unwrap()
            .repeating
    );
    let fine = project("component App\n  state stop = 40\n  view\n    view background-image=`linear-gradient(#000, #fff ${stop}%)` testId=\"a\"\n");
    assert!(style(&fine, "a").background_image.gradient().is_some());
}

#[test]
fn backdrop_saturation_is_admitted_alone_and_beside_blur() {
    for value in [
        "saturate(0)",
        "saturate(1.14)",
        "saturate(180%)",
        "saturate()",
        "blur(12px) saturate(1.14)",
        "saturate(180%) blur(4px)",
    ] {
        contract::compile(&format!(
            "component App\n  view\n    box backdrop-filter=\"{value}\"\n"
        ))
        .unwrap_or_else(|e| panic!("{value}: {e}"));
    }
}

#[test]
fn pre_and_backdrop_filter_reach_the_kernel_and_the_rest_of_css_filters_is_refused_by_name() {
    // @ref LLP 1053 G5; LLP 1053.000 D1 — a dynamic value takes the same
    // grammar at run time as a literal at compile time.
    let source = "component App\n  state blur = 8\n  state saturation = 1.14\n  view\n    main\n      box testId=\"glass\" backdrop-filter=\"blur(\" + blur.toString() + \"px) saturate(\" + saturation.toString() + \" )\"\n        text \"a\\tb\" testId=\"code\" white-space=\"pre\"\n      box testId=\"plain\" backdrop-filter=\"none\"\n";
    let plan = contract::compile(source).unwrap();
    let r = Runner::boot(
        plan,
        NoData,
        Kernel::with_monospace(),
        Default::default(),
        "/",
    )
    .unwrap();
    let k = r.kernel();
    let style = |id: &str| {
        k.node_by_key(k.find_by_test_id(id)[0])
            .unwrap()
            .style
            .clone()
    };
    assert_eq!(
        style("code").white_space,
        exact_kernel_style::WhiteSpace::Pre
    );
    assert_eq!(
        style("glass").backdrop_filter.css(),
        "blur(8px) saturate(1.14)"
    );
    assert_eq!(style("plain").backdrop_filter.css(), "none");
    for (value, named) in [
        ("saturate(-1)", "nonnegative"),
        ("brightness(1.2)", "`brightness()` is CSS"),
        ("url(#f)", "`url()` is CSS"),
        ("blur(2em)", "a length in px"),
    ] {
        let error = contract::compile(&format!(
            "component App\n  view\n    box backdrop-filter=\"{value}\"\n"
        ))
        .unwrap_err();
        assert_eq!(error.id, "lower-attr-value");
        assert!(error.message.contains(named), "{error}");
    }
}

/// LLP 1053.000.000.000 D1: `glassGroup="auto"`, alone or in a choice with
/// numbers (nested too), lowers to the reserved `-1`; every literal arm is a
/// spacing from 0 to 10,000; any other string is refused.
#[test]
fn a_glass_group_may_take_its_spacing_from_its_gap() {
    use exact_kernel_style::{PropId, PropValue};
    let plan = contract::compile(
        r#"component App:
  state wide = true
  state inner = true
  action flip:
    wide = !wide
  action turn:
    inner = !inner
  view:
    column:
      row testId="auto" glassGroup="auto" gap=8
      row testId="choice" glassGroup=(wide ? "auto" : 12)
      row testId="nested" glassGroup=(wide ? (inner ? 4 : "auto") : 12)
      Group(spacing="auto")
      button testId="flip" press=flip:
        text "flip"
      button testId="turn" press=turn:
        text "turn"
component Group:
  props:
    spacing: string
  state on = true
  derive mode = "auto"
  view:
    column:
      row testId="forwarded" glassGroup=(on ? "auto" : spacing)
      row testId="shared" glassGroup=(on ? mode : mode)
"#,
    )
    .unwrap();
    let plan = contract::bake(plan, NoData).unwrap();
    let mut r = Runner::boot(
        plan,
        NoData,
        Kernel::with_monospace(),
        Default::default(),
        "/",
    )
    .unwrap();
    let spacing = |r: &Runner<NoData>, id: &str| {
        let k = r.kernel();
        k.node_by_key(k.find_by_test_id(id)[0])
            .unwrap()
            .props
            .get(PropId::GlassGroup)
            .cloned()
    };
    assert_eq!(spacing(&r, "auto"), Some(PropValue::Float(-1.0)));
    assert_eq!(spacing(&r, "choice"), Some(PropValue::Float(-1.0)));
    assert_eq!(spacing(&r, "nested"), Some(PropValue::Float(4.0)));
    // A component's derive read twice is a `let`.
    assert_eq!(spacing(&r, "shared"), Some(PropValue::Float(-1.0)));
    // A component's string prop forwarding "auto".
    assert_eq!(spacing(&r, "forwarded"), Some(PropValue::Float(-1.0)));
    let id = |r: &Runner<NoData>, t: &str| {
        let k = r.kernel();
        k.node_by_key(k.find_by_test_id(t)[0]).unwrap().id
    };
    // The nested "auto" arm, reached.
    let turn = id(&r, "turn");
    r.dispatch(turn, crate::exact_runner::Event::Press).unwrap();
    assert_eq!(spacing(&r, "nested"), Some(PropValue::Float(-1.0)));
    let flip = id(&r, "flip");
    r.dispatch(flip, crate::exact_runner::Event::Press).unwrap();
    assert_eq!(spacing(&r, "choice"), Some(PropValue::Float(12.0)));
    assert_eq!(spacing(&r, "nested"), Some(PropValue::Float(12.0)));
    for (value, id, says) in [
        ("\"wide\"", "lower-attr-value", "or `\"auto\"`"),
        // Only the literal `"auto"` is a spacing; another string in a choice is refused.
        ("(w ? \"wide\" : 4)", "lower-attr-value", "or `\"auto\"`"),
        ("(w ? \"auto\" : -2)", "lower-attr-value", "from 0 to 10000"),
        ("(w ? 20000 : 4)", "lower-attr-value", "from 0 to 10000"),
        // A shared derive's spacing is range-checked through its `let`.
        (
            "(w ? (w ? -2 : 8) : (w ? -2 : 8))",
            "lower-attr-value",
            "from 0 to 10000",
        ),
    ] {
        let source =
            format!("component App\n  state w = true\n  view\n    box glassGroup={value}\n");
        let error = contract::compile(&source).unwrap_err();
        assert_eq!(error.id, id, "{value}: {error:?}");
        assert!(error.message.contains(says), "{value}: {error:?}");
    }
}

/// LLP 1053.000.000 D1, D6: `glassGroup` is a float prop in points that
/// makes no containing block, refused out of range and where a group cannot
/// be: beside the element's own material, on a scroll, on a canvas.
#[test]
fn a_glass_group_is_a_spacing_and_refused_where_it_cannot_group() {
    use exact_kernel_style::{PositionType::Static, PropId, PropValue};
    let plan = contract::compile(
        r#"component App
  state gap = 8
  view
    column position="relative"
      row testId="group" glassGroup=12
        box testId="lit" backgroundMaterial="glass"
        box position="absolute"
      row testId="bound" glassGroup=gap
"#,
    )
    .unwrap();
    let plan = contract::bake(plan, NoData).unwrap();
    let r = Runner::boot(
        plan,
        NoData,
        Kernel::with_monospace(),
        Default::default(),
        "/",
    )
    .unwrap();
    let k = r.kernel();
    for (id, spacing) in [("group", 12.0), ("bound", 8.0)] {
        let node = k.node_by_key(k.find_by_test_id(id)[0]).unwrap();
        assert_eq!(
            node.props.get(PropId::GlassGroup),
            Some(&PropValue::Float(spacing)),
            "{id}"
        );
        // A group holding an absolute child is not its containing block.
        assert_eq!(node.style.position_type, Static, "{id}");
    }
    for (source, id, says) in [
        ("box glassGroup=-1", "lower-attr-value", "from 0 to 10000"),
        (
            "box glassGroup=20000",
            "lower-attr-value",
            "from 0 to 10000",
        ),
        (
            "box glassGroup=4 backgroundMaterial=\"glass\"",
            "lower-glass-group",
            "put the group on the parent",
        ),
        (
            "box glassGroup=4 backdrop-filter=\"blur(8px)\"",
            "lower-glass-group",
            "`backdrop-filter`",
        ),
        (
            "box glassGroup=4 overflow=\"scroll\" height=40",
            "lower-glass-group",
            "inside the scroll",
        ),
        (
            "scroll glassGroup=4 height=40",
            "lower-glass-group",
            "inside the scroll",
        ),
        (
            "canvas glassGroup=4",
            "lower-glass-group",
            "enclosing `box`",
        ),
    ] {
        let error =
            contract::compile(&format!("component App\n  view\n    {source}\n")).unwrap_err();
        assert_eq!(error.id, id, "{source}: {error:?}");
        assert!(error.message.contains(says), "{source}: {error:?}");
    }
    contract::compile("component App\n  view\n    box glassGroup=0 overflow=\"hidden\"\n").unwrap();
}

/// LLP 1074 T1: `position` is `static` unless authored, except on a box that
/// contains its absolutely positioned descendants on every host, which is
/// lowered `relative`; an authored `static` there is refused.
#[test]
fn a_box_that_clips_transforms_or_animates_is_lowered_relative() {
    use exact_kernel_style::PositionType::{Absolute, Relative, Static};
    let r = boot(
        r#"style Overlay
  position="absolute"
component App
  view
    column testId="plain"
      box testId="clips" overflow="hidden"
      box testId="moves" translate="4px 0px"
      box testId="presses"
        :active
          scale=0.96
      box testId="fades" transition="opacity 100ms"
      box testId="glass" backgroundMaterial="glass"
      box testId="dim" opacity=0.5
      box testId="raised" z-index=2 top=4
      scroll testId="scrolls" height=40
      canvas testId="draws"
      box testId="pinned" position="absolute" overflow="hidden"
      box testId="named" position="relative"
      box testId="open" overflow="visible"
      box testId="clips-holding" overflow="hidden"
        box position="absolute"
      box testId="clips-class" overflow="hidden"
        box class=Overlay
      box testId="clips-override" overflow="hidden"
        box class=Overlay position="relative"
      box testId="clips-a-component" overflow="hidden"
        Pin()
component Pin
  view
    box position="absolute"
"#,
    );
    let k = r.kernel();
    for (id, position) in [
        ("plain", Static),
        // Nothing absolute can be under them (exp/clip-narrow).
        ("clips", Static),
        ("moves", Static),
        ("presses", Static),
        ("fades", Static),
        ("clips-holding", Relative),
        ("clips-class", Relative),
        ("clips-override", Static),
        ("clips-a-component", Relative),
        ("glass", Relative),
        ("dim", Static),
        ("raised", Static),
        ("scrolls", Relative),
        ("draws", Relative),
        ("pinned", Absolute),
        ("named", Relative),
        ("open", Static),
    ] {
        let key = k.find_by_test_id(id)[0];
        assert_eq!(
            k.node_by_key(key).unwrap().style.position_type,
            position,
            "{id}"
        );
    }
    let error = contract::compile(
        "component App\n  view\n    box position=\"static\" overflow=\"hidden\"\n",
    )
    .unwrap_err();
    assert_eq!(error.id, "lower-attr-value");
    assert!(error.message.contains("remove `position`"), "{error:?}");
    contract::compile("component App\n  view\n    box position=\"static\"\n").unwrap();
    let error = contract::compile(
        "component App\n  state on = true\n  view\n    box position=(on ? \"relative\" : \"static\") overflow=\"hidden\"\n",
    )
    .unwrap_err();
    assert_eq!(error.id, "lower-attr-value");
    assert!(
        error
            .message
            .contains("must be `relative`, `absolute`, `sticky` or `fixed`"),
        "{error:?}"
    );
    contract::compile(
        "component App\n  state on = true\n  view\n    box position=(on ? \"relative\" : \"static\")\n",
    )
    .unwrap();
    contract::compile(
        "component App\n  state on = true\n  view\n    box position=(on ? \"relative\" : \"absolute\") overflow=\"hidden\"\n",
    )
    .unwrap();
}

#[test]
fn logical_alignment_keywords_compile_from_the_schema() {
    for property in [
        "align-items",
        "align-self",
        "justify-items",
        "justify-content",
        "align-content",
    ] {
        for keyword in ["start", "end", "self-start", "self-end"] {
            if property.ends_with("content") && keyword.starts_with("self-") {
                continue;
            }
            let source = format!(
                "component App\n  view\n    box {property}=\"{keyword}\" direction=\"rtl\"\n"
            );
            contract::compile(&source).unwrap_or_else(|e| panic!("{property}: {keyword}: {e}"));
        }
    }
}

#[test]
fn host_context_transform_recipients_contain_absolute_descendants() {
    use exact_kernel_style::PositionType::{Relative, Static};
    let source = r#"style Panel
  position = "absolute"
component App
  state shown = true
  view
    column width=300 height=400
      box testId="unrelated" height=10
      scroll height=60
        box testId="source-content"
          box id="bubble" height=30
      box class=Panel left=20 top=80 width=200 height=200
        row testId="branch" gap=10
          box contextTarget="bubble" width=100 height=40
          if shown
            box testId="side" width=40 height=40
              box testId="side-absolute" position="absolute" right=0 bottom=0 width=5 height=5
        box testId="trailing" width=70 height=20
          box testId="inner" width=60 height=10
          box testId="trailing-absolute" position="absolute" right=0 bottom=0 width=5 height=5
"#;
    let mut r = Runner::boot(
        contract::compile(source).unwrap(),
        NoData,
        Kernel::with_monospace(),
        Default::default(),
        "/",
    )
    .unwrap();
    let root = r.roots()[0];
    r.kernel_mut()
        .compute_layout(root, crate::exact_runner::Offer::definite(300., 400.))
        .unwrap();
    let k = r.kernel();
    let node = |id: &str| k.node_by_key(k.find_by_test_id(id)[0]).unwrap();
    for id in ["side", "trailing", "source-content"] {
        assert_eq!(node(id).style.position_type, Relative, "{id}");
    }
    for id in ["unrelated", "branch", "inner"] {
        assert_eq!(node(id).style.position_type, Static, "{id}");
    }
    for (parent, child) in [("side", "side-absolute"), ("trailing", "trailing-absolute")] {
        let (p, c) = (node(parent).frame, node(child).frame);
        assert_eq!(
            (c.x, c.y),
            (p.x + p.width - 5., p.y + p.height - 5.),
            "{child}"
        );
    }
    let refused = source.replace("testId=\"side\"", "testId=\"side\" position=\"static\"");
    assert_eq!(
        contract::compile(&refused).unwrap_err().id,
        "lower-attr-value"
    );
}

#[test]
fn repeated_context_branches_contain_descendants_in_every_instance() {
    struct Items;
    impl DataSource for Items {
        fn query(&mut self, _: &str, _: &[Value]) -> Result<Value, DataError> {
            Ok(Value::list(vec![Value::str("a"), Value::str("b")]))
        }
    }
    for virtualized in ["", "virtualized=true"] {
        let source = format!(
            r#"component App
  resource rows = rows() as shape string[]
  view
    column
      box id="bubble" height=10
      box position="absolute" width=200 height=200
        list height=100 {virtualized}
          for x in rows key=x
            box testId=`row-${{x}}` width=100 height=30
              box contextTarget="bubble" width=20 height=10
              box testId=`absolute-${{x}}` position="absolute" right=0 bottom=0 width=5 height=5
"#
        );
        let mut r = Runner::boot(
            contract::compile(&source).unwrap(),
            Items,
            Kernel::with_monospace(),
            Default::default(),
            "/",
        )
        .unwrap();
        let root = r.roots()[0];
        r.kernel_mut()
            .compute_layout(root, crate::exact_runner::Offer::definite(300., 400.))
            .unwrap();
        let k = r.kernel();
        for id in ["a", "b"] {
            let p = k
                .node_by_key(k.find_by_test_id(&format!("row-{id}"))[0])
                .unwrap();
            let c = k
                .node_by_key(k.find_by_test_id(&format!("absolute-{id}"))[0])
                .unwrap();
            assert_eq!(
                (c.frame.x, c.frame.y),
                (p.frame.x + 95., p.frame.y + 25.),
                "{virtualized}: {id}"
            );
            assert_eq!(
                p.style.position_type,
                exact_kernel_style::PositionType::Relative
            );
        }
    }
}

fn check_context_root(source: &str) {
    let mut r = Runner::boot(
        contract::compile(source).unwrap(),
        NoData,
        Kernel::with_monospace(),
        Default::default(),
        "/",
    )
    .unwrap();
    let root = r.roots()[0];
    r.kernel_mut()
        .compute_layout(root, crate::exact_runner::Offer::definite(300., 400.))
        .unwrap();
    let k = r.kernel();
    let node = |id: &str| k.node_by_key(k.find_by_test_id(id)[0]).unwrap();
    let (p, c) = (node("recipient").frame, node("absolute").frame);
    assert_eq!((c.x, c.y), (p.x + p.width - 5., p.y + p.height - 5.));
    assert_eq!(
        node("recipient").style.position_type,
        exact_kernel_style::PositionType::Relative
    );
}

#[test]
fn context_panel_can_be_the_authored_absolute_root() {
    check_context_root(
        r#"component App
  view
    box position="absolute" width=200 height=200
      row gap=10
        box id="bubble" contextTarget="bubble" width=100 height=40
        box testId="recipient" width=40 height=40
          box testId="absolute" position="absolute" right=0 bottom=0 width=5 height=5
"#,
    );
}

#[test]
fn context_source_can_scroll_in_the_authored_root() {
    check_context_root(
        r#"component App
  view
    scroll width=200 height=200
      box testId="recipient" width=70 height=40
        box id="bubble" height=30
        box testId="absolute" position="absolute" right=0 bottom=0 width=5 height=5
      box position="absolute" left=0 top=70 width=100 height=80
        box contextTarget="bubble" width=50 height=30
"#,
    );
}
