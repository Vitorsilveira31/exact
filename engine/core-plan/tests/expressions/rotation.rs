//! The checks of an active rotation choice: guards, items, derives and decisions.
use super::*;

#[test]
fn uikit_rotation_accepts_short_circuit_guards_and_checks_each_local() {
    use exact_plan::{bytecode::instructions, Opcode};
    for op in ["&&", "||"] {
        let mut plan = contract::compile(&format!(
            r#"component App:
  state enabled = true
  state turned = false
  view:
    view rotate=(enabled {op} turned ? "90deg" : "none")
"#
        ))
        .unwrap();
        exact_core_link::admit_ios(&plan, false).unwrap();
        exact_core_link::emit_uikit(&plan, false, false, true, false).unwrap();
        let expr = plan
            .bindings
            .iter()
            .find(exact_core_plan::presentation::rotates)
            .unwrap()
            .expr;
        let reads = instructions(plan.code(expr))
            .map(Result::unwrap)
            .filter(|i| i.op == Opcode::LoadLocal)
            .map(|i| expr.offset as usize + i.pc + 1)
            .collect::<Vec<_>>();
        assert_eq!(reads.len(), 2);
        for offset in reads {
            plan.code.to_mut()[offset] = 1;
            refuse_rotation(&plan);
            plan.code.to_mut()[offset] = 0;
        }
        let drop = instructions(plan.code(expr))
            .map(Result::unwrap)
            .filter(|i| i.op == Opcode::DropLocal)
            .last()
            .unwrap();
        plan.code.to_mut()[expr.offset as usize + drop.pc] = Opcode::Not as u8;
        refuse_rotation(&plan);
    }
}

#[test]
fn uikit_rotation_keeps_comparison_operands_across_short_circuit_guards() {
    let with_prefix = |inner: &str, count| {
        format!(
            "{}{inner}{}",
            "expected == (".repeat(count),
            ")".repeat(count)
        )
    };
    for op in ["&&", "||"] {
        let inner = format!("(enabled {op} turned)");
        for (test, valid) in [
            (format!("{inner} == expected"), true),
            (with_prefix(&inner, 1), true),
            // The short-circuit result also occupies one of the 32 saved positions.
            (with_prefix(&inner, 31), true),
            (with_prefix(&inner, 32), false),
        ] {
            let plan = contract::compile(&format!(
                r#"component App:
  state enabled = true
  state turned = false
  state expected = false
  view:
    view rotate=({test} ? "90deg" : "none")
"#
            ))
            .unwrap();
            if valid {
                exact_core_link::admit_ios(&plan, false).unwrap_or_else(|e| panic!("{test}: {e}"));
                exact_core_link::emit_uikit(&plan, false, false, true, false).unwrap();
            } else {
                refuse_rotation(&plan);
            }
        }
    }
}

#[test]
fn uikit_rotation_types_signed_literal_items_and_payloads() {
    use exact_plan::{asm::Asm, builder::PlanBuilder, Opcode};
    // Equality works for both strings and numbers. The invalid subject must
    // fail because it negates a string, independently of the comparison.
    for (list, body) in [
        (
            true,
            r#"for n in [-1, 1] key=n:
        text "Arrow" rotate=(n == n ? 90 : 30)"#,
        ),
        (
            false,
            r#"match some(-1):
        some(n):
          text "Arrow" rotate=(n == n ? 90 : 30)
        none:
          text "Empty""#,
        ),
    ] {
        let plan = contract::compile(&format!(
            "component App:\n  view:\n    column:\n      {body}\n"
        ))
        .unwrap();
        exact_core_link::admit_ios(&plan, false).unwrap();
        exact_core_link::emit_uikit(&plan, false, false, true, false).unwrap();
        let mut builder = PlanBuilder::from_plan(plan);
        let mut asm = Asm::new();
        asm.str(builder.str("one")).simple(Opcode::Neg);
        if list {
            asm.list(1);
        } else {
            asm.simple(Opcode::Some);
        }
        let source = builder.code(asm);
        let mut invalid = builder.finish().unwrap();
        invalid.regions[0].subject = source;
        refuse_rotation(&invalid);
    }
}

#[test]
fn uikit_rotation_validates_both_arms_even_when_they_agree() {
    let program = |angle: &str| {
        contract::compile(&format!(
            r#"component App:
  state turned = false
  view:
    view rotate=(turned ? "30deg" : "{angle}")
"#
        ))
        .unwrap()
    };
    let plan = program("30deg");
    exact_core_link::admit_ios(&plan, false).unwrap();
    let product = exact_core_link::emit_uikit(&plan, false, false, true, false).unwrap();
    assert_eq!(product.matches("PaintOp::rotation(").count(), 1);
    let mut late = plan;
    late.slots[0].late = true;
    refuse_rotation(&late);
    let mut bad = program("60deg");
    let id = bad.strings.iter().position(|s| s == "30deg").unwrap();
    bad.strings.set(id, "invalid");
    refuse_rotation(&bad);
}

#[test]
fn uikit_rotation_keeps_all_nested_numeric_alternatives() {
    for (expression, angles) in [
        ("a ? 15 : (b ? 30 : 0)", &[15, 30, 0][..]),
        ("a ? -15 : (b ? 30 : 0)", &[-15, 30, 0]),
        ("a && b ? (c ? -15 : 45) : (b ? 30 : 0)", &[-15, 45, 30, 0]),
    ] {
        let plan = contract::compile(&format!(
            "component App:\n  state a = false\n  state b = true\n  state c = true\n  view:\n    view rotate=({expression})\n"
        )).unwrap();
        exact_core_link::admit_ios(&plan, false).unwrap();
        let product = exact_core_link::emit_uikit(&plan, false, false, true, false).unwrap();
        for &angle in angles {
            assert!(product.contains(&format!("n.to_bits() == {}", f64::from(angle).to_bits())));
        }
    }
}

#[test]
fn uikit_rotation_checks_the_guard_at_the_mounted_node() {
    use exact_plan::Opcode;
    let p = contract::compile(
        r#"component App:
  state turned = false
  view:
    text "Arrow" rotate=(turned ? "90deg" : "none")
"#,
    )
    .unwrap();
    exact_core_link::admit_ios(&p, false).unwrap();
    let pair = p
        .bindings
        .iter()
        .filter(exact_core_plan::presentation::rotates)
        .map(|b| b.expr)
        .collect::<Vec<_>>();
    let expr = pair[0];
    assert_eq!(pair, [expr, expr]);
    let at = expr.offset as usize;
    assert_eq!(p.code(expr)[0], Opcode::LoadSlot as u8);
    for op in [
        Opcode::LoadParam,
        Opcode::LoadItem,
        Opcode::LoadBound,
        Opcode::LoadIndex,
        Opcode::LoadLocal,
        Opcode::Str,
    ] {
        let mut plan = p.clone();
        let read = if op == Opcode::Str {
            [op as u8, 0, 0, 0, 0]
        } else {
            [op as u8, 0, 0, Opcode::Not as u8, Opcode::Not as u8]
        };
        plan.code.to_mut()[at..at + 5].copy_from_slice(&read);
        refuse_rotation(&plan);
    }
    let mut late = p;
    late.slots[0].late = true;
    refuse_rotation(&late);
}

#[test]
fn uikit_rotation_checks_item_access_at_each_use() {
    use exact_plan::NodesId;
    let mut p = contract::compile(
        r#"component App:
  state turned = false
  view:
    column:
      text "Root" rotate=(turned ? "90deg" : "none")
      for name in ["Left", "Right"] key=name:
        text name rotate=(turned == (name == "Left") ? "90deg" : "none")
"#,
    )
    .unwrap();
    let product = exact_core_link::emit_uikit(&p, false, false, true, false).unwrap();
    assert!(product.contains("exact_core_plan::paint::BOUND"));
    let angles = |node| {
        p.node(NodesId(node))
            .bindings
            .iter()
            .filter(|id| exact_core_plan::presentation::rotates(&p.binding(*id)))
            .collect::<Vec<_>>()
    };
    let root = angles(1);
    let row = angles(2);
    assert_eq!((root.len(), row.len()), (2, 2));
    for (dest, source) in root.into_iter().zip(row) {
        p.bindings.to_mut()[dest.0 as usize].expr = p.binding(source).expr;
    }
    let wire = Plan::decode(&p.encode()).unwrap();
    let mut sites = Vec::new();
    exact_core_link::DYNAMIC
        .admit_on(exact_core_plan::AdmissionHost::UIKit, &wire, |site, key| {
            if let exact_core_plan::AdmissionSite::NodeBinding(node, _) = site {
                if key.starts_with("value.style.rotate") {
                    sites.push(node.0);
                }
            }
        })
        .unwrap();
    assert_eq!(sites, [1, 1]);
    assert!(exact_core_link::emit_uikit(&wire, false, false, true, false).is_err());
}

#[test]
fn uikit_rotation_follows_the_item_frame_of_a_slot_fill() {
    let source = r#"component App:
  state on = false
  action toggle:
    on = !on
  view:
    column:
      for name in ["Left", "Right"] key=name:
        button name press=toggle
        Panel():
          text name rotate=(name == "Left" ? "90deg" : "none")
        Panel():
          text name rotate=(name == "Right" ? "-45deg" : "none")
component Panel:
  slot
  view:
    view:
      children
"#;
    let compile =
        |source| contract::compile_at_tier(source, contract::ComponentTier::Frames).unwrap();
    let without_handler = source.replace(" press=toggle", "");
    let stateless = compile(&without_handler);
    assert_eq!(stateless.component_use_frames.len(), 2);
    exact_core_link::admit_ios(&stateless, false).unwrap();
    exact_core_link::emit_uikit(&stateless, false, false, true, false).unwrap();

    let p = compile(source);
    let mut wire = Plan::decode(&p.encode()).unwrap();
    assert_eq!(wire.component_use_frames.len(), 2);
    assert!(wire.component_use_frames[0].slot_arm.is_some());
    exact_core_link::admit_ios(&wire, false).unwrap();
    exact_core_link::emit_uikit(&wire, false, false, true, false).unwrap();
    let mut shadowed = wire.component_use_frames[0].clone();
    shadowed.use_id = wire.component_use_frames[1].use_id;
    wire.component_use_frames.push(shadowed);
    exact_core_link::admit_ios(&wire, false).unwrap();
    wire.component_use_frames.pop();
    let mut frame = wire.component_use_frames[0].clone();
    let mut caller = wire.component_use(frame.use_id).clone();
    caller.arm = None;
    caller.parent = Some(exact_plan::NodesId(0));
    caller.order = 1;
    frame.use_id = exact_plan::ComponentUsesId(wire.component_uses.len() as u32);
    wire.component_uses.push(caller);
    wire.component_use_frames.push(frame);
    refuse_rotation(&wire);
}

#[test]
fn uikit_rotation_reads_state_from_the_effective_fill_caller() {
    let mut plan = contract::compile_at_tier(
        r#"component App:
  view:
    column:
      for i in range(2) key=i:
        Panel()
        Panel()
component Panel:
  state turned = true
  view:
    Wrapper():
      text "Arrow" rotate=(turned ? "30deg" : "none")
component Wrapper:
  slot
  view:
    view:
      children
"#,
        contract::ComponentTier::Frames,
    )
    .unwrap();
    let mut frame = plan
        .component_use_frames
        .iter()
        .find(|f| f.slot_arm.is_some())
        .unwrap()
        .clone();
    let mut other = plan.component_use(frame.use_id).clone();
    assert_eq!(other.arm, plan.slots[0].owner);
    other.arm = None;
    other.parent = Some(exact_plan::NodesId(0));
    other.order = 1;
    frame.use_id = exact_plan::ComponentUsesId(plan.component_uses.len() as u32);
    plan.component_uses.push(other);
    let mut empty = frame.clone();
    empty.slot_arm = None;
    let n = plan.component_use_frames.len();
    plan.component_use_frames.extend([empty, frame]);
    let wire = Plan::decode(&plan.encode()).unwrap();
    exact_core_link::admit_ios(&wire, false).unwrap();
    exact_core_link::emit_uikit(&wire, false, false, true, false).unwrap();
    #[cfg(all(exact_native, not(exact_host_appkit)))]
    boot(
        &wire,
        1,
        Default::default(),
        exact_core_plan::StyleColumn::Ios,
    )
    .unwrap();
    plan.component_use_frames.swap(n, n + 1);
    refuse_rotation(&plan);
}

#[test]
fn uikit_rotation_uses_the_returned_list_to_type_an_item() {
    let p = contract::compile(
        r#"component App:
  view:
    column:
      for name in ["Left", "Right"] key=name:
        text name rotate=(name < "Z" ? "90deg" : "none")
"#,
    )
    .unwrap();
    exact_core_link::emit_uikit(&p, false, false, true, false).unwrap();
    let mut builder = exact_plan::builder::PlanBuilder::from_plan(p);
    let mut asm = exact_plan::asm::Asm::new();
    asm.str(builder.str("Left"))
        .list(1)
        .simple(exact_plan::Opcode::Pop)
        .number(42.)
        .list(1);
    let source = builder.code(asm);
    let mut p = builder.finish().unwrap();
    p.regions[0].subject = source;
    refuse_rotation(&p);
}

#[test]
fn uikit_rotation_checks_derived_items_and_match_payloads_before_mount() {
    use exact_plan::{asm::Asm, builder::PlanBuilder, Opcode};
    for (list, source, body) in [
        (
            true,
            r#"first ? ["Left"] : ["Right"]"#,
            r#"for name in visible key=name:
        text name rotate=(name < "Z" ? "90deg" : "none")"#,
        ),
        (
            false,
            r#"first ? some("Left") : none"#,
            r#"match visible:
        some(name):
          text name rotate=(name < "Z" ? "90deg" : "none")
        none:
          text "Empty""#,
        ),
    ] {
        let p = contract::compile(&format!(
            r#"component App:
  state first = true
  derive source = {source}
  derive visible = source
  view:
    column:
      {body}
"#
        ))
        .unwrap();
        assert_eq!(p.code(p.regions[0].subject)[0], Opcode::LoadDerive as u8);
        assert_eq!(p.derives.len(), 2);
        exact_core_link::admit_ios(&p, false).unwrap();
        exact_core_link::emit_uikit(&p, false, false, true, false).unwrap();
        let wrap = |a: &mut Asm| {
            if list {
                a.list(1);
            } else {
                a.simple(Opcode::Some);
            }
        };
        for inactive in [false, true] {
            let mut builder = PlanBuilder::from_plan(p.clone());
            let mut a = Asm::new();
            let (other, end) = (a.label(), a.label());
            if inactive {
                a.load_slot(SlotsId(0))
                    .jump_if_false(other)
                    .str(builder.str("Left"));
                wrap(&mut a);
                a.jump(end).place(other);
            }
            a.number(42.);
            wrap(&mut a);
            a.place(end);
            let expr = builder.code(a);
            let mut invalid = builder.finish().unwrap();
            invalid.derives[0].body = expr;
            refuse_rotation(&invalid);
        }
    }
}

#[test]
fn uikit_rotation_requires_a_well_typed_derived_choice() {
    let mut p = contract::compile(
        r#"component App:
  state turned = false
  derive angle = turned ? "90deg" : "none"
  view:
    text "Arrow" rotate=angle
"#,
    )
    .unwrap();
    exact_core_link::emit_uikit(&p, false, false, true, false).unwrap();
    p.derives[0].ty = p.slot(SlotsId(0)).ty;
    refuse_rotation(&p);
}

#[test]
fn uikit_rotation_checks_guards_and_types_inside_each_derived_arm() {
    use exact_plan::Opcode;
    for (id, value) in [
        (0, "outer"),
        (0, "(turned ? inner : \"x 45deg\")"),
        (2, "(ready ? \"90deg\" : \"none\")"),
    ] {
        let p = contract::compile(&format!(
            r#"component App:
  state turned = false
  derive inner = turned ? "90deg" : "none"
  derive outer = inner
  derive ready = !turned
  view:
    text "Arrow" rotate={value}
"#
        ))
        .unwrap();
        let start = p.derives[id].body.offset as usize;
        assert_eq!(p.code(p.derives[id].body)[0], Opcode::LoadSlot as u8);
        exact_core_link::emit_uikit(&p, false, false, true, false).unwrap();
        let mut invalid = p.clone();
        invalid.code.to_mut()[start..start + 5].copy_from_slice(&[Opcode::Str as u8, 0, 0, 0, 0]);
        refuse_rotation(&invalid);
        invalid.code.to_mut()[start..start + 5].copy_from_slice(&[
            Opcode::LoadItem as u8,
            0,
            0,
            Opcode::Not as u8,
            Opcode::Not as u8,
        ]);
        refuse_rotation(&invalid);
        let mut late = p.clone();
        late.slots[0].late = true;
        refuse_rotation(&late);
        if id == 0 {
            let mut builder = exact_plan::builder::PlanBuilder::from_plan(p.clone());
            let complete = builder.string_enum(&["none".into(), "90deg".into()]);
            let incomplete = builder.string_enum(&["none".into()]);
            let mut restricted = builder.finish().unwrap();
            restricted.derives[id].ty = complete;
            exact_core_link::emit_uikit(&restricted, false, false, true, false).unwrap();
            restricted.derives[id].ty = incomplete;
            refuse_rotation(&restricted);
        }
        let mut wrong = p;
        wrong.derives[id].ty = if id == 2 {
            wrong.derives[0].ty
        } else {
            wrong.slot(SlotsId(0)).ty
        };
        refuse_rotation(&wrong);
    }
}

#[test]
fn uikit_rotation_checks_both_paths_to_a_decision() {
    for mismatch in ["condition", "operand", "scope"] {
        let p = contract::compile("component App:\n  view:\n    view rotate=\"90deg\"\n").unwrap();
        let mut builder = exact_plan::builder::PlanBuilder::from_plan(p);
        let mut asm = exact_plan::asm::Asm::new();
        let (other, test, no, end) = (asm.label(), asm.label(), asm.label(), asm.label());
        asm.bool(true).jump_if_false(other);
        if mismatch == "scope" {
            asm.bool(true).bind_local().bool(true);
        } else {
            asm.str(builder.str("not a Boolean"));
        }
        if mismatch == "operand" {
            asm.bool(true);
        }
        asm.jump(test).place(other).bool(false);
        if mismatch == "operand" {
            asm.bool(true);
        }
        asm.place(test);
        if mismatch == "operand" {
            asm.simple(exact_plan::Opcode::Eq);
        }
        asm.jump_if_false(no)
            .str(builder.str("90deg"))
            .jump(end)
            .place(no)
            .str(builder.str("none"))
            .place(end);
        let expr = builder.code(asm);
        let mut p = builder.finish().unwrap();
        for b in p.bindings.to_mut().iter_mut() {
            if exact_core_plan::presentation::rotates(b) {
                b.expr = expr;
            }
        }
        refuse_rotation(&p);
    }
}
