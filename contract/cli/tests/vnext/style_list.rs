//! `class=Base, style=[on ? Arm : none]`: which values of `Base` hold where the style is off
//! (LLP 1223.001 D2).

use super::{boot, view_id, EmptySource};
use contract_syntax::{Attr, Expr};

/// The properties a class keeps, with a value for the class and one for the conditional style.
const KEPT: [(&str, &str, &str); 10] = [
    ("background-color", "\"#0000ff\"", "\"#ff0000\""),
    ("box-sizing", "\"border-box\"", "\"content-box\""),
    ("color", "\"#0000ff\"", "\"#ff0000\""),
    ("height", "40", "30"),
    ("max-height", "40", "30"),
    ("max-width", "40", "30"),
    ("min-height", "40", "30"),
    ("min-width", "40", "30"),
    ("opacity", "0.5", "0.2"),
    ("width", "40", "30"),
];

fn page(styles: &str, view: &str, on: bool) -> String {
    let view = view.replace('\n', "\n    ");
    format!("{styles}component App:\n  state on = {on}\n  state more = true\n  view:\n    {view}\n")
}

/// The computed style of node `n`, without the record of who wrote each row.
fn style(source: &str) -> String {
    let (_, r) = boot(source, EmptySource);
    let style = format!("{:?}", r.kernel().node(view_id(&r, "n")).unwrap().style);
    style.split_once(", relative: ").unwrap().1.to_owned()
}

#[test]
fn a_class_keeps_its_value_where_a_conditional_style_omits_it() {
    for (name, class, arm) in KEPT {
        let styles = format!(
            "style Base:\n  {name}={class} z-index=1\nstyle Arm:\n  {name}={arm}\nstyle Other:\n  order=2\n"
        );
        let node = |attrs: &str, on| {
            style(&page(
                &styles,
                &format!("column(class=Base, {attrs}testId=\"n\")"),
                on,
            ))
        };
        for (list, with, without) in [
            ("on ? Arm : none", "none, Arm", "none"),
            ("!on ? none : Arm", "none, Arm", "none"),
            ("on ? Arm : Other", "none, Arm", "none, Other"),
            ("on ? (more ? Arm : none) : none", "none, Arm", "none"),
            ("Other, on ? Arm : none", "Other, Arm", "none, Other"),
            (
                "on ? Arm : none, more ? Other : Arm",
                "Arm, Other",
                "none, Other",
            ),
        ] {
            for (on, plain) in [(true, with), (false, without)] {
                assert_eq!(
                    node(&format!("style=[{list}], "), on),
                    node(&format!("style=[{plain}], "), on),
                    "{name} in [{list}] with on={on}"
                );
            }
        }
        let own = node(&format!("style=[on ? Arm : none], {name}={arm}, "), false);
        assert_eq!(
            own,
            node(&format!("{name}={arm}, "), false),
            "{name} of its own"
        );
    }
}

/// An element takes the class's value in a condition wherever it takes the class and the style.
#[test]
fn a_kept_value_is_no_reason_to_refuse_an_element() {
    const ELEMENTS: [&str; 16] = [
        "column(ATTRS)",
        "view(ATTRS)",
        "scroll(ATTRS)",
        "text(\"a\", ATTRS)",
        "h2(\"a\", ATTRS)",
        "text:\n  text(\"a\", href=\"/a\", ATTRS)",
        "text:\n  image(\"a.png\", alt=\"a\", width=9, height=9, ATTRS)",
        "image(\"a.png\", alt=\"a\", ATTRS)",
        "button(\"a\", ATTRS)",
        "button(appearance=\"auto\", ATTRS):\n  text(\"a\")",
        "input(aria-label=\"a\", ATTRS)",
        "box(glassGroup=4, ATTRS)",
        "svg(ATTRS):\n  path(d=\"M0 0L1 1\")",
        "svg(width=9, height=9):\n  path(d=\"M0 0L1 1\", ATTRS)",
        "list(listStyle=\"inset-grouped\", ATTRS):\n  section:\n    button(\"a\")",
        "list(listStyle=\"inset-grouped\"):\n  section:\n    button(\"a\", ATTRS)",
    ];
    type Compile = fn(&str) -> Result<exact_plan::Plan, contract::CompileError>;
    let hosts: [(&str, Compile); 2] = [
        ("pixels", contract::compile),
        ("terminal", contract::compile_terminal),
    ];
    let mut checked = 0;
    for (host, compile) in hosts {
        for (name, class, arm) in KEPT {
            // Values that some elements or hosts take in fewer places than a literal one.
            for class in [
                class,
                "0",
                "\"light-dark(#000000, #ffffff)\"",
                "\"transparent\"",
            ] {
                for state in ["", "  :disabled:\n    opacity=0.1\n"] {
                    let styles = format!(
                        "style Base:\n  {name}={class}\nstyle Arm:\n  {name}={arm}\n{state}"
                    );
                    for element in ELEMENTS {
                        let compiles = |attrs: &str| {
                            compile(&page(&styles, &element.replace("ATTRS", attrs), false))
                        };
                        let alone = "style=[on ? Arm : none]";
                        if compiles("class=Base").is_err() || compiles(alone).is_err() {
                            continue;
                        }
                        checked += 1;
                        if let Err(e) = compiles(&format!("class=Base, {alone}")) {
                            panic!(
                                "{host}: {name}={class} on {element}: {} {}",
                                e.id, e.message
                            );
                        }
                    }
                }
            }
        }
    }
    assert!(checked > 300, "{checked}");
}

/// Everywhere else the style's own condition decides alone, as if written on the element.
#[test]
fn a_conditional_style_clears_every_other_value_of_a_class() {
    let column = "column(ATTRS)";
    let mut kept = Vec::new();
    for (shape, class, name, arm, element) in [
        (
            "a choice of classes",
            "(on ? Base : Other)",
            "opacity=0.5",
            "0.2",
            column,
        ),
        (
            "a class with a state",
            "Stated",
            "opacity=0.5",
            "0.2",
            column,
        ),
        (
            "a class with a shorthand",
            "Spaced",
            "opacity=0.5",
            "0.2",
            column,
        ),
        (
            "a value that `@media` changes",
            "Base",
            "opacity=0.5\n  @media (min-width: 600px):\n    opacity=0.8",
            "0.2",
            column,
        ),
        ("a size with a unit", "Base", "width=\"50%\"", "30", column),
        (
            "a longhand that a shorthand writes",
            "Base",
            "padding-top=4",
            "3",
            column,
        ),
        (
            "a shorthand",
            "Base",
            "outline=\"6px solid #ff0000\"",
            "\"none\"",
            column,
        ),
        (
            "the weight of a heading",
            "Base",
            "font-weight=700",
            "300",
            "text(\"a\", ATTRS, role=\"heading\", aria-level=(on ? 1 : 3))",
        ),
        (
            "the overflow of a glass group",
            "Base",
            "overflow=\"scroll\"",
            "\"hidden\"",
            "box(ATTRS, glassGroup=4, height=40)",
        ),
        (
            "a module tag",
            "Base",
            "width=320",
            "200",
            "ghostty-terminal(ATTRS, mode=\"x\")",
        ),
    ] {
        let property = name.split('=').next().unwrap();
        let styles = format!(
            "style Base:\n  {name}\nstyle Other:\n  {name}\nstyle Stated:\n  {name}\n  :disabled:\n    color=\"#cccccc\"\nstyle Spaced:\n  {name} padding=4\nstyle Arm:\n  {property}={arm}\n"
        );
        let plan = |attrs: &str| {
            let source = page(&styles, &element.replace("ATTRS", attrs), false);
            contract::compile(&source).map(|plan| plan.encode())
        };
        let own = plan(&format!("{property}=(on ? {arm} : none), class={class}"));
        let own = own.unwrap_or_else(|e| panic!("{shape}: {} {}", e.id, e.message));
        let conditional = plan(&format!("class={class}, style=[on ? Arm : none]"));
        if conditional.ok() != Some(own) {
            kept.push(shape);
        }
    }
    assert!(kept.is_empty(), "{kept:?}");
}

#[test]
fn every_attribute_that_writes_several_rows_is_a_shorthand() {
    for (name, ..) in contract_lower::style_names::STYLE_NAMES {
        let rows = contract_lower::tags::rows(&Attr {
            name: (*name).into(),
            value: Expr::Str("x".into(), Default::default()),
            span: Default::default(),
            written: true,
        });
        assert!(
            rows.len() < 2 || contract_syntax::STYLE_SHORTHANDS.contains(name),
            "{name}"
        );
        assert!(!contract_syntax::STYLE_PROPS.contains(name), "{name}");
    }
}

#[test]
fn optional_properties_restore_the_class_shorthand_and_default() {
    use exact_kernel_style::Dimension::{Auto, Points};

    let source = r#"
style Card:
  width=120

component App:
  state open = false
  state w: number? = none
  action toggle:
    w = open ? none : some(64)
    open = !open
  view:
    column width=240:
      column class=Card testId="card" width=w padding=10 padding-left=w position="relative" top=(open ? some("3px") : none):
        text "Size"
      column testId="plain" width=w height=8
      button "Toggle" press=toggle testId="toggle"
"#;
    let (_, mut runner) = boot(source, EmptySource);
    for (step, width) in [120., 64., 120.].into_iter().enumerate() {
        if step != 0 {
            runner
                .dispatch(view_id(&runner, "toggle"), super::Event::Press)
                .unwrap();
        }
        let style = |id| {
            runner
                .kernel()
                .node(view_id(&runner, id))
                .unwrap()
                .style
                .clone()
        };
        let card = style("card");
        assert_eq!(card.width, Points(width));
        assert_eq!(card.padding_left, Points(if step == 1 { 64. } else { 10. }));
        assert_eq!(card.top, if step == 1 { Points(3.) } else { Auto });
        assert_eq!(
            style("plain").width,
            if step == 1 { Points(64.) } else { Auto }
        );
    }
}

#[test]
fn optional_properties_check_the_payload_even_in_an_inactive_arm() {
    for (value, id) in [
        ("width=some(true)", "lower-attr-type"),
        ("top=(on ? some(\"oops\") : none)", "lower-attr-value"),
        ("opacity=some(\"0.5\")", "lower-attr-value"),
        ("box-shadow=(true ? some(4) : none)", "lower-attr-type"),
        ("box-shadow=n", "lower-attr-type"),
        ("padding=some(s + \" \" + s)", "lower-css-shorthand"),
        (
            "class=Side padding=some(s + \" \" + s)",
            "lower-css-shorthand",
        ),
    ] {
        let styles = "style Side:\n  padding-left=10\n";
        let source = page(styles, &format!("column {value}"), false).replace(
            "  view:",
            "  state n: number? = none\n  state s: string = \"4px\"\n  view:",
        );
        assert_eq!(contract::compile(&source).unwrap_err().id, id, "{value}");
    }
}

#[test]
fn an_absent_property_keeps_the_last_style_and_each_box_side() {
    let source = r#"
style Base:
  width=120 padding-left=10
style Wide:
  width=170
component App:
  state n: number? = none
  view:
    column:
      column style=[Base, Wide] width=n testId="list"
      column class=Base padding=n testId="short"
      column padding=(n ?? 12) padding-left=n testId="long"
"#;
    let (_, runner) = boot(source, EmptySource);
    let node = |id| runner.kernel().node(view_id(&runner, id)).unwrap();
    let points = exact_kernel_style::Dimension::Points;
    assert_eq!(node("list").style.width, points(170.));
    assert_eq!(node("short").style.padding_left, points(10.));
    assert_eq!(node("long").style.padding_left, points(12.));
}

#[test]
fn an_absent_shorthand_keeps_each_side_and_zero_is_a_value() {
    use exact_kernel_style::Dimension::Points;

    let source = r#"
style Base:
  width=120 padding=20 padding-left=10
component App:
  state n: number? = none
  view:
    column:
      column class=Base padding=n testId="absent"
      column class=Base width=some(0) padding=some(0) testId="zero"
"#;
    let (_, runner) = boot(source, EmptySource);
    let read = |id| {
        let style = &runner.kernel().node(view_id(&runner, id)).unwrap().style;
        [
            style.width.clone(),
            style.padding_top.clone(),
            style.padding_right.clone(),
            style.padding_bottom.clone(),
            style.padding_left.clone(),
        ]
    };
    assert_eq!(read("absent"), [120., 20., 20., 20., 10.].map(Points));
    assert_eq!(read("zero"), [0.; 5].map(Points));
}

/// A value that cannot be absent replaces the list's row, which leaves no trace in the plan.
#[test]
fn a_present_value_drops_the_row_of_a_conditional_style() {
    for (name, arm, value) in [
        (
            "backgroundMaterial",
            "\"regular\"",
            "(on ? \"thick\" : \"thin\")",
        ),
        ("glassGroup", "8", "(on ? 4 : 12)"),
        (
            "buttonStyle",
            "\"bordered\"",
            "(on ? \"plain\" : \"glass\")",
        ),
        ("width", "170", "n"),
        ("width", "170", "size(n)"),
        ("width", "tint(\"50%\")", "size(n)"),
        ("background-color", "tint(\"#ff0000\")", "colour"),
    ] {
        let tag = if name == "buttonStyle" {
            "button \"b\""
        } else {
            "box"
        };
        let (params, arm, used) = match arm.strip_prefix("tint(") {
            Some(arg) => ("(v: string)", "v", format!("Arm({arg}")),
            None => ("", arm, "Arm".into()),
        };
        let plan = |attrs: &str| {
            let source = format!(
                r##"
fn size(n: number) -> number = n + 1
style Base:
  height=40
style Arm{params}:
  {name}={arm}
component App:
  state on = false
  state n: number = 90
  state colour: string = "#0000ff"
  action flip:
    on = !on
    n = 100
    colour = "#00ff00"
  view:
    column:
      {tag} {attrs} {name}={value}
      button "Flip" press=flip
"##
            );
            contract::compile(&source)
                .unwrap_or_else(|e| panic!("{name}={value}: {} {}", e.id, e.message))
                .encode()
        };
        let list = plan(&format!("style=[Base, on ? {used} : none]"));
        assert!(list == plan("class=Base"), "{name}={value}");
    }
}

/// Two reads of a computed prop share one evaluation, which wraps the whole value.
#[test]
fn a_shared_prop_overrides_a_conditional_style_only_when_present() {
    let source = |own: &str, list: &str| {
        format!(
            r#"
style Base:
  width=120
style Wide:
  width=170
component App:
  state w: number? = none
  state x = 0
  state cond = true
  action toggle:
    w = w == none ? some(63) : none
    x = 63
  view:
    column:
      Panel(w=(w == none ? none : some((w ?? 0) + 1)), x=(x + 1), cond=cond)
      button "Toggle" press=toggle testId="toggle"
component Panel:
  props:
    w: number?
    x: number
    cond: bool
  view:
    column {list} width={own} testId="panel"
"#
        )
    };
    let list = "style=[Base, cond ? Wide : none]";
    let widths = |own| {
        let (_, mut runner) = boot(&source(own, list), EmptySource);
        [0, 1, 2].map(|step| {
            if step != 0 {
                let toggle = view_id(&runner, "toggle");
                runner.dispatch(toggle, super::Event::Press).unwrap();
            }
            let panel = view_id(&runner, "panel");
            runner.kernel().node(panel).unwrap().style.width.clone()
        })
    };
    let points = |all: [f32; 3]| all.map(exact_kernel_style::Dimension::Points);
    assert_eq!(
        widths("((w ?? 0) > 0 ? w : none)"),
        points([170., 64., 170.])
    );
    assert_eq!(widths("(x > 1 ? x : 10)"), points([10., 64., 64.]));
    let plan = |list| {
        let source = source("(x > 1 ? x : 10)", list);
        contract::compile(&source).unwrap().encode()
    };
    assert!(plan(list) == plan("class=Base"));
}

/// An optional family compiles as the `match` an author can write.
#[test]
fn an_absent_family_takes_the_class_family() {
    let plan = |attrs: &str| {
        let source = format!(
            "style Mono:\n  font-family=\"Menlo\"\ncomponent App:\n  state family: string? = none\n  view:\n    column {attrs}\n"
        );
        contract::compile(&source).unwrap().encode()
    };
    let written = "font-family=(match family { case some(f) => f, case none => \"Menlo\" })";
    assert!(plan("class=Mono font-family=family") == plan(&format!("class=Mono {written}")));
}
