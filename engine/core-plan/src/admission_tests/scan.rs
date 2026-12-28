//! Which bindings, styles and code ranges admission reads, and how often.

use super::*;

#[test]
fn tier2_and_progress_scan_only_the_binding_body() {
    let mut plan = contract::compile(
        r#"component App:
  state expanded = true
  derive alignment = expanded ? "justify" : "left"
  derive amount = (expanded ? some("0.5") : none) ?? "0"
  view:
    column:
      text "Status" text-align=alignment
      progress value=amount
"#,
    )
    .unwrap();
    let classify = |p: &Plan| {
        let missing = DYNAMIC.admit(p).unwrap().missing;
        (
            needs_tier2_text(p),
            missing.contains_key("layout.control-metrics"),
        )
    };
    let mut direct = plan.clone();
    for b in direct.bindings.to_mut() {
        if let Some(id) = crate::direct(&plan.code_at(b.expr), Opcode::LoadDerive) {
            b.expr = plan.derives[id as usize].body;
        }
    }
    assert_eq!(classify(&direct), (true, true));
    for unsettled in [false, true] {
        for row in &mut plan.derives {
            row.unsettled = unsettled;
        }
        assert_eq!(classify(&plan), (false, false), "unsettled {unsettled}");
    }
}

#[test]
fn indexed_repeated_bindings_keep_exact_counts_sites_and_fail_closed_verdicts() {
    let seed = hello();
    let style = |id: StyleId, expr: Code, written: bool| BindingsRow {
        kind: BindingKind::Style,
        id: id as u16,
        written,
        expr,
    };
    let prop = |id: PropId, expr: Code| BindingsRow {
        kind: BindingKind::Prop,
        id: id as u16,
        written: true,
        expr,
    };

    // Build >4096 bindings so Plan::decode indexes p.bindings (Storage::Indexed).
    let build_indexed = |extra_invalid: Option<&str>| -> (Plan, Plan) {
        let mut b = PlanBuilder::new(seed.kernel_schema_digest, seed.compiler_identity);
        let pad_code = b.constant(&Value::str("8px"));
        let bg_code = b.constant(&Value::str("#112233"));
        let bad_safe = b.constant(&Value::str("not-an-edge"));
        let bad_bg_img = b.constant(&Value::str("linear-gradient(#000, #fff)"));
        let bad_rev = b.constant(&Value::str("row-reverse"));
        let text_code = b.constant(&Value::str("hello"));

        let root = b.node(NodeType::View as u8, None, None, 0, &[], &[], None);
        let pair = [
            style(StyleId::PaddingLeft, pad_code, true),
            style(StyleId::BackgroundColor, bg_code, false),
        ];
        for i in 0..2200 {
            b.node(
                NodeType::View as u8,
                Some(root),
                None,
                i as u32,
                &pair,
                &[],
                None,
            );
        }
        match extra_invalid {
            Some("safe_area") => {
                let row = [style(StyleId::SafeArea, bad_safe, true)];
                for i in 0..3 {
                    b.node(
                        NodeType::View as u8,
                        Some(root),
                        None,
                        2200 + i,
                        &row,
                        &[],
                        None,
                    );
                }
            }
            Some("bg_image_on_text") => {
                let rows = [
                    prop(PropId::Text, text_code),
                    style(StyleId::BackgroundImage, bad_bg_img, true),
                ];
                for i in 0..2 {
                    b.node(
                        NodeType::Text as u8,
                        Some(root),
                        None,
                        2200 + i,
                        &rows,
                        &[],
                        None,
                    );
                }
            }
            Some("reverse_scroll") => {
                let row = [style(StyleId::FlexDirection, bad_rev, true)];
                for i in 0..2 {
                    b.node(
                        NodeType::ScrollView as u8,
                        Some(root),
                        None,
                        2200 + i,
                        &row,
                        &[],
                        None,
                    );
                }
            }
            Some("bad_overflow_x") => {
                let t_num = b.primitive(TypeKind::Number);
                let init = b.constant(&Value::Number(0.0));
                let s = b.slot("x", t_num, init);
                let mut asm = Asm::new();
                asm.load_slot(s);
                let expr = b.code(asm);
                let row = [style(StyleId::OverflowX, expr, true)];
                for i in 0..2 {
                    b.node(
                        NodeType::View as u8,
                        Some(root),
                        None,
                        2200 + i,
                        &row,
                        &[],
                        None,
                    );
                }
            }
            _ => {}
        }
        let owned = b.finish().unwrap();
        let bytes = owned.encode();
        let indexed = Plan::decode(&bytes).unwrap();
        assert!(indexed.bindings.fact_slots().0 < indexed.bindings.len());
        (owned, indexed)
    };

    // 1. Positive parity between Storage::Owned and Storage::Indexed.
    let (owned, indexed) = build_indexed(None);
    let a_owned = DYNAMIC.admit(&owned).unwrap();
    let a_indexed = DYNAMIC.admit(&indexed).unwrap();
    assert!(a_indexed.missing.is_empty(), "{:?}", a_indexed.missing);
    assert_eq!(a_owned.used, a_indexed.used);
    assert_eq!(a_owned.missing, a_indexed.missing);
    assert_eq!(a_indexed.used["style.padding_left"], 2200);
    assert_eq!(a_indexed.used["style-binding.implied"], 2200);

    // 2. Repeated invalid SafeArea value reports every wire BindingsId and exact count.
    let (owned, indexed) = build_indexed(Some("safe_area"));
    let mut owned_sites = Vec::new();
    let mut indexed_sites = Vec::new();
    let a_owned = DYNAMIC
        .admit_with_sites(&owned, |s, k| {
            if k == "value.style.safe_area" {
                owned_sites.push(s);
            }
        })
        .unwrap();
    let a_indexed = DYNAMIC
        .admit_with_sites(&indexed, |s, k| {
            if k == "value.style.safe_area" {
                indexed_sites.push(s);
            }
        })
        .unwrap();
    assert_eq!(a_indexed.missing.get("value.style.safe_area"), Some(&6));
    assert_eq!(a_owned.missing, a_indexed.missing);
    assert_eq!(owned_sites.len(), 6);
    assert_eq!(owned_sites, indexed_sites);
    let distinct_ids: BTreeSet<_> = indexed_sites
        .iter()
        .filter_map(|s| match *s {
            AdmissionSite::Binding(BindingsId(id)) => Some(id),
            _ => None,
        })
        .collect();
    assert_eq!(distinct_ids.len(), 3);

    // 3. Repeated node-specific refusals (BackgroundImage on Text, row-reverse on ScrollView).
    let (owned, indexed) = build_indexed(Some("bg_image_on_text"));
    let mut sites = Vec::new();
    let a_owned = DYNAMIC
        .admit_on(AdmissionHost::AppKit, &owned, |_, _| {})
        .unwrap();
    let a_indexed = DYNAMIC
        .admit_on(AdmissionHost::AppKit, &indexed, |s, k| {
            if k == "value.style.background_image" {
                sites.push(s);
            }
        })
        .unwrap();
    assert_eq!(
        a_indexed.missing.get("value.style.background_image"),
        Some(&2)
    );
    assert_eq!(a_owned.missing, a_indexed.missing);
    assert_eq!(sites.len(), 2);
    assert!(sites
        .iter()
        .all(|s| matches!(s, AdmissionSite::NodeBinding(NodesId(_), BindingsId(_)))));

    let (owned, indexed) = build_indexed(Some("reverse_scroll"));
    let a_owned = DYNAMIC.admit(&owned).unwrap();
    let a_indexed = DYNAMIC.admit(&indexed).unwrap();
    assert_eq!(a_indexed.missing.get("layout.reverse-scroll"), Some(&2));
    assert_eq!(a_owned.missing, a_indexed.missing);

    // 4. Repeated invalid computed OverflowX reports refused_axes per wire BindingsId.
    let (owned, indexed) = build_indexed(Some("bad_overflow_x"));
    let a_owned = DYNAMIC.admit(&owned).unwrap();
    let a_indexed = DYNAMIC.admit(&indexed).unwrap();
    assert_eq!(a_indexed.missing.get("style-binding.computed"), Some(&2));
    assert_eq!(a_owned.missing, a_indexed.missing);

    // 5. Repeated unlinked product body charges every reference in evaluator.body-unlinked.
    let mut b = PlanBuilder::new(seed.kernel_schema_digest, seed.compiler_identity);
    let t_str = b.primitive(TypeKind::String);
    let init = b.constant(&Value::str("hi"));
    let s = b.slot("label", t_str, init);
    let mut asm = Asm::new();
    asm.load_slot(s);
    let load_label = b.code(asm);
    let root = b.node(NodeType::View as u8, None, None, 0, &[], &[], None);
    let row = [prop(PropId::Text, load_label)];
    for i in 0..10 {
        b.node(NodeType::Text as u8, Some(root), None, i, &row, &[], None);
    }
    let stateful = b.finish().unwrap();
    let a = without_load_slot().admit(&stateful).unwrap();
    assert_eq!(a.missing.get("evaluator.body-unlinked"), Some(&10));
}

fn without_load_slot() -> Links {
    const PROD: Product = Product {
        flex: true,
        grid: true,
        buttons: true,
        bound_edges: &[],
    };
    fn admit_without_load_slot(code: &[u8]) -> bool {
        code.first() != Some(&(Opcode::LoadSlot as u8))
    }
    fn reject_load_slot(code: &[u8]) -> Result<Vec<exact_core_eval::Step>, String> {
        if admit_without_load_slot(code) {
            exact_core_eval::lower(code)
        } else {
            Err("unlinked".into())
        }
    }
    Links {
        product: Some(&PROD),
        body: Bodies {
            admits: Some(admit_without_load_slot),
            lower: reject_load_slot,
        },
        ..DYNAMIC
    }
}

#[test]
fn dormant_tab_checks_shared_styles_once_and_keeps_each_refusal() {
    use std::cell::Cell;
    thread_local! {
        static BINDS: Cell<usize> = const { Cell::new(0) };
    }
    let mut plan = contract::compile(
        r#"routes nav:
  tab home "/"
  tab archive "/archive"
  notfound
component App:
  state wide = false
  view:
    column:
      text "Ready"
      if nav.tab == "archive":
        text "Archived" width=(wide ? 100 : 20)
"#,
    )
    .unwrap();
    let mut node = plan.nodes.iter().last().unwrap();
    assert!(node.arm.is_some());
    let row = node
        .bindings
        .iter()
        .map(|id| plan.binding(id))
        .find(|b| b.is_style(StyleId::Width))
        .unwrap();
    const STYLES: StyleUnit = StyleUnit {
        bind: Some(|p, b, parse, at| {
            BINDS.set(BINDS.get() + 1);
            bind_painted_style(p, b, parse, at)
        }),
        ..*DYNAMIC.styles.unwrap()
    };
    let links = Links {
        styles: Some(&STYLES),
        ..DYNAMIC
    };
    for _ in 0..128 {
        node.order += 1;
        node.bindings.start = plan.bindings.len() as u32;
        node.bindings.len = 1;
        plan.bindings.to_mut().push(row);
        plan.nodes.to_mut().push(node);
    }
    BINDS.set(0);
    let report = links.admit(&plan).unwrap();
    assert!(report.missing.is_empty(), "{:?}", report.missing);
    assert_eq!(report.used["style.width"], 129);
    assert_eq!(BINDS.get(), 1);

    let unlinked = without_load_slot().admit(&plan).unwrap();
    // The guard and all 129 widths read a slot.
    assert_eq!(
        unlinked.missing,
        Counts::from([("evaluator.body-unlinked".into(), 130)])
    );

    let id = plan.bindings.len() - 1;
    plan.bindings.to_mut()[id].id = StyleId::Display as u16;
    let report = links.admit(&plan).unwrap();
    assert_eq!(
        report.missing,
        Counts::from([
            ("regions.style-binding.computed".into(), 1),
            ("style-binding.computed".into(), 1),
        ])
    );

    plan.bindings.to_mut()[id] = row;
    let mut body = plan.code_at(row.expr).to_vec();
    body[1..5].copy_from_slice(&u32::MAX.to_le_bytes());
    plan.bindings.to_mut()[id].expr.offset = plan.code_len() as u32;
    plan.code_mut().extend(body);
    let operand = plan.validate().unwrap_err();
    assert_eq!(
        links.admit(&plan).unwrap_err(),
        format!("invalid format-7 plan: {operand}")
    );
}

#[test]
fn a_product_checks_each_nonempty_range_once_and_counts_every_reference() {
    use exact_plan::ArgsRow;
    thread_local! {
        static CHECKS: std::cell::Cell<usize> = const { std::cell::Cell::new(0) };
    }
    let mut plan = contract::compile(include_str!(
        "../../../core-link/tests/fixtures/state.contract"
    ))
    .unwrap();
    let offset = plan.code.len() as u32;
    plan.code.to_mut().extend([Opcode::Return as u8; 2]);
    let short = Code { offset, len: 1 };
    let long = Code { offset, len: 2 };
    let other = Code {
        offset: offset + 1,
        len: 1,
    };
    plan.args = [short, long, other, short, long]
        .map(|expr| ArgsRow { expr })
        .to_vec();
    let mut ranges = BTreeSet::new();
    plan.each_code(&mut |c| {
        if c.len != 0 {
            ranges.insert((c.offset, c.len));
        }
    });
    let product = Links {
        body: Bodies {
            admits: Some(|wire| {
                assert!(!wire.is_empty());
                CHECKS.set(CHECKS.get() + 1);
                wire != [Opcode::Return as u8; 2]
            }),
            lower: |_| panic!("inspection must not lower steps"),
        },
        product: Some(&Product {
            flex: false,
            grid: false,
            buttons: false,
            bound_edges: &[],
        }),
        ..DYNAMIC
    };
    let dynamic = DYNAMIC.admit(&plan).unwrap();
    CHECKS.set(0);
    let report = product.admit(&plan).unwrap();
    assert_eq!(CHECKS.get(), ranges.len());
    assert_eq!(report.used["opcode.Return"], dynamic.used["opcode.Return"]);
    assert_eq!(
        report.missing,
        Counts::from([("evaluator.body-unlinked".into(), 2)])
    );
}

#[test]
fn property_words_are_required_for_each_binding_that_reads_them() {
    let missing = |node: &str| {
        let plan = contract::compile(&format!("component App:\n  view:\n    {node}\n")).unwrap();
        DYNAMIC
            .admit_linked::<true, { DYNAMIC.selection() & !PROPERTY_WORDS }>(&plan)
            .unwrap()
            .missing
            .get("property-words.unlinked")
            .copied()
            .unwrap_or(0)
    };
    let button = r#"button "OK""#;
    let dialog = r#"dialog id="sheet""#;
    for (node, attribute, required) in [
        (button, r#"-exact-control-size="small""#, true),
        ("view", r#"-exact-press-haptic="none""#, true),
        (dialog, r#"navigationDetent="medium""#, !cfg!(exact_native)),
        (dialog, r#"navigationGrabber="hidden""#, !cfg!(exact_native)),
        ("view", "width=44", false),
    ] {
        assert_eq!(
            missing(&format!("{node} {attribute}")),
            missing(node) + usize::from(required),
            "{attribute}"
        );
    }
}

#[test]
fn fixed_reader_look_only() {
    // Contract restricts hover to paint. Swap the wire rows to put the
    // only transition in a look a resting host ignores.
    let mut plan = contract::compile(
        "component App:\n  view:\n    view transition=\"opacity 200ms linear\":\n      :hover:\n        opacity=0.5\n",
    ).unwrap();
    let look = plan.looks[0].bindings.iter().next().unwrap();
    let resting = plan
        .bindings
        .iter()
        .position(|b| b.is_style(StyleId::Transition))
        .unwrap();
    plan.bindings.to_mut().swap(resting, look.0 as usize);
    let admission = DYNAMIC.admit(&plan).unwrap();
    assert!(!admission.used.contains_key("style.transition"));
    crate::tests::boot(&plan, 1, Default::default()).unwrap();
    assert!(admission.missing.is_empty(), "{:?}", admission.missing);
}

#[cfg(all(not(exact_live_time), not(exact_transitions)))]
#[test]
fn fixed_reader_refusals() {
    for (element, key) in [
        ("time datetime=0 format=\"relative\"", "live-time.unlinked"),
        ("progress start=0 end=1000", "live-time.unlinked"),
        (
            "view transition=\"opacity 200ms linear\"",
            "transitions.unlinked",
        ),
        (
            "view -exact-layout-transition=\"250ms ease-in-out\"",
            "transitions.unlinked",
        ),
    ] {
        let plan = contract::compile(&format!("component App:\n  view:\n    {element}\n")).unwrap();
        let missing = DYNAMIC.admit(&plan).unwrap().missing;
        assert!(missing.contains_key(key), "{element}: {missing:?}");
    }
    let source = include_str!("../../../core-link/tests/fixtures/products/fetch.contract");
    let plan =
        contract::compile(&source.replace("\n\n", "\n  method \"POST\"\n  body json\n\n")).unwrap();
    assert!(DYNAMIC
        .admit(&plan)
        .unwrap()
        .missing
        .contains_key("fetches.body-unlinked"));
}
