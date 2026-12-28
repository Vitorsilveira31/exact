//! Which computed lengths a product refuses because it links no reader for them.
use exact_core_plan::AdmissionSite;

fn compile(value: &str, field: &str, state: &str, store: &str) -> exact_plan::Plan {
    contract::compile(&format!(
        r#"fn size(a: number, b: number) -> string = `clamp(${{a}}px, 3vw, ${{b}}px)`
component App:
  state n = 0
  state tag = "a"
{state}  action more:
{store}    n = n + 1
    tag = "calc("
  view:
    column {field}={value}:
      button "More" press=more
"#
    ))
    .unwrap()
}

/// The refusals of each host. A generated product must agree with them.
fn refusals(plan: &exact_plan::Plan) -> Vec<String> {
    let mut gaps = exact_core_link::ProductGaps::default();
    let host = exact_core_plan::AdmissionHost::UIKit;
    let ios = exact_core_link::emit_apple_with_sites(
        plan,
        false,
        false,
        host,
        Some(true),
        exact_core_link::Reach::Plan,
        &mut gaps,
    );
    assert!(gaps.other.is_empty());
    assert!(gaps.paint.is_empty());
    let sites: Vec<_> = gaps
        .calculations
        .iter()
        .flat_map(|issue| issue.sites.iter().copied())
        .collect();
    let (mac, _) = exact_core_link::appkit_presenter_refusals(plan, false);
    let android: Vec<_> = exact_core_link::android_presenter_refusals(plan).collect();
    for (reported, emitted) in [
        (
            &mac,
            exact_core_link::emit_appkit(plan, false, false, true, true),
        ),
        (&android, exact_core_link::emit_android(plan)),
    ] {
        assert_eq!(reported.is_empty(), emitted.is_ok(), "{emitted:?}");
        assert!(reported
            .iter()
            .filter_map(|refusal| refusal.sites.first())
            .eq(&sites));
    }
    assert_eq!(ios.is_ok(), sites.is_empty());
    // An Origin product reads whole calculations with the full style parser.
    assert!(exact_core_link::appkit_presenter_refusals(plan, true)
        .0
        .is_empty());
    exact_core_link::admit_ios(plan, false).unwrap();
    assert!(sites.iter().all(|site| matches!(
        site,
        AdmissionSite::NodeBinding(..) | AdmissionSite::Action(_)
    )));
    mac.into_iter().map(|refusal| refusal.message).collect()
}

#[test]
fn a_calculation_without_a_reader_is_refused_at_its_property() {
    let live = "`calc(10vw + ${n}px)`";
    for (field, names) in [
        ("padding-top", ""),
        ("max-height", ""),
        ("margin", ""),
        ("margin-top", ""),
        ("flex-basis", ""),
        // A gap can fold to points but cannot interpolate a live number.
        ("gap", "column-gap, row-gap"),
        ("line-height", "line-height"),
    ] {
        for value in [live.into(), format!("(n == 0 ? \"24px\" : {live})")] {
            let plan = compile(&value, field, "", "");
            if names.is_empty() {
                assert!(refusals(&plan).is_empty(), "{field}={value}");
                assert!(exact_core_link::emit(&plan)
                    .unwrap()
                    .contains("Op::InputPx"));
                continue;
            }
            let [message] = &refusals(&plan)[..] else {
                panic!("{field}={value}")
            };
            assert!(message.ends_with(&format!("for {names}.")), "{message}");
        }
        let repaired = compile("(n == 0 ? \"24px\" : `${n}px`)", field, "", "");
        assert!(refusals(&repaired).is_empty(), "{field}");
    }
    // Two properties that share their code are both linked and both located on refusal.
    let plan = compile(
        &format!("{live} padding-bottom={live}"),
        "padding-top",
        "",
        "",
    );
    assert!(refusals(&plan).is_empty());
    let bad = live.replace("px)", "em)");
    let plan = compile(
        &format!("{bad} padding-bottom={bad}"),
        "padding-top",
        "",
        "",
    );
    let (mac, _) = exact_core_link::appkit_presenter_refusals(&plan, false);
    assert_eq!(
        mac.iter().map(|refusal| refusal.sites.len()).sum::<usize>(),
        2
    );
    for (value, refused) in [
        ("`calc(10vw + ${sum([n, 8])}px)`", 0),
        ("`${n == 0 ? \"min(\" : \"max(\"}${n}px, 10vw)`", 0),
        ("`${n == 0 ? \"min(\" : \"max(\"}${n}em, 10vw)`", 1),
        // The condition chooses the number and never keeps the calculation out.
        ("(n == 0 ? \"24px\" : late)", 1),
        ("`CALC(10vw + ${n}px)`", 0),
        ("(n == 0 ? \"calc(10vw + 8px)\" : `calc(10vw + ${n}px)`)", 0),
    ] {
        assert_eq!(
            refusals(&compile(
                value,
                "padding-top",
                "  derive late = `calc(10vw + ${n == 1 ? 8 : n}em)`\n",
                ""
            ))
            .len(),
            refused,
            "{value}"
        );
    }
    for value in [
        "`calc(10vw + ${n}em)`",
        "`calc(${n}px * ${n}px)`",
        "`calc(2 * ${n}px + ${n}px)`",
        "`calc(${n}px + ${n}rem)`",
        "`max(${n}px, ${n}px + 1px)`",
        "`calc(${n}px + ${n}px + ${n}px)`",
        "`calc(1${n}px + 1vw)`",
        "`calc(env(viewport-segment-width 1 0, 17px) + ${n}px)`",
    ] {
        let plan = compile(value, "height", "", "");
        assert_eq!(refusals(&plan).len(), 1, "{value}");
    }
}

/// A live number is the amount of any unit, or a factor.
#[test]
fn a_live_number_is_linked_in_each_unit() {
    for (value, op) in [
        ("`calc(${n}% - 8px)`", "PercentF64"),
        ("`calc(10vw + ${n}rem)`", "Rem"),
        ("`${n}vw`", "ViewportF64"),
        ("`calc(${n}cqw + 1px)`", "Container"),
        ("`calc(100% / ${n})`", "Number"),
        ("`calc(${n} * 8px)`", "Number"),
    ] {
        let plan = compile(value, "height", "", "");
        assert_eq!(refusals(&plan), [""; 0], "{value}");
        let links = exact_core_link::emit(&plan).unwrap();
        assert!(links.contains(&format!("Op::{op}(")), "{value}");
        assert!(links.contains("Op::Input("), "{value}");
    }
    for (value, refused) in [
        ("`${n}vw`", 0),
        ("`calc(${n}cqw + 1px)`", 0),
        ("`calc(${n}lh + 1px)`", 1),
    ] {
        let plan = compile(value, "font-size", "", "");
        assert_eq!(refusals(&plan).len(), refused, "{value}");
    }
    // Both calculations begin alike.
    let value = "(n == 0 ? `calc(10vw + ${n}px)` : `calc(10vw + ${n}rem)`)";
    let links = exact_core_link::emit(&compile(value, "width", "", "")).unwrap();
    assert!(links.contains("Op::InputPx") && links.contains("Op::Input("));
}

/// The condition contains a call, so the values are not a closed choice.
#[test]
fn a_size_the_source_writes_is_linked_whatever_chooses_it() {
    let (small, large) = ("min(1rem, 17px)", "clamp(8px, 10vw, 34px)");
    let choice = format!("tag.length > 8 ? \"{small}\" : \"{large}\"");
    let arms = format!("  derive small = \"{small}\"\n  derive large = \"{large}\"\n");
    for (value, state, store) in [
        (format!("({choice})"), String::new(), String::new()),
        (
            "size".into(),
            format!("  derive size = {choice}\n"),
            "".into(),
        ),
        ("(tag.length > 8 ? small : large)".into(), arms, "".into()),
        (
            "size".into(),
            format!("  state size = \"{large}\"\n"),
            format!("    size = tag.length > 8 ? \"{small}\" : \"24px\"\n"),
        ),
    ] {
        for field in [
            "font-size",
            "line-height",
            "width",
            "height",
            "max-height",
            "margin-top",
            "padding-top",
            "flex-basis",
        ] {
            let plan = compile(&value, field, &state, &store);
            assert_eq!(refusals(&plan), [""; 0], "{field}={value}");
            for links in [
                exact_core_link::emit(&plan),
                exact_core_link::emit_android(&plan),
                exact_core_link::emit_uikit(&plan, false, false, true, false),
                exact_core_link::emit_appkit(&plan, false, false, true, true),
            ] {
                let links = links.unwrap();
                for size in [small, large] {
                    assert!(links.contains(size), "{field}={value} {size}");
                }
            }
        }
    }
}

/// A chosen theme length has the value of a literal declaration.
#[test]
fn a_theme_length_behind_a_call_is_linked_in_the_column_of_the_session() {
    let value = "(tag.length > 8 ? \"space.lg\" : \"4px\")";
    let state = "  state kept = \"4px\"\n";
    for (field, value) in [("padding-top", value), ("gap", value), ("width", "kept")] {
        let plan = compile(value, field, state, "    kept = \"space.lg\"\n");
        assert_eq!(refusals(&plan), [""; 0], "{field}");
        for (links, length) in [
            (
                exact_core_link::emit_uikit(&plan, false, false, true, false),
                20,
            ),
            (
                exact_core_link::emit_appkit(&plan, false, false, true, true),
                24,
            ),
        ] {
            let arm = format!("Some(\"space.lg\") => Some(Set(Length({})))", length * 64);
            assert!(links.unwrap().contains(&arm), "{field}");
        }
    }
    // An open line height reads the words of literal declarations.
    for (other, refused) in [("20px", 1), ("space.sm", 0)] {
        let value = format!(
            "(tag.length > 8 ? \" space.sm \" : \"20px\"):\n      column line-height=\"{other}\""
        );
        let plan = compile(&value, "line-height", "", "");
        let (mac, _) = exact_core_link::appkit_presenter_refusals(&plan, false);
        assert_eq!(mac.len(), refused, "{other}");
    }
}

#[test]
fn a_calculation_is_followed_through_the_derive_a_length_returns() {
    let live = "`calc(10vw + ${n}px)`";
    let derive = format!("  derive pad = {live}\n");
    for value in ["pad", "(n == 0 ? \"24px\" : pad)"] {
        let plan = compile(value, "padding-top", &derive, "");
        assert!(refusals(&plan).is_empty(), "{value}");
        assert!(exact_core_link::emit(&plan)
            .unwrap()
            .contains("Op::InputPx"));
    }
}

#[test]
fn text_that_a_length_does_not_return_is_not_refused() {
    let state = "  state size = \"Auto (default)\"\n";
    let store = "    size = \"12px\"\n";
    for value in [
        "(tag == \"calc(\" ? \"17px\" : `${n}px`)",
        "(`min(${n}px, 1rem)` == tag ? \"17px\" : `${n}px`)",
        "`${tag.includes(\"calc(\") ? n : 16}px`",
        "`${(\"calc(\" + tag).length}px`",
        "(size == \"Auto (default)\" ? \"8px\" : size)",
        "(tag == \"a(b\" ? `${n}px` : \"0px\")",
    ] {
        let plan = compile(value, "padding-top", state, store);
        assert_eq!(refusals(&plan), [""; 0], "{value}");
    }
}

#[test]
fn a_calculation_with_a_reader_stays_linked() {
    for (field, value) in [
        ("height", "`calc(10vw + ${n}px)`"),
        // The reader of the second arm also takes the first.
        (
            "height",
            "(n == 0 ? \"calc(10vw + 8px)\" : `calc(10vw + ${n}px)`)",
        ),
        (
            "height",
            "(n == 0 ? `calc(10vw + ${n}px)` : `calc(20vw - ${n}px)`)",
        ),
        (
            "height",
            "(n == 0 ? \"var(--exact-safe-area-inset-top)\" : `${n}px`)",
        ),
        ("padding-top", "(n == 0 ? \"max(10vw, 24px)\" : `${n}px`)"),
        ("padding-top", "(n == 0 ? \"24px\" : \"calc(10vw + 2px)\")"),
        ("font-size", "`min(2rem, clamp(20px, 6vw, ${n}px))`"),
    ] {
        let plan = compile(value, field, "", "");
        assert_eq!(refusals(&plan), [""; 0], "{field}={value}");
    }
}

/// A length can wait until the state holds a size, so its other texts are no lengths.
#[test]
fn a_text_that_a_guarded_derive_chooses_is_not_refused() {
    for text in ["space.sm", UNHELD, "min(1rem, 17px)", "(none)"] {
        for (value, live) in [
            (
                &format!("(size == \"{text}\" ? \"8px\" : size)")[..],
                "`${n}px`",
            ),
            ("(size.length > 5 ? \"8px\" : size)", "`${n}px`"),
            ("(n == 0 ? \"8px\" : size)", "`${n}px`"),
            ("(wide ? \"8px\" : size)", "`${n}px`"),
            ("(size.length > 5 ? \"8px\" : `${size}px`)", "`${n}`"),
        ] {
            let derive = format!(
                "  derive size = n == 0 ? \"{text}\" : {live}\n  derive wide = size == \"{text}\"\n"
            );
            let plan = compile(value, "padding-top", &derive, "");
            assert_eq!(refusals(&plan), [""; 0], "{value}");
        }
    }
}

#[test]
fn a_text_kept_in_state_is_not_refused() {
    let unheld = "calc(env(viewport-segment-width 1 0, 17px) + 1px)";
    for text in ["space.sm", unheld, "min(1rem, 17px)", "(none)"] {
        for (value, mounted) in [
            (
                &format!("(size == \"{text}\" ? \"8px\" : size)")[..],
                "true",
            ),
            ("(wide ? \"8px\" : size)", "true"),
            ("(auto ? \"8px\" : size)", "true"),
            ("(size.includes(\"(\") ? \"8px\" : size)", "true"),
            ("(wide ? \"8px\" : `${size}px`)", "true"),
            ("size", "!wide"),
        ] {
            let plan = contract::compile(&format!(
                r#"component App:
  state size = "{text}"
  state auto = true
  state n = 8
  derive wide = size == "{text}"
  derive held = auto ? "{text}" : "7px"
  action more:
    size = size == "9px" ? held : "9px"
    auto = false
  action live:
    size = `calc(10vw + ${{n}}px)`
    n = n + 1
  view:
    column:
      if {mounted}:
        column padding-top={value}:
          text "Row"
      button "More" press=more
      button "Live" press=live
"#
            ))
            .unwrap();
            assert_eq!(refusals(&plan), [""; 0], "{value}");
            exact_core_link::emit_uikit(&plan, false, false, true, false).unwrap();
        }
    }
}

/// Each text that the pieces of a length can form has a reader of its own.
#[test]
fn a_length_joined_from_pieces_links_every_text_it_can_have() {
    let state = r#"  state big = false
  state name = "min"
  state held = "8px"
  derive gutter = "max(0px, calc((100% - 480px) / 2))"
  derive edge = big ? "0px" : gutter
  derive live = `max(${n}px, 1vw)`
  derive head = "calc(20vw - "
  derive tail = `${n}px)`
"#;
    let store = "    name = \"max\"\n    held = `calc(1vw + ${n}px)`\n";
    for (value, texts) in [
        (
            "`calc(max(0px, env(safe-area-inset-right) - ${edge}) + 16px)`",
            &["calc(max(0px, env(safe-area-inset-right) - 0px) + 16px)",
              "calc(max(0px, env(safe-area-inset-right) - max(0px, calc((100% - 480px) / 2))) + 16px)"][..],
        ),
        (
            "`calc(${big ? \"1rem\" : \"4vw\"} - 4px)`",
            &["calc(1rem - 4px)", "calc(4vw - 4px)"],
        ),
        (
            "`calc(${big ? \"1rem\" : `${n}px`} - 4vw)`",
            &["calc(1rem - 4vw)", "\"calc(\", \"px - 4vw)\""],
        ),
        ("`min(${live}, 50%)`", &["\"min(max(\", \"px, 1vw), 50%)\""]),
        ("`${head}${tail}`", &["\"calc(20vw - \", \"px)\""]),
        (
            "`${name}(${n}px, 10vw)`",
            &["\"min(\", \"px, 10vw)\"", "\"max(\", \"px, 10vw)\""],
        ),
        (
            "`min(${held}, 50%)`",
            &["min(8px, 50%)", "\"min(calc(1vw + \", \"px), 50%)\""],
        ),
        ("`calc(10vw + -${n}px)`", &["\"calc(10vw + \", \"px)\""]),
        // The source writes the upper bound, which leaves one live number.
        ("size(n, 20)", &["\"clamp(\", \"px, 3vw, 20px)\""]),
    ] {
        for field in ["height", "margin-top"] {
            let plan = compile(value, field, state, store);
            assert_eq!(refusals(&plan), [""; 0], "{field}={value}");
            let links = exact_core_link::emit(&plan).unwrap();
            for text in texts {
                assert!(links.contains(text), "{field}={value}: {text}");
            }
        }
    }
    // A recursive write has no last text.
    let store = "    held = `calc(${held} + 1px)`\n";
    let plan = compile("`min(${held}, 50%)`", "height", state, store);
    assert_eq!(refusals(&plan).len(), 1);
}

/// A guard excuses only the texts it can keep out, not a piece that stands beside them.
#[test]
fn a_guarded_piece_does_not_hide_a_text_without_a_reader() {
    let state = r#"  state big = false
  state held = "8px"
  derive kept = big ? "1em" : "2px"
"#;
    let store = "    held = \"9px\"\n";
    for (value, refused) in [
        ("`calc(${big ? kept : \"3px\"} + 1vw)`", 0),
        ("`calc(10vw + ${big ? held : `${n}em`})`", 1),
        ("`calc(${big ? held : \"1px\"} + ${n}em)`", 1),
        ("(big ? \"3px\" : `calc(${held} + ${n}em)`)", 1),
        ("`calc(${held} + ${big ? \"1em\" : \"2px\"})`", 1),
        // One of the texts is no length, so the parts have to be readable.
        ("`${big ? \"bad\" : \"calc(\"}${n}px + 1vw)`", 1),
    ] {
        let plan = compile(value, "height", state, store);
        assert_eq!(refusals(&plan).len(), refused, "{value}");
    }
}

/// A component's action prop passes its arguments behind those bound at the use.
#[test]
fn a_length_that_an_action_prop_passes_is_linked() {
    for (unit, refused) in [("vw", 0), ("em", 1)] {
        let source = format!(
            r#"component App:
  state n = 1
  state size = "1px"
  action keep(head: string, end: string):
    size = head + end
  view:
    column:
      Pick(end=`${{n}}px)`, pick=keep("calc(2{unit} - "))
      view height=size
component Pick(end: string, pick: action(string)):
  view:
    button "Pick" press=pick(end)
"#
        );
        let plan = contract::compile(&source).unwrap();
        assert_eq!(refusals(&plan).len(), refused, "{unit}");
        if refused == 0 {
            let links = exact_core_link::emit(&plan).unwrap();
            assert!(links.contains("\"calc(2vw - \", \"px)\""));
        }
    }
}

/// The host passes the reply of a mutation, so the source does not write every text.
#[test]
fn a_length_joined_with_a_reply_is_refused() {
    let reply = r#"component App:
  state size = "1px"
  mutation saved as shape string then landed
  action save:
    send saved = store()
  action landed(end: string):
    size = "calc(2vw - " + end
  view:
    column height=size:
      button "Save" press=save
"#;
    // A press that writes its text does not answer for the reply.
    let both = reply.to_owned() + "      button \"Set\" press=landed(\"4px)\")\n";
    for source in [reply, &both] {
        for (end, refused) in [("+ end", 1), ("+ \"4px)\"", 0)] {
            let plan = contract::compile(&source.replace("+ end", end)).unwrap();
            assert_eq!(refusals(&plan).len(), refused, "{source}");
        }
    }
}

#[test]
fn a_label_for_an_unmounted_length_is_not_refused() {
    for label in [
        "\"Auto (default)\"",
        "\"(none)\"",
        "`(auto ${n}px)`",
        "`(0-${n}px)`",
    ] {
        let source = format!(
            r#"component App:
  state n = 0
  derive size = n == 0 ? {label} : `${{n}}px`
  action more:
    n = n + 1
  view:
    column:
      if n > 0:
        column padding-top=size:
          text "Row"
      button "More" press=more
"#
        );
        let plan = contract::compile(&source).unwrap();
        assert_eq!(refusals(&plan), [""; 0], "{label}");
    }
}

/// The math table of a product holds no fallback for a segment.
const UNHELD: &str = "calc(env(viewport-segment-width 1 0, 17px) + 1px)";

#[test]
fn a_calculation_that_the_math_table_cannot_hold_is_refused_at_its_property() {
    for field in ["padding-top", "height", "margin-left"] {
        for value in [
            format!("\"{UNHELD}\""),
            format!("(n == 0 ? \"8px\" : \"{UNHELD}\")"),
            format!("(tag.length > 8 ? \"{UNHELD}\" : \"8px\")"),
        ] {
            let [message] = &refusals(&compile(&value, field, "", ""))[..] else {
                panic!("{field}={value}")
            };
            assert!(message.ends_with(&format!("for {field}.")), "{message}");
        }
    }
    // The helper returns one text for its constant argument.
    let source = UNHELD.replace("1px", "${n}px");
    let plan = contract::compile(&format!(
        r#"fn pad(n: number) -> string = `{source}`
component App:
  state n = 0
  action more:
    n = n + 1
  view:
    column padding-top=pad(1):
      button "More" press=more
"#
    ));
    assert_eq!(refusals(&plan.unwrap()).len(), 1);
}

#[test]
fn an_app_that_reads_its_platform_can_keep_a_calculation_for_the_web() {
    let unheld = format!("\"{UNHELD}\"");
    let live = "`calc(env(viewport-segment-width 1 0, 17px) + ${n}px)`";
    for (field, ty, test, refused) in [
        ("platform", "string", "page.platform == \"web\"", 0),
        ("frozen", "bool", "page.frozen", 1),
    ] {
        for (property, web, own, refused) in [
            ("padding-top", "`calc(10vw + ${n}px)`", "`${n}px`", 0),
            ("margin-top", "`calc(10vw + ${n}em)`", "`${n}px`", refused),
            ("height", &unheld, "`${n}px`", refused),
            ("height", live, "`${n}px`", refused),
            // A product links every value of a closed choice before it can start.
            ("height", &unheld, "\"8px\"", 1),
        ] {
            let source = format!(
                r#"type Page = {{
  {field}: {ty},
}}
component App:
  state n = 0
  resource page = exactPage() as shape Page
  action more:
    n = n + 1
  view:
    column {property}=({test} ? {web} : {own}):
      button "More" press=more
"#
            );
            let plan = contract::compile(&source).unwrap();
            assert_eq!(refusals(&plan).len(), refused, "{field} {web} {own}");
            if refused == 0 {
                let links = exact_core_link::emit(&plan).unwrap();
                assert!(!links.contains("styles: None"), "{web}");
            }
        }
    }
}

/// A closed choice clears a declaration it cannot parse and reports it at run time.
#[test]
fn a_closed_choice_keeps_its_invalid_alternative() {
    let derive = "  derive pad = n == 0 ? \"24px\" : \"calc(10vw+8px)\"\n";
    let plan = compile("pad", "padding-top", derive, "");
    assert_eq!(refusals(&plan), [""; 0]);
}

#[test]
fn a_numeric_reader_cannot_cover_a_boolean_or_a_second_input() {
    let source = r#"component App:
  state n = 1
  view:
    column:
      view width=`calc(50% - ${n}px)`
      view width=`calc(50% - ${n == 0}px)`
      view width=`min(${n}px, 20px)`
      view width=`min(${n}px, ${n}px)`
      view width=`calc(${n}% - ${n}px)` height=`calc(${n}% - ${n}px)`
"#;
    let messages = refusals(&contract::compile(source).unwrap());
    assert_eq!(messages.len(), 4, "{messages:?}");
    assert_eq!(
        messages
            .iter()
            .filter(|m| m.ends_with("for width."))
            .count(),
        3
    );
    assert!(messages.iter().any(|m| m.ends_with("for height.")));
}

#[test]
fn grouped_class_choices_link_the_fitted_minimum() {
    let plan = contract::compile(
        r#"style Tall:
  height=120
style Plain:
  color="red"
component App:
  state tall = false
  view:
    list listStyle="inset-grouped":
      section:
        row class=(tall ? Tall : Plain):
          text "Trail"
"#,
    )
    .unwrap();
    let (links, _) = exact_core_link::emit_apple_with_sites(
        &plan,
        false,
        false,
        exact_core_plan::AdmissionHost::UIKit,
        Some(true),
        exact_core_link::Reach::Plan,
        &mut Default::default(),
    )
    .unwrap();
    assert!(links.contains("LengthRamp("));
    assert!(links.contains("WITH_LENGTHS") || links.contains("LENGTHS_ONLY"));
}

/// Two pickers. The first returns to a length and the second to a label.
fn pickers(view: &str, length: &str, label: &str) -> exact_plan::Plan {
    contract::compile(&picker_source(view, length, label)).unwrap()
}

fn picker_source(view: &str, length: &str, label: &str) -> String {
    format!(
        r#"routes nav:
  home "/" Home:
    picker "/picker" Picker
    money "/money" Money
component App:
  view:
    main:
      outlet
component Home:
  state edge = "0px"
  state currency = "EUR"
  action choose(value: string):
    edge = value
  action pay(value: string):
    currency = value
  action pick:
    nav = push(nav, path("picker"), result=choose)
  action coin:
    nav = push(nav, path("money"), result=pay)
  view:
    column:
      button "Pick" press=pick
      button "Coin" press=coin
      text currency
{view}component Picker:
  action give(value: string):
    nav = back(nav, result=value)
  view:
    column:
      button "Small" press=give("4px")
      button "Other" press=give({length})
component Money:
  action take:
    nav = back(nav, result={label})
  view:
    button "Take" press=take
"#
    )
}

const JOINED: &str = "      if edge != \"0px\":\n        view width=`calc(10vw + ${edge})`\n";
const DIRECT: &str = "      if edge != \"0px\":\n        view width=edge\n";

#[test]
fn a_picker_result_must_have_a_length_reader_before_the_box_mounts() {
    const UNREAD: &str = "\"calc(1em + 3vw)\"";
    for (view, text) in [(JOINED, "\"4em\""), (DIRECT, UNREAD)] {
        let plan = pickers(view, text, "\"USD\"");
        assert_eq!(refusals(&plan).len(), 1, "{text}");
        let refusal = exact_core_link::android_presenter_refusals(&plan).next();
        let refusal = refusal.unwrap();
        let Some(&AdmissionSite::Action(action)) = refusal.sites.first() else {
            panic!("{}", refusal.message);
        };
        let source = picker_source(view, text, "\"USD\"");
        let path = std::path::Path::new("pickers.contract");
        let (_, map) = contract::compile_path_source_mapped(path, &source).unwrap();
        let (_, span) = map
            .admission_source(&plan, AdmissionSite::Action(action))
            .unwrap();
        let line = source.lines().nth(span.line as usize - 1).unwrap();
        assert_eq!(line, "  action give(value: string):");
        assert!(refusal.message.contains("1em") || refusal.message.contains("4em"));
    }
    for text in ["CALC(1EM + 3vw)", "calc(1ex + 3vw)", "min(2cap, 3vw)"] {
        let plan = pickers(DIRECT, &format!("{text:?}"), "\"USD\"");
        assert_eq!(refusals(&plan).len(), 1, "{text}");
    }
    let plan = pickers(JOINED, "\"calc(1vw + 8px)\"", "\"USD\"");
    assert!(refusals(&plan).is_empty());
    let links = exact_core_link::emit(&plan).unwrap();
    for text in ["calc(10vw + 4px)", "calc(10vw + calc(1vw + 8px))"] {
        assert!(links.contains(text), "{text}");
    }
    // The label's picker does not return a length, and a condition can exclude a text.
    let rest = [
        (JOINED, "\"5px\"", UNREAD),
        (DIRECT, "\"5px\"", UNREAD),
        (
            "      if edge != \"calc(1em + 3vw)\":\n        view width=edge\n",
            UNREAD,
            UNREAD,
        ),
        (
            "      if edge.endsWith(\"px\"):\n        view width=edge\n",
            UNREAD,
            UNREAD,
        ),
        (
            "      if edge != \"0px\" && currency == \"EUR\":\n        view width=edge\n",
            UNREAD,
            "\"USD\"",
        ),
        (
            "      view width=(edge == \"calc(1em + 3vw)\" ? \"0px\" : \"9px\")\n",
            UNREAD,
            UNREAD,
        ),
    ];
    for (view, length, label) in rest {
        assert!(
            refusals(&pickers(view, length, label)).is_empty(),
            "{view}{length}"
        );
    }
}

#[test]
fn a_picker_word_does_not_refuse_an_app() {
    for word in [
        "",
        "0",
        "USD",
        "dark",
        "space.sm",
        "(none)",
        "Auto (default)",
        "4em",
    ] {
        for view in [JOINED, DIRECT] {
            let returned = format!("{word:?}");
            if (view, word) != (JOINED, "4em") {
                let plan = pickers(view, &returned, "\"USD\"");
                assert!(refusals(&plan).is_empty(), "{word}: {view}");
            }
        }
    }
    let many: Vec<_> = (0..40).map(|n| format!("give(\"{n}\")")).collect();
    let buttons = many.join("\n      button \"Next\" press=");
    let plan = pickers(
        JOINED,
        &format!(
            "\"7\")\n      button \"Next\" press={}",
            buttons.trim_end_matches(')')
        ),
        "\"USD\"",
    );
    assert!(refusals(&plan).is_empty());
}

fn sizes(rows: &str, actions: &str, view: &str) -> exact_plan::Plan {
    contract::compile(&format!(
        r#"type Size = {{ edge: string, note: string }}
component App:
  state wide = false
  state box = Size(edge="12px", note="")
  state other = Size(edge="calc(10vw + 1px)", note="")
{rows}  state width = "0px"
  action copy:
{actions}  view:
    column width=width:
      button "Copy" press=copy
{view}"#
    ))
    .unwrap()
}

#[test]
fn a_copied_field_reads_the_record_that_its_slot_holds() {
    const NEXT: &str = "    let was = wide\n    let next = Size(edge=\"calc(10vw + 2px)\", note=\"\")\n    let unused = Size(edge=\"calc(10vw + 9px)\", note=\"\")\n    width = box.edge\n    wide = unused.note == \"\"\n";
    // The record passes through a local, a branch, an update and another slot.
    for (store, texts) in [
        ("    box = next\n", &["calc(10vw + 2px)"][..]),
        (
            "    let made = was ? next : other\n    box = made\n",
            &["calc(10vw + 2px)", "calc(10vw + 1px)"],
        ),
        ("    box = other\n", &["calc(10vw + 1px)"]),
        (
            "    box = next with { note: \"b\" }\n",
            &["calc(10vw + 2px)"],
        ),
    ] {
        let plan = sizes("", &format!("{NEXT}{store}"), "");
        assert!(refusals(&plan).is_empty());
        let links = exact_core_link::emit(&plan).unwrap();
        for text in ["calc(10vw + 1px)", "calc(10vw + 2px)", "calc(10vw + 9px)"] {
            assert_eq!(links.contains(text), texts.contains(&text), "{store}{text}");
        }
    }
}

#[test]
fn a_record_that_cannot_be_followed_links_each_length_of_its_type() {
    let rows = "  state boxes = [Size(edge=\"calc(10vw + 3px)\", note=\"a\"), Size(edge=\"calc(1em + 3vw)\", note=\"b\")]\n";
    let view = "      for row in boxes key=row.note:\n        view height=row.edge\n";
    let copy = "    let found = boxes.at(0) ?? box\n    width = found.edge\n";
    let plan = sizes(rows, copy, view);
    assert!(refusals(&plan).is_empty());
    let links = exact_core_link::emit(&plan).unwrap();
    assert!(links.contains("calc(10vw + 3px)"));
}

#[test]
fn only_a_field_or_an_entry_that_is_applied_at_once_is_refused() {
    const UNREAD: &str = "calc(1em + 3vw)";
    let state = format!("  state first = Size(edge={UNREAD:?}, note=\"\")\n  state index = 0\n  state entries: string[2] = [\"4px\", {UNREAD:?}]\n");
    let copy = "    width = first.edge\n";
    let plan = sizes(&state, copy, "      view height=first.edge\n");
    assert_eq!(refusals(&plan).len(), 1);
    for (copy, view) in [
        (
            copy,
            "      if first.note != \"\":\n        view height=first.edge\n",
        ),
        (copy, "      view height=(wide ? first.edge : \"4px\")\n"),
        (
            "    width = entries.at(index) ?? \"0px\"\n",
            "      view height=(entries.at(index) ?? \"0px\")\n",
        ),
        (
            "    width = \"1px\"\n    box = Size(edge=\"calc(1em + 3vw)\", note=\"\")\n",
            "      view height=box.edge\n",
        ),
        (
            "    let next = Size(edge=\"calc(1em + 3vw)\", note=\"\")\n    width = next.edge\n",
            "      view height=`${entries.at(index) ?? \"\"}${box.note}`\n",
        ),
    ] {
        assert!(
            refusals(&sizes(&state, copy, view)).is_empty(),
            "{copy}{view}"
        );
    } // The text around it already needs a reader.
    let joined = "      view height=`calc(10vw + ${entries.at(index) ?? \"0px\"})`\n";
    assert_eq!(refusals(&sizes(&state, copy, joined)).len(), 1);
}
