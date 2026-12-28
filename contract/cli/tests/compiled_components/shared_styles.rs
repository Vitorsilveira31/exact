#[test]
fn shared_admission_preserves_atom_lists() {
    let source = r#"atom mention prefix="@"
component App
  view
    column
      Badge(id="a", kinds="mention")
      Badge(id="b", kinds="mention")
component Badge
  props
    id: string
    kinds: string
  view
    text "@a" testId=id markup="markdown" atoms=kinds
"#;
    let (plan, inline) = super::super::accepted(source);
    assert!(plan.component_uses.is_empty());
    let runner = super::super::boot(plan.redecode().unwrap()).unwrap();
    for id in ["a", "b"] {
        let node = runner
            .kernel()
            .node(super::super::find_by_test_id(&runner, id).unwrap())
            .unwrap();
        assert!(node.props.get(exact_kernel_style::PropId::Atoms).is_some());
    }
    super::super::compare(
        "atom lists",
        (
            super::super::Outcome::Accepted(plan),
            super::super::Outcome::Accepted(inline),
        ),
        &[],
    )
    .unwrap();
}

#[test]
fn shared_admission_checks_style_values_behind_derive_aliases() {
    let source = r#"component App
  view
    column
      Badge(shade="red")
      Badge(shade="not-a-color")
component Badge
  props
    shade: string
  derive ink = shade
  derive painted = ink
  view
    text "Badge" color=painted
"#;
    let (compiled, inline) = super::super::compile_both_source(source).unwrap();
    let super::super::Outcome::Refused(id) = inline else {
        panic!("inline must refuse the invalid color");
    };
    assert!(matches!(compiled, super::super::Outcome::Refused(actual) if actual == id));
}

#[test]
fn shared_admission_checks_the_substituted_color_scheme_condition() {
    let scheme = r##"type M = {
  prefersColorScheme: string,
}
component App:
  resource m = exactViewport() as shape M
  view:
    column:
      Badge(dark=(m.prefersColorScheme == "dark"))
      Badge(dark=false)
component Badge:
  props:
    dark: bool
  view:
    text "Badge" color=(dark ? "#ffffff" : "#000000")
"##;
    super::super::assert_both_refused(
        super::super::compile_both_source(scheme).unwrap(),
        "lower-scheme-color",
    );
}

#[test]
fn shared_admission_checks_a_scheme_chosen_shorthand_colour() {
    let scheme = r##"type M = {
  prefersColorScheme: string,
}
component App:
  resource m = exactViewport() as shape M
  view:
    column:
      Badge(dark=(m.prefersColorScheme == "dark"))
      Badge(dark=false)
component Badge:
  props:
    dark: bool
  view:
    text "Badge" border=(dark ? "1px solid #000" : "1px solid #fff")
"##;
    super::super::assert_both_refused(
        super::super::compile_both_source(scheme).unwrap(),
        "lower-scheme-color",
    );
    // The same shorthand chosen by an ordinary condition stays compiled once.
    let (plan, inline) =
        super::super::accepted(&scheme.replace("m.prefersColorScheme == \"dark\"", "true"));
    assert_eq!(plan.component_defs.len(), 1);
    super::super::compare(
        "ordinary shorthand",
        (
            super::super::Outcome::Accepted(plan),
            super::super::Outcome::Accepted(inline),
        ),
        &[],
    )
    .unwrap();
}
