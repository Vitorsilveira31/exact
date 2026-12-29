use super::*;

#[test]
fn state_distinguishes_expanded_collapsed_omitted_and_live_off() {
    let src = r#"
component App
  view
    view
      text "Open" aria-expanded=true
      text "Closed" aria-expanded=false
      text "Plain"
      text "Muted" aria-live="off"
"#;
    let plan = Plan::decode(&contract::compile(src).unwrap().encode()).unwrap();
    let session = crate::boot(&plan, 1, Default::default()).unwrap();
    let reader = session.reader();
    let state_of = |label: &str| {
        for i in 0..reader.len() {
            if let Some(node) = reader.node_at(i) {
                if node.text == label {
                    return state(&node.properties).authored.0;
                }
            }
        }
        panic!("missing node {label}");
    };
    let bit = |prop_name: &str, word: &str| {
        let prop_id = catalog::PROPS
            .iter()
            .find(|row| row.1 == prop_name)
            .expect("prop ordinal")
            .0;
        catalog::STATES
            .iter()
            .find(|row| row.0 == prop_id && row.2 == word)
            .expect("state bit")
            .1
    };
    let expanded = bit("accessibilityExpanded", "");
    let collapsed = bit("accessibilityExpanded", "false");
    let live_off = bit("accessibilityLive", "off");
    let live_polite = bit("accessibilityLive", "polite");
    let live_assertive = bit("accessibilityLive", "assertive");

    assert_eq!(state_of("Open") & (expanded | collapsed), expanded);
    assert_eq!(state_of("Closed") & (expanded | collapsed), collapsed);
    assert_eq!(state_of("Plain") & (expanded | collapsed), 0);
    assert_eq!(
        state_of("Muted") & (live_off | live_polite | live_assertive),
        live_off
    );
}

#[test]
fn a_vertical_splitter_carries_focus_orientation_and_a_fraction_of_its_range() {
    let src = r#"component App
  view
    column
      view role="separator" tabindex=0 aria-orientation="vertical" aria-valuemin=20 aria-valuemax=100 aria-valuenow=40
      view role="separator" aria-orientation="horizontal"
      view tabindex=-1 disabled=true
"#;
    let plan = Plan::decode(&contract::compile(src).unwrap().encode()).unwrap();
    let session = crate::boot(&plan, 1, Default::default()).unwrap();
    let reader = session.reader();
    let vertical = catalog::STATES
        .iter()
        .find(|row| row.2 == "vertical")
        .unwrap()
        .1;
    let rows: Vec<_> = (0..reader.len())
        .filter_map(|i| {
            let p = reader.node_at(i)?.properties;
            let mut authored = (0, 0);
            let count = crate::state::work_tests::allocations(|| authored = state(&p).authored);
            assert_eq!(count, 0);
            Some((flags(&p, 0, [1, 2]), authored))
        })
        .collect();
    assert_eq!(
        rows[rows.len() - 3..],
        [
            (1, (vertical | catalog::VALUED, 250_000)),
            (0, (0, 0)),
            (3, (0, 0))
        ]
    );
}

#[test]
fn binding_ordinals_select_the_named_rules_without_allocating() {
    use crate::state::work_tests::allocations;
    let mut b = BindingsRow {
        kind: BindingKind::Prop,
        id: 0,
        expr: Default::default(),
        written: true,
    };
    for (kind, rows) in [
        (BindingKind::Style, catalog::STYLES),
        (BindingKind::Prop, catalog::PROPS),
    ] {
        b.kind = kind;
        for id in 0..=rows.last().unwrap().0 {
            b.id = id;
            let key = crate::binding_name(&b);
            let named = support::lookup(&key);
            assert_eq!(support::binding(kind, id), named, "{key}");
            let expected = named.or_else(|| crate::terminal_style(&key));
            let mut actual = None;
            let count = allocations(|| actual = rule_of(&b, None));
            assert_eq!(actual, expected, "{key}");
            if named.is_some() {
                assert_eq!(count, 0, "{key}");
            }
            if kind == BindingKind::Style {
                if let Some(style) = crate::vocab::StyleId::from_bit(id.into()) {
                    assert_eq!(support::style_name(id), Some(style.name()));
                    let mut operand = None;
                    let count = allocations(|| operand = crate::style_operand(style));
                    assert_eq!(operand, expected.and_then(Lower::style), "{key}");
                    assert_eq!(count, 0, "{key}");
                }
            }
        }
        b.id = u16::MAX;
        assert_eq!(rule_of(&b, None), None);
    }
}

#[test]
#[cfg(exact_invokers)]
fn interestfor_tables_and_invoker_selection_follow_the_product() {
    let plan = contract::compile(
        r#"component App:
  view:
    column:
      button "Help" interestfor="tip"
      text "More" id="tip" popover="hint"
"#,
    )
    .unwrap();
    let id = exact_schema::PropId::Interestfor as u16;
    let selected = cfg!(any(not(exact_core_product), exact_interest));
    assert_eq!(
        (
            catalog::name(catalog::PROPS, id).is_some(),
            support::carried(id).is_some(),
            crate::native_tables::uses_invokers(&plan)
        ),
        (selected, selected, selected)
    );
}

#[test]
#[cfg(exact_invokers)]
fn element_actions_select_the_invoker_tables() {
    let plan = contract::compile(
        r#"component App:
  state plays = 0
  action play:
    plays = plays + 1
  view:
    column:
      text "Sentence" aria-actions="listen"
      button "Listen" id="listen" press=play
"#,
    )
    .unwrap();
    let id = exact_schema::PropId::AccessibilityActions as u16;
    assert!(catalog::name(catalog::PROPS, id).is_some());
    assert!(support::carried(id).is_some());
    assert!(crate::native_tables::uses_invokers(&plan));
    assert!(crate::needs_property_words_for(&plan, true));
    assert!(crate::access_actions(&plan) && !crate::needs_dialogs(&plan));
}

#[test]
fn decoration_json_rejects_a_non_finite_offset_before_encoding() {
    use exact_plan::Value;
    let encode = |start, end| {
        let span = Value::record(vec!["tag".into(), Value::Number(start), Value::Number(end)]);
        decoration_json(&Value::record(vec!["🌊".into(), Value::list(vec![span])]))
    };
    assert_eq!(encode(-1., 2.5).as_deref(), Some(r#"["🌊",[["tag",0,2]]]"#));
    assert_eq!(encode(f64::NAN, 2.), None);
    assert_eq!(encode(0., f64::INFINITY), None);
}

#[test]
fn faces_keep_their_written_fields_and_refuse_another_shape() {
    use exact_plan::Value;
    let face = |label: &str, name: &str| {
        let fields = ["[1](rank:key)", label, "", "", "", "", "", name];
        Value::record(fields.map(Value::from).to_vec())
    };
    let json = |faces| crate::atoms::faces_json(&Value::list(faces));
    assert_eq!(json(vec![]).as_deref(), Some("[]"));
    assert_eq!(
        json(vec![face("a\"b", "Rank one"), face("", "")]).as_deref(),
        Some(
            r#"[{"source":"[1](rank:key)","label":"a\"b","ariaLabel":"Rank one"},{"source":"[1](rank:key)"}]"#
        )
    );
    assert_eq!(json(vec![Value::record(vec!["one".into()])]), None);
    assert_eq!(crate::atoms::faces_json(&"text".into()), None);
}

#[test]
fn a_text_popover_takes_no_room_however_it_mounts() {
    let tip = r#"text "More about this" id="tip" popover="hint""#;
    let page = |body: &str| {
        format!(
            r#"component App
  state shown = true
  view
    column
      button "Help" height=30
      {body}
      text "Next"
"#
        )
    };
    let sources = [
        page(tip),
        page(&format!("for k in [\"a\"] key=k\n        {tip}")),
        page(&format!("if shown\n        {tip}")),
        page("Tip()") + &format!("component Tip\n  view\n    {tip}\n"),
    ];
    for column in [crate::StyleColumn::Neutral, crate::StyleColumn::Mac] {
        for source in &sources {
            let plan = contract::compile(source).unwrap_or_else(|e| panic!("{e:?}: {source}"));
            let links = crate::Links {
                style_column: Some(column),
                ..crate::tests::DYNAMIC
            };
            let space = exact_core::layout_seam::Constraints::new(400 * 64, 300 * 64);
            let session = crate::boot_selected(&plan, 1, space, "/", 0., links).unwrap();
            let scene = session.reader();
            let at = |text: &str| {
                let mut nodes = (0..scene.len()).filter_map(|i| scene.node_at(i));
                nodes.find(|n| n.text == text).unwrap().layout.unwrap().rect
            };
            assert_eq!(at("Next").y, 30 * 64, "{source}");
            assert!(at("More about this").width > 0, "{source}");
        }
    }
}

#[test]
fn a_status_button_takes_no_room_only_where_the_host_shows_it_elsewhere() {
    let source = r#"component App
  view
    column gap=8
      text "First" height=20
      button "Item" -exact-menu="status" width=30 height=30
      text "Next" height=20
"#;
    let plan = contract::compile(source).unwrap();
    let place = |columns| {
        let links = crate::Links {
            columns: Some(columns),
            ..crate::tests::DYNAMIC
        };
        let space = exact_core::layout_seam::Constraints::new(400 * 64, 300 * 64);
        let session = crate::boot_selected(&plan, 1, space, "/", 0., links).unwrap();
        let scene = session.reader();
        let nodes = (0..scene.len()).filter_map(|i| scene.node_at(i));
        let boxes: Vec<_> = nodes
            .filter_map(|n| Some((n.text, n.layout?.rect)))
            .collect();
        let next = boxes.iter().find(|(text, _)| *text == "Next").unwrap().1.y;
        let kept = boxes
            .iter()
            .any(|(_, r)| (r.width, r.height) == (30 * 64, 30 * 64));
        (next, kept)
    };
    assert_eq!(place(&crate::COLUMNS), ((20 + 8 + 30 + 8) * 64, true));
    assert_eq!(
        place(&const { crate::COLUMNS.with_status_items() }),
        ((20 + 8) * 64, true)
    );
}
