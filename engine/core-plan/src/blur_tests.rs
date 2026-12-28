//! A blur, a filter or an opacity whose condition or value reads a prop, a list or an option.
use super::*;

#[test]
fn foreground_blur_checks_both_choices_with_the_selected_guard_reader() {
    let source = r#"component App:
  state query = " "
  view:
    text "Lake" filter=(query.trim().isEmpty() ? "none" : "blur(2px)")
"#;
    let guarded = plan(source);
    let factored = plan(&source.replace(
        r#"    text "Lake" filter=(query.trim().isEmpty()"#,
        "    column:\n      let empty = query.trim().isEmpty()\n      text \"Lake\" filter=(empty",
    ));
    let plain = plan(&source.replace("query.trim().isEmpty()", r#"query == " ""#));
    assert_eq!(guard_calls(&plain), 0);
    assert_eq!(guard_calls(&guarded), GUARD_CALLS);
    assert_eq!(guard_calls(&factored), GUARD_CALLS);
    let preview = plan(&source.replace("query.trim().isEmpty()", r#"query.includes("x")"#));
    assert_eq!(guard_calls(&preview), 0);
    let decorated = plan(&source.replace(" filter=", r##" background-color="#ff0000" filter="##));
    let gap: Counts = [("style-binding.computed".into(), 1)].into();
    let invalid =
        ["blur(65px)", "brightness(2)"].map(|bad| plan(&source.replace("blur(2px)", bad)));
    let regional = plan(
        &source
            .replace("    text", "    column:\n      if true:\n        text")
            .replace("blur(2px)", "blur(65px)"),
    );
    for controls in [0, CONTROLS] {
        let mut links = DYNAMIC.in_column(StyleColumn::Ios);
        links.native = Some(&native_tables::NativeTables::UIKIT_TEST);
        links.property_mask |= controls;
        assert!(links.admit(&guarded).unwrap().missing.is_empty());
        assert!(links.admit(&factored).unwrap().missing.is_empty());
        assert!(links.admit(&preview).unwrap().missing.is_empty());
        let projection = links.admit(&decorated).unwrap().missing;
        assert_eq!(projection.get("value.style.filter"), Some(&1));
        for p in [&guarded, &plain] {
            let missing = links
                .admit_linked::<true, { !MOUNTED_STYLE }>(p)
                .unwrap()
                .missing;
            assert_eq!(missing, gap);
        }
        let without = |p| {
            links
                .admit_linked::<true, { !GUARD_CALLS }>(p)
                .unwrap()
                .missing
        };
        for p in &invalid {
            assert_eq!(links.admit(p).unwrap().missing, gap);
            assert_eq!(without(p), gap);
        }
        assert_eq!(links.admit(&regional).unwrap().missing, gap);
        assert_eq!(without(&regional), gap);
        let other = links.admit_appkit(&regional).unwrap().missing;
        assert_eq!(other.get("regions.style-binding.computed"), Some(&1));
        assert_eq!(without(&guarded), gap);
        assert_eq!(without(&factored), gap);
        assert!(without(&plain).is_empty());
        links.property_mask &= !GUARD_CALLS;
        assert_eq!(links.admit(&guarded).unwrap().missing, gap);
        assert_eq!(links.admit(&factored).unwrap().missing, gap);
        assert!(links.admit(&plain).unwrap().missing.is_empty());
    }
}

#[test]
fn generated_product_rechecks_an_arm_owned_view_let() {
    let plan = plan(
        r#"component App:
  state show = true
  state query = " "
  view:
    column:
      if show:
        let cleaned = query.trim()
        text "Lake" filter=(cleaned.isEmpty() ? "none" : "blur(2px)")
"#,
    );
    let generated = exact_core_link::emit_uikit(&plan, false, false, true, false).unwrap();
    assert!(generated.contains("style_in_scope::<false, false, 0>"));
    let mut links = DYNAMIC.in_column(StyleColumn::Ios);
    links.native = Some(&native_tables::NativeTables::UIKIT_TEST);
    links.styles = Some(
        &const {
            StyleUnit {
                display_scope: Some(style_in_scope::<false, false, 0>),
                ..*DYNAMIC.styles.unwrap()
            }
        },
    );
    assert!(links.admit(&plan).unwrap().missing.is_empty());
}

#[test]
fn open_opacity_does_not_let_a_product_read_an_open_filter() {
    let source = r#"component App:
  state query = "Lake"
  state x = 1
  view:
    column:
      text "Lake" filter=(query.trim().isEmpty() ? "none" : "blur(2px)")
      text (query.trim()) opacity=(x / 2)
"#;
    let mut links = DYNAMIC.in_column(StyleColumn::Ios);
    links.native = Some(&native_tables::NativeTables::UIKIT_TEST);
    let open = plan(&source.replace(
        r#"query.trim().isEmpty() ? "none" : "blur(2px)""#,
        "query.trim()",
    ));
    assert!(links.admit(&open).unwrap().missing.is_empty());
    links.product = Some(&Product {
        flex: true,
        grid: false,
        buttons: false,
        bound_edges: &[],
    });
    let valid = links.admit(&plan(source)).unwrap().missing;
    assert!(valid.is_empty(), "{valid:?}");
    let missing = links.admit(&open).unwrap().missing;
    assert_eq!(
        missing.get("style-binding.computed"),
        Some(&1),
        "{missing:?}"
    );
}

#[test]
fn foreground_blur_checks_inputs_where_the_condition_runs() {
    let choice = r#"(query.trim().isEmpty() ? "none" : "blur(4px)")"#;
    let factored = r#"(empty ? "none" : "blur(4px)")"#;
    for (derive, value) in [
        (String::new(), choice),
        (format!("derive effect = {choice}"), "effect"),
        ("derive empty = query.trim().isEmpty()".into(), factored),
        (
            "derive blank = query.trim().isEmpty()\n  derive empty = blank".into(),
            factored,
        ),
    ] {
        let p = plan(&format!(
            r#"component App:
  state flag = true
  state query = " "
  {derive}
  view:
    column:
      text "Lake" filter={value}
      if flag:
        text "Peak"
"#
        ));
        check_filter_mount(&p, true);
        let mut scoped = p.clone();
        scoped.slots[1].owner = p.regions[0].arms.iter().next();
        check_filter_mount(&scoped, false);
        let mut wrong = p.clone();
        let b = p
            .bindings
            .iter()
            .find(|b| b.is_style(StyleId::Filter))
            .unwrap();
        let expr = p.derives.first().map_or(b.expr, |row| row.body);
        assert_eq!(p.code(expr)[..2], [Opcode::LoadSlot as u8, 1]);
        wrong.code.to_mut()[expr.offset as usize + 1] = 0;
        check_filter_mount(&wrong, false);
        let mut late = p;
        late.slots[1].late = true;
        check_filter_mount(&late, derive.is_empty());
    }
}

#[test]
fn a_root_view_let_reads_the_late_query_when_the_filter_mounts() {
    let mut p = plan(
        r#"component App:
  state query = " "
  view:
    column:
      let clean = query.trim()
      text "Lake" filter=(clean.isEmpty() ? "none" : "blur(4px)")
"#,
    );
    assert!(p.derives[0].unsettled && p.derives[0].owner.is_none());
    for late in [false, true] {
        p.slots[0].late = late;
        check_filter_mount(&p, true);
    }
}

#[test]
fn an_alias_can_read_a_late_query_only_after_initialization() {
    for (derive, query, valid) in [
        ("", "alias", true),
        ("derive clean = alias.trim()", "clean", false),
    ] {
        let mut p = plan(&format!(
            r#"component App:
  state query = " "
  derive alias = query
  {derive}
  view:
    text "Lake" filter=({query}.trim().isEmpty() ? "none" : "blur(4px)")
"#
        ));
        check_filter_mount(&p, true);
        p.slots[0].late = true;
        check_filter_mount(&p, valid);
    }
}

fn check_filter_mount(p: &Plan, valid: bool) {
    let mut links = DYNAMIC.in_column(StyleColumn::Ios);
    if !p.component_defs.is_empty() {
        links.property_mask |= COMPONENTS;
    } else if p.regions.is_empty() {
        links.styles = Some(
            &const {
                StyleUnit {
                    display_scope: Some(style_in_scope::<false, false, 0>),
                    ..*DYNAMIC.styles.unwrap()
                }
            },
        );
    }
    links.native = Some(&native_tables::NativeTables::UIKIT_TEST);
    let decoded = Plan::decode(&p.encode()).unwrap();
    let gaps = links.admit(&decoded).unwrap().missing;
    if valid {
        assert!(gaps.is_empty(), "{gaps:?}");
        exact_core_link::emit_uikit(&decoded, false, false, true, false).unwrap();
        boot_selected(
            &decoded,
            1,
            Constraints::new(320 * 64, 640 * 64),
            "/",
            0.,
            links,
        )
        .unwrap();
    } else {
        assert_eq!(gaps, [("style-binding.computed".into(), 1)].into());
        assert!(exact_core_link::emit_uikit(&decoded, false, false, true, false).is_err());
    }
}

#[test]
fn a_hidden_row_needs_its_list_in_scope_before_blur_can_read_an_item() {
    let mut p = contract::compile_at_tier(
        r#"component App:
  state shown = false
  state raw: string[] = ["Lake"]
  derive labels = raw
  view:
    column:
      Panel()
      Panel()
      if shown:
        for name in labels key=name:
          text name filter=(name.trim().isEmpty() ? "none" : "blur(2px)")
component Panel:
  state active = true
  view:
    text "Panel"
"#,
        contract::ComponentTier::Frames,
    )
    .unwrap();
    check_filter_mount(&p, true);
    assert_eq!(p.derives.len(), 1);
    p.derives[0].owner = Some(p.component_defs[0].arm);
    p.derives[0].unsettled = true;
    check_filter_mount(&p, false);
}

#[test]
fn foreground_blur_keeps_an_outer_item_scope_through_a_nested_if() {
    let p = contract::compile(
        r#"component App:
  state shown = true
  state raw: string[] = ["Lake"]
  view:
    column:
      for name in raw key=name:
        let cleaned = name.trim()
        if shown:
          text name filter=(cleaned.isEmpty() ? "none" : "blur(2px)")
"#,
    )
    .unwrap();
    let mut links = DYNAMIC.in_column(StyleColumn::Ios);
    links.native = Some(&native_tables::NativeTables::UIKIT_TEST);
    let missing = links.admit(&p).unwrap().missing;
    assert!(missing.is_empty(), "{missing:?}");
}

#[test]
fn foreground_blur_checks_each_callers_text_argument() {
    let check_callers = |[first, second]: [&str; 2], local: &str, filter: &str| {
        let p = contract::compile_at_tier(
            &format!(
                r#"component App:
  state term = "Lake"
  state active = false
  view:
    column:
      Panel(seed={first})
      if active:
        Panel(seed={second})
component Panel(seed: string):
  {local}
  view:
    text "Lake" filter={filter}
"#
            ),
            contract::ComponentTier::Frames,
        )
        .unwrap();
        assert_eq!(p.component_uses.len(), 2);
        check_filter_mount(&p, true);
        for caller in &p.component_uses {
            let mut wrong = p.clone();
            wrong.args[caller.args.start as usize].expr = p.slots[1].init;
            check_filter_mount(&wrong, false);
        }
        let mut scoped = p;
        scoped.slots[0].owner = Some(scoped.component_defs[0].arm);
        check_filter_mount(&scoped, false);
    };
    for calls in [[r#"" ""#, "term"], ["term", r#"" ""#]] {
        let choice = r#"(seed.trim().isEmpty() ? "none" : "blur(2px)")"#;
        check_callers(calls, "", choice);
        check_callers(
            calls,
            "state query = seed",
            &choice.replace("seed", "query"),
        );
        check_callers(
            calls,
            "derive clean = seed.trim()",
            &choice.replace("seed.trim()", "clean"),
        );
        check_callers(calls, &format!("derive effect = {choice}"), "effect");
    }
}

fn check_blur_prop(ty: &str, args: [&str; 3], view: &str) {
    check_blur_caller(ty, args, &format!("view:\n    {view}"));
}

fn check_blur_caller(ty: &str, [first, second, invalid]: [&str; 3], body: &str) {
    let p = contract::compile_at_tier(
        &format!(
            r#"component App:
  state invalid = {invalid}
  state term = "Lake"
  state show = false
  state sample: {ty} = {first}
  view:
    column:
      Panel(value=sample, query=term)
      if show:
        Panel(value={second}, query=" ")
component Panel(value: {ty}, query: string):
  {body}
"#
        ),
        contract::ComponentTier::Frames,
    )
    .unwrap();
    assert_eq!(p.component_uses.len(), 2);
    check_filter_mount(&p, true);
    for caller in p.component_uses.iter().rev() {
        let mut wrong = p.clone();
        wrong.args[caller.args.start as usize].expr = p.slots[0].init;
        check_filter_mount(&wrong, false);
    }
}

#[test]
fn a_factored_blur_predicate_checks_every_caller() {
    for declaration in ["derive", "state"] {
        check_blur_caller(
            "string",
            [r#""Lake""#, r#"" ""#, "false"],
            &format!(
                r#"{declaration} empty = value.trim().isEmpty()
  view:
    text query filter=(empty ? "none" : "blur(2px)")"#
            ),
        );
    }
    for test in [
        "let empty = value.trim().isEmpty()",
        "let clean = value.trim()\n      let empty = clean.isEmpty()",
    ] {
        check_blur_prop(
            "string",
            [r#""Lake""#, r#"" ""#, "false"],
            &format!(
                r#"column:
      {test}
      text query filter=(empty ? "none" : "blur(2px)")"#
            ),
        );
    }
}

#[test]
fn a_caller_can_supply_the_whole_blur_condition() {
    for (query, test) in [(r#""Lake""#, "query.trim()"), (r#"["Lake"]"#, "query")] {
        let p = contract::compile_at_tier(
            &format!(
                r#"component App:
  state query = {query}
  state show = false
  view:
    column:
      Panel(empty=false)
      if show:
        Panel(empty={test}.isEmpty())
component Panel(empty: bool):
  view:
    text "Lake" filter=(empty ? "none" : "blur(2px)")
"#
            ),
            contract::ComponentTier::Frames,
        )
        .unwrap();
        check_filter_mount(&p, true);
        let mut wrong = p.clone();
        let hidden = p.component_uses[1].args.start as usize;
        let expr = p.args[hidden].expr;
        assert_eq!(p.code(expr)[..2], [Opcode::LoadSlot as u8, 0]);
        wrong.code.to_mut()[expr.offset as usize + 1] = 1;
        check_filter_mount(&wrong, false);
    }
}

#[test]
fn blur_checks_boolean_and_numeric_props_in_every_caller() {
    for (ty, first, second, guard) in [
        ("bool", "false", "true", "value"),
        ("number", "2", "0", "value > 0"),
    ] {
        check_blur_prop(
            ty,
            [first, second, r#""Moon""#],
            &format!(
                r#"text "Lake" filter=({guard} && query.trim().isEmpty() ? "none" : "blur(2px)")"#
            ),
        );
    }
}

#[test]
fn blur_checks_enum_membership_in_every_caller() {
    check_blur_prop(
        r#"enum<"Lake", " ">"#,
        [r#""Lake""#, r#"" ""#, r#""Moon""#],
        r#"text query filter=(value.trim().isEmpty() ? "none" : "blur(2px)")"#,
    );
}

#[test]
fn a_blur_guard_checks_enum_members_in_list_and_option_arguments() {
    let list = r#"column:
      for name, i in value key=i:
        text query filter=(name.trim().isEmpty() ? "none" : "blur(2px)")"#;
    let option = r#"column:
      match value:
        some(name):
          text query filter=(name.trim().isEmpty() ? "none" : "blur(2px)")
        none:
          text "Clear""#;
    for second in ["[]", r#"[" ", "Lake"]"#] {
        check_blur_prop(
            r#"enum<"Lake", " ">[]"#,
            [r#"["Lake"]"#, second, r#"["Lake", "Moon"]"#],
            list,
        );
    }
    for second in ["none", r#"some(" ")"#] {
        check_blur_prop(
            r#"enum<"Lake", " ">?"#,
            [r#"some("Lake")"#, second, r#"some("Moon")"#],
            option,
        );
    }
}

#[test]
fn a_blur_guard_checks_both_branches_of_an_enum_argument() {
    let mut p = contract::compile_at_tier(
        r#"component App:
  state query: enum<"Lake", " "> = "Lake"
  state other: enum<"Lake", " "> = " "
  state invalid: enum<"Lake", "Moon"> = "Lake"
  state shown = true
  action pick(next: enum<"Lake", " ">):
    query = next
  view:
    column:
      Panel(value=" ")
      Panel(value=shown ? query : other)
component Panel(value: enum<"Lake", " ">):
  view:
    text "Lake" filter=(value.trim().isEmpty() ? "none" : "blur(2px)")
"#,
        contract::ComponentTier::Frames,
    )
    .unwrap();
    check_filter_mount(&p, true);
    p.slots[1].ty = p.slots[2].ty;
    check_filter_mount(&p, false);
}

#[test]
fn blur_accepts_a_checked_enum_across_callers_and_rows() {
    let ty = r#"enum<"Lake", " ">"#;
    let p = contract::compile_at_tier(
        &format!(
            r#"type Entry = {{ name: {ty} }}
component App:
  state query: {ty} = "Lake"
  state other: enum<"Lake", "Moon"> = "Moon"
  state words: {ty}[] = ["Lake", " "]
  state entries: Entry[] = [Entry(name="Lake")]
  state selected: {ty}? = some(" ")
  derive clean = query.trim()
  view:
    column:
      Forward(value=query)
      Forward(value=" ")
      text clean
      for word, i in words key=i:
        Panel(value=word)
      for entry, i in entries key=i:
        Panel(value=entry.name)
      match selected:
        some(word):
          Panel(value=word)
        none:
          text "Clear"
component Forward(value: {ty}):
  state copy: {ty} = value
  view:
    column:
      Panel(value=copy)
      Panel(value=value)
component Panel(value: {ty}):
  view:
    text "Lake" filter=(value.trim().isEmpty() ? "none" : "blur(2px)")
"#
        ),
        contract::ComponentTier::Frames,
    )
    .unwrap();
    check_filter_mount(&p, true);
    let caller = p
        .args
        .iter()
        .position(|arg| direct(&p.code_at(arg.expr), Opcode::LoadSlot) == Some(0))
        .unwrap();
    let mut wrong = p.clone();
    wrong.slots[0].ty = p.slots[1].ty;
    check_filter_mount(&wrong, false);
    let mut trimmed = p;
    let clean = trimmed.derives.iter().find(|d| !d.unsettled).unwrap().body;
    trimmed.args[caller].expr = clean;
    check_filter_mount(&trimmed, false);
}

#[test]
fn blur_checks_the_list_prop_before_reading_its_items() {
    check_blur_prop(
        "string[]",
        [r#"["Lake"]"#, r#"[" "]"#, "[2]"],
        r#"column:
      for name in value key=name:
        text query filter=(name.trim().isEmpty() ? "none" : "blur(2px)")"#,
    );
}

#[test]
fn blur_checks_the_option_prop_before_reading_its_payload() {
    check_blur_prop(
        "string?",
        [r#"some("Lake")"#, "none", "some(2)"],
        r#"column:
      match value:
        some(name):
          text query filter=(name.trim().isEmpty() ? "none" : "blur(2px)")
        none:
          text query"#,
    );
}

#[path = "blur_index_tests.rs"]
mod blur_index;

fn check_blur_projection(ty: &str, other: &str, names: &str, counts: &str, body: &str) {
    let p = contract::compile_at_tier(
        &format!(
            r#"type Group = {{ names: {ty}, counts: {other} }}
type Form = {{ group: Group }}
component App:
  state show = false
  state form: Form = Form(group=Group(names={names}, counts={counts}))
  state selected: Group? = some(Group(names={names}, counts={counts}))
  state groups: Group[] = [Group(names={names}, counts={counts})]
  derive alias = form
  view:
    column:
      Panel(value={names})
      if show:
        Panel(value=form.group.names)
        Panel(value=alias.group.names)
        match selected:
          some(data):
            Panel(value=data.names)
          none:
            text "Clear"
        for group, i in groups key=i:
          Panel(value=group.names)
component Panel(value: {ty}):
  view:
    column:
      {body}
"#
        ),
        contract::ComponentTier::Frames,
    )
    .unwrap();
    assert_eq!(p.component_uses.len(), 5);
    check_filter_mount(&p, true);
    for caller in p.component_uses.iter().filter(|c| c.arm.is_some()) {
        let expr = p.args[caller.args.start as usize].expr;
        let field = exact_plan::bytecode::instructions_of(p.code_at(expr))
            .map(Result::unwrap)
            .filter(|i| i.op == Opcode::Field)
            .last()
            .unwrap();
        assert!(field.args[0] <= 1);
        let mut wrong = p.clone();
        wrong.code.to_mut()[expr.offset as usize + field.pc + 1] ^= 1;
        check_filter_mount(&wrong, false);
    }
}

#[test]
fn a_blur_list_prop_can_widen_the_length_bound() {
    for ty in ["string[]", "string[8]"] {
        let mut p = contract::compile_at_tier(
            &format!(
                r#"component App:
  state short: string[4] = ["Lake"]
  state long: string[9] = ["Rock"]
  view:
    column:
      Panel(value=["Peak"])
      Panel(value=short)
component Panel(value: {ty}):
  view:
    column:
      for name in value key=name:
        text "Lake" filter=(name.trim().isEmpty() ? "none" : "blur(2px)")
"#
            ),
            contract::ComponentTier::Frames,
        )
        .unwrap();
        check_filter_mount(&p, true);
        p.slots[0].ty = p.slots[1].ty;
        check_filter_mount(&p, ty == "string[]");
    }
}

#[test]
fn a_blur_guard_checks_the_item_type_of_a_projected_list() {
    check_blur_projection(
        "string[]",
        "number[]",
        r#"["Lake"]"#,
        "[2]",
        r#"for name in value key=name:
        text "Lake" filter=(name.trim().isEmpty() ? "none" : "blur(2px)")"#,
    );
}

#[test]
fn a_blur_guard_checks_the_payload_type_of_a_projected_option() {
    check_blur_projection(
        "string?",
        "number?",
        r#"some("Lake")"#,
        "some(2)",
        r#"match value:
        some(name):
          text "Lake" filter=(name.trim().isEmpty() ? "none" : "blur(2px)")
        none:
          text "Lake""#,
    );
}
