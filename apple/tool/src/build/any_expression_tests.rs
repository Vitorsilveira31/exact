//! `host.ios.updates` in a release and in the record of what it linked.
use super::*;
use core_product::{Own, Selected};
use exact_core_link::Reach;
use exact_plan::Plan;

#[path = "../../../../plan/build/product.rs"]
#[allow(dead_code)]
mod product;

fn app(condition: &str) -> Plan {
    contract::compile(&format!(
        "component App:\n  state count = 1\n  view:\n    column padding-top=24:\n      text ({condition} ? \"Today\" : \"Away\")\n"
    ))
    .unwrap()
}

/// The generated links and the record of a release of `plan`.
fn release(plan: &Plan, any: bool) -> (String, BuildRecord) {
    let mut own = Selected::of(&BuildAction::LinkOwn(Own::Core));
    own.config.any_expression = any;
    let (mut header, mut registry) = (String::new(), String::new());
    own.register(
        plan,
        None,
        false,
        false,
        false,
        false,
        &mut header,
        &mut registry,
    )
    .unwrap();
    let record = BuildRecord::new(b"release", None, own.delivery.take().unwrap());
    (own.links.take().unwrap(), record)
}

fn missing(record: &BuildRecord, plan: &Plan) -> usize {
    let mut count = 0;
    record.each_missing(plan, |_| count += 1).unwrap();
    count
}

#[test]
fn seeded_the_setting_links_every_reader_that_an_expression_needs() {
    let plan = app("count == 1");
    let (own, any) = (release(&plan, false).0, release(&plan, true).0);
    assert_eq!(
        own,
        exact_core_link::emit_uikit(&plan, false, false, false, false).unwrap()
    );
    let selected = product::Selection::fixed(&any);
    let readers = [
        ("functions", selected.functions),
        ("scalars", selected.scalars),
        ("zones", selected.zones),
        ("dates", selected.dates),
        ("send_keys", selected.send_keys),
        ("shared_derives", selected.shared_derives),
    ];
    for (name, linked) in readers {
        assert!(linked, "{name}");
    }
    use exact_plan::code_links::{FILE_SIZES, FULL_DATES};
    for marker in [FULL_DATES, FILE_SIZES, "with_timer_delays("] {
        assert!(any.contains(marker), "{marker}");
        assert!(!own.contains(marker), "{marker}");
    }
    // The style parser stays out of a release.
    assert!(any.contains("lower: exact_core_eval::lower"));
    assert!(!any.contains("exact_core_link::"));
}

#[test]
fn seeded_a_record_names_every_instruction_and_misses_one_that_is_left_out() {
    let plan = app("count == 1");
    let next = app("count > 0 && count < 3");
    assert_eq!(missing(&release(&plan, false).1, &next), 1);
    let mut record = release(&plan, true).1;
    assert_eq!(missing(&record, &next), 0);
    assert!(record.links.bodies.is_empty());
    let names = &mut record.links.any_expression.as_mut().unwrap().instructions;
    let at = names.binary_search(&"opcode.Lt".to_owned()).unwrap();
    names.remove(at);
    assert_eq!(missing(&record, &next), 1);
}

#[test]
fn a_record_leaves_out_instructions_whose_table_the_build_cannot_read() {
    let names = |plan| Reach::instructions(plan);
    let plain = names(&app("count == 1"));
    assert!(plain.is_sorted());
    let absent = ["opcode.CallActionProp", "opcode.HasMoreResource"];
    for name in absent {
        assert!(!plain.contains(&name.to_owned()), "{name}");
    }
    for op in exact_plan::Opcode::ALL {
        let name = exact_core_link::instruction(op, None);
        let table = op.requires_pages() || absent.contains(&name.as_str());
        let call = op == exact_plan::Opcode::Call;
        assert_eq!(plain.contains(&name), !table && !call, "{name}");
    }
    // The compiler writes the functions that take a callback as instructions.
    let calls: Vec<_> = exact_plan::Stdlib::ALL
        .into_iter()
        .filter(|&f| {
            let name = exact_core_link::instruction(exact_plan::Opcode::Call, Some(f));
            !plain.contains(&name)
        })
        .map(|f| f.name())
        .collect();
    assert_eq!(calls, ["map", "filter", "querySelectorAll", "sharedFiles"]);
}

#[test]
fn the_setting_takes_one_spelling() {
    let read = |updates: serde_json::Value| {
        let mut manifest = contract::Manifest::default();
        manifest.json = serde_json::json!({"host": {"ios": {"updates": updates}}});
        manifest.updates_use_any_expression("ios")
    };
    assert_eq!(read(serde_json::json!({"expressions": "any"})), Ok(true));
    for wrong in [
        serde_json::json!({"expressions": true}),
        serde_json::json!({"expressions": "any", "styles": "any"}),
        serde_json::json!({}),
        serde_json::json!("any"),
    ] {
        let why = read(wrong).unwrap_err();
        assert!(why.starts_with("host.ios.updates takes"), "{why}");
    }
}

/// The installed core compares the same list.
#[test]
fn seeded_a_record_names_what_native_code_covers() {
    let app = |state: &str, view: &str| {
        contract::compile(&format!(
            "component App:\n  state count = 1\n{state}  action more:\n    count = 2\n  view:\n    column:\n      button \"More\" aria-label=\"More\" press=more\n      text (count == 1 ? \"Today\" : \"Away\")\n{view}"
        ))
        .unwrap()
    };
    let record = release(&app("", ""), true).1;
    let update = root().join("engine/core-products/fixtures/any-expression.contract");
    let update = contract::compile_path(&update).unwrap();
    assert_eq!(record.missing_kinds(&update, None).unwrap(), [""; 0]);
    for (state, view, kind) in [
        ("", "      text \"New\" testId=\"new\"\n", None),
        (
            "",
            "      input aria-label=\"Name\"\n",
            Some("node.TextInput"),
        ),
        (
            "",
            "      input type=\"date\" aria-label=\"Day\"\n",
            Some("prop.type.date"),
        ),
        (
            "",
            "      text:\n        text \"a\"\n        text \"b\" padding-left=4\n",
            Some("layout.run-padding"),
        ),
        (
            "",
            "      if count > 1:\n        text \"Two\"\n",
            Some("regions.kind.when"),
        ),
        (
            "",
            "      for i in [count] key=i:\n        text `${i}`\n",
            Some("regions.kind.each"),
        ),
        (
            "",
            "      button \"B\" press=more disabled=(count > 1)\n",
            Some("prop.disabled"),
        ),
        (
            "",
            "      button \"B\" press=more longpress=more\n",
            Some("handlers.event.longpress"),
        ),
        (
            "  task tick mount:\n    every(1000, more)\n",
            "",
            Some("timers.interval_ms"),
        ),
        (
            "  action go:\n    openURL(\"https://example.com\")\n",
            "      button \"Go\" press=go\n",
            Some("command.openURL"),
        ),
    ] {
        let missing = record.missing_kinds(&app(state, view), None).unwrap();
        match kind {
            Some(kind) => assert!(
                missing.iter().any(|name| name == kind),
                "{kind}: {missing:?}"
            ),
            None => assert!(missing.is_empty(), "{missing:?}"),
        }
    }
}

/// A collection's archive has no record. Its flags name the readers.
#[test]
fn seeded_the_setting_opens_a_collections_archive() {
    let update = root().join("engine/core-products/fixtures/any-expression.contract");
    let mut needs = exact_core_link::archive_code(&contract::compile_path(&update).unwrap());
    // The compiler shares no function body in a collection.
    needs.functions = false;
    let own = exact_core_link::archive_code(&app("count == 1"));
    let lacks = |archive: exact_plan::code_links::Archive| {
        let (needs, has) = (needs.to_string(), archive.to_string());
        let has: Vec<_> = has.split('+').collect();
        let lacks = needs.split('+').skip(1).filter(|flag| !has.contains(flag));
        lacks.map(str::to_owned).collect::<Vec<_>>()
    };
    assert_eq!(lacks(own), ["dates", "full-dates", "file-sizes"]);
    assert!(lacks(own.with_any_expression()).is_empty());
}

#[test]
fn only_a_release_with_a_dial_links_the_dial_reader() {
    use exact_plan::code_links::{DIALS, THEME_MODES};

    for (path, follows) in [
        ("apps/hello/app.contract", false),
        ("engine/core-products/fixtures/dials/app.contract", true),
    ] {
        let plan = contract::compile_path(&root().join(path)).unwrap();
        let links = release(&plan, false).0;
        let archive = exact_core_link::archive_code(&plan);
        assert_eq!(links.contains(DIALS), follows);
        assert_eq!(links.contains(THEME_MODES), follows);
        assert_eq!(archive.to_string().ends_with("+theme-modes+dials"), follows);
        assert_eq!(archive.dials, follows);
    }
}

fn saved_record(plan: &Plan, any: bool) -> BuildRecord {
    let record = release(plan, any).1;
    serde_json::from_slice(&serde_json::to_vec(&record).unwrap()).unwrap()
}

#[test]
fn a_swipe_toggle_needs_row_reporting_even_with_another_toggle() {
    let source = include_str!("../../tests/delivery/search.contract");
    let before = contract::compile(source).unwrap();
    let next = contract::compile(&source.replace("delete=go", "delete=go toggle=changed")).unwrap();
    for any in [true, false] {
        let old = saved_record(&before, any);
        assert_eq!(missing(&old, &next), 0);
        assert_eq!(
            old.missing_kinds(&next, None).unwrap(),
            ["handlers.swipe-toggle"]
        );
        assert!(saved_record(&next, any)
            .missing_kinds(&next, None)
            .unwrap()
            .is_empty());
    }
}

fn check_control(before: &Plan, next: &Plan, kind: &str) {
    let mut manifest = signed::Fixture::new().manifest(&[]);
    let error = check_ios_update(Some(before), next, &manifest).unwrap_err();
    assert!(error.contains(kind), "{error}");
    check_ios_update(Some(next), next, &manifest).unwrap();
    manifest.linked_capabilities = ios_needs(next);
    assert!(manifest
        .linked_capabilities
        .iter()
        .any(|name| name.ends_with(kind)));
    check_ios_update(Some(before), next, &manifest).unwrap();
}

#[test]
fn inline_and_standalone_presses_need_their_own_presenters_even_with_other_buttons() {
    let source = r#"component App:
  state count = 1
  action more:
    count = 2
  view:
    column:
      button "More" role="button" press=more
      text "More"
      text:
        text "See "
        text "more"
"#;
    let before = contract::compile(source).unwrap();
    for (label, kind) in [
        ("more", "layout.run-control"),
        ("More", "layout.text-control"),
    ] {
        let text = format!("text {label:?}");
        let next = contract::compile(
            &source.replace(&text, &format!("{text} role=\"button\" press=more")),
        )
        .unwrap();
        check_control(&before, &next, kind);
        for any in [true, false] {
            let old = saved_record(&before, any);
            assert_eq!(missing(&old, &next), 0);
            assert_eq!(old.missing_kinds(&next, None).unwrap(), [kind]);
            assert!(saved_record(&next, any)
                .missing_kinds(&next, None)
                .unwrap()
                .is_empty());
        }
    }
}

#[test]
fn a_fixed_evaluator_can_reuse_every_body_for_a_first_input() {
    let source = r#"component App:
  state count = 1
  action more:
    count = 2
  view:
    column:
      button "Name" aria-label="Name" press=more
"#;
    let before = contract::compile(source).unwrap();
    let next = contract::compile(&format!("{source}      input aria-label=\"Name\"\n")).unwrap();
    check_control(&before, &next, "node.TextInput.field");
    let mut old = saved_record(&before, false);
    assert_eq!(missing(&old, &next), 0);
    assert_eq!(
        old.missing_kinds(&next, None).unwrap(),
        ["node.TextInput", "node.TextInput.field"]
    );
    assert!(saved_record(&next, false)
        .missing_kinds(&next, None)
        .unwrap()
        .is_empty());
    old.links.kinds = None;
    let legacy: BuildRecord = serde_json::from_slice(&serde_json::to_vec(&old).unwrap()).unwrap();
    assert!(legacy
        .missing_kinds(&next, None)
        .unwrap_err()
        .contains("Rebuild"));
    let mut archive = core_archive::CoreArchivePlan::default();
    archive.uikit.delivery_check = true;
    let links = archive
        .emit_links(&before, false, None, &mut Default::default())
        .unwrap();
    assert!(links.contains(exact_plan::code_links::KINDS));
    assert!(!links.contains("node.TextInput"));
    assert!(!links.contains("lower: exact_core_eval::lower"));
}

#[test]
fn a_color_well_and_a_text_field_need_distinct_presenters() {
    let input = |ty: &str| {
        contract::compile(&format!(
            "component App:\n  view:\n    input {ty}aria-label=\"Name\"\n"
        ))
        .unwrap()
    };
    let color = input("type=\"color\" ");
    let field = input("");
    for (before, next, kind) in [
        (&color, &field, "node.TextInput.field"),
        (&field, &color, "node.TextInput.color"),
    ] {
        check_control(before, next, kind);
        for any in [true, false] {
            let old = saved_record(before, any);
            let missing = old.missing_kinds(next, None).unwrap();
            assert!(missing.iter().any(|name| name == kind), "{missing:?}");
            assert!(old.missing_kinds(before, None).unwrap().is_empty());
        }
    }
}
