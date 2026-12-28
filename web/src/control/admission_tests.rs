use super::*;
use crate::control_emission::pick;

fn class(routes: bool, state: &str, view: &str) -> &'static str {
    let routes = pick(routes, "routes nav\n  home \"/\"\n");
    let source = format!("{routes}component App\n{state}  view\n    column\n{view}");
    let raw = contract::compile(&source).expect(&source);
    for_plan(&Plan::new(&raw)).decision.class
}

const PAIR: &str = "  state a = false\n  state b = false\n  state saved = \"\"\n  action setA(v: bool)\n    a = v\n  action setB(v: bool)\n    b = v\n  action save\n    saved = `${a},${b}`\n";
const TEXT: &str = "  state name = \"\"\n  state saved = \"\"\n  action save\n    saved = name\n";
const SAVE: &str = "      button \"Save\" press=save\n";

fn boxes(second: &str) -> String {
    format!("      input type=\"checkbox\" checked=a change=setA aria-label=\"A\"\n{second}{SAVE}")
}

#[test]
fn a_page_of_plain_controls_is_admitted_routed_or_not() {
    let plain = boxes("      input type=\"checkbox\" checked=b change=setB aria-label=\"B\"\n");
    assert_eq!(class(true, PAIR, &plain), "choices");
    assert_eq!(class(false, PAIR, &plain), "choices");
    let field = format!("  action edit(v: string)\n    name = v\n{TEXT}");
    let view = format!("      input value=name input=edit aria-label=\"Name\"\n{SAVE}");
    assert_eq!(class(true, &field, &view), "editors");
    assert_eq!(class(false, &field, &view), "editors");
    assert_eq!(class(true, TEXT, SAVE), "no-reader");
}

#[test]
fn a_numeric_range_binds_its_slot_through_the_string_conversion() {
    let state = "  state amount = 1\n  state saved = 0\n  action edit(v: number)\n    amount = v\n  action save\n    saved = amount\n";
    let view =
        format!("      input type=\"range\" value=amount input=edit aria-label=\"Amount\"\n{SAVE}");
    assert_eq!(class(true, state, &view), "choices");
    let offset = view.replace("value=amount", "value=(amount + 1)");
    assert_eq!(class(true, state, &offset), "indirect-binding");
}

/// Each clause of the definition refuses the page that fails it alone.
#[test]
fn each_clause_refuses_a_control_that_is_not_plain() {
    let second = |rest: &str| {
        boxes(&format!(
            "      input type=\"checkbox\" checked=b change=setB aria-label=\"B\"{rest}\n"
        ))
    };
    let plain = second("");
    let no_change = plain.replace(" change=setB", "");
    let check = |clause, state: &str, view: &str| {
        assert_eq!(class(true, state, view), clause, "{state}{view}");
    };
    let disabled = second(" disabled=a");
    check("dependent-attribute", PAIR, &disabled);
    assert_eq!(class(false, PAIR, &disabled), "dependent-attribute");
    check("dependent-attribute", PAIR, &second(" inert=a"));
    for (clause, ancestor) in [
        ("dependent-presence", "if !a"),
        ("dependent-ancestor", "column inert=a"),
    ] {
        let nested = boxes(&format!(
            "      {ancestor}\n        input type=\"checkbox\" checked=b change=setB aria-label=\"B\"\n"
        ));
        check(clause, PAIR, &nested);
    }
    check(
        "shared-slot",
        PAIR,
        &plain.replace("checked=b", "checked=a"),
    );
    check(
        "indirect-binding",
        PAIR,
        &plain.replace("checked=b", "checked=(!b)"),
    );
    let foreign = PAIR.replace(
        "    saved = `${a},${b}`\n",
        "    saved = `${a},${b}`\n    b = false\n",
    );
    check("foreign-writer", &foreign, &plain);
    for body in ["    if v\n      b = v\n", "    b = v\n    saved = \"b\"\n"] {
        check("reader-form", &PAIR.replace("    b = v\n", body), &plain);
    }
    let no_writer = PAIR.replace("  action setB(v: bool)\n    b = v\n", "");
    check("reader-form", &no_writer, &no_change);
    check("foreign-writer", PAIR, &no_change);
    let derived = format!("  derive shown = a\n{}", PAIR.replace("${a},", "${shown},"));
    check("gesture-derive", &derived, &plain);
    check("unrecorded-choice", PAIR, &plain.replace(SAVE, ""));
    let field = format!("  action edit(v: string)\n    name = v\n{TEXT}");
    let view = format!("      input value=name input=edit press=save aria-label=\"Name\"\n{SAVE}");
    assert_eq!(class(true, &field, &view), "gesture-target");
    // A text field read only by `change` is refused, routed or not; one read at input
    // as well is plain.
    let offered = view.replace(" input=edit press=save", " change=edit");
    assert_eq!(class(true, &field, &offered), "change-only-text");
    assert_eq!(class(false, &field, &offered), "change-only-text");
    let both = view.replace(" input=edit press=save", " input=edit change=edit");
    assert_eq!(class(true, &field, &both), "editors");
    let refuses = format!("  state zero = 0\n  action edit(v: string)\n    name = v\n    saved = `${{1 / zero}}`\n{TEXT}");
    let view = format!("      input value=name input=edit aria-label=\"Name\"\n{SAVE}");
    assert_eq!(class(true, &refuses, &view), "reader-form");
}

/// A slot a recorded press assigns changes during a replay as a control's slot does.
#[test]
fn a_press_that_assigns_state_a_control_depends_on_is_refused() {
    let state = PAIR
        .replace(
            "    saved = `${a},${b}`\n",
            "    saved = `${a},${b}`\n    busy = true\n",
        )
        .replace("  state saved", "  state busy = false\n  state saved");
    let view = boxes(
        "      input type=\"checkbox\" checked=b change=setB disabled=busy aria-label=\"B\"\n",
    );
    assert_eq!(class(true, &state, &view), "dependent-attribute");
    let state = format!("  action go\n    nav = push(nav, \"/\")\n{PAIR}");
    let view = boxes("      button \"Go\" press=go\n");
    assert_eq!(class(true, &state, &view), "dependent-presence");
}

/// The plain build line of a page with these two checkboxes.
fn terminal(second: &str) -> String {
    let dir = tempfile::tempdir().unwrap();
    let manifest = r#"{"name":"Note","app":{"id":"dev.exact.fixture.note","name":"Note"}}"#;
    std::fs::write(dir.path().join("app.json"), manifest).unwrap();
    let source = format!("routes nav\n  home \"/\"\ncomponent App\n  state a = false\n  state b = false\n  state saved = false\n  action edit(v: bool)\n    a = v\n  action other(v: bool)\n    b = v\n  action save\n    saved = a\n  view\n    column\n      input type=\"checkbox\" checked=a change=edit aria-label=\"A\"\n      input type=\"checkbox\" checked={second} aria-label=\"B\"\n      button \"Save\" press=save\n");
    std::fs::write(dir.path().join("app.contract"), source).unwrap();
    let built = crate::build(&crate::tests::options(dir.path(), &dir.path().join("site")));
    assert_eq!(built.exit_code, 0, "{:?}", built.findings);
    built.text
}

#[test]
fn the_terminal_describes_early_presses_only_outside_admission() {
    let shared = terminal("a change=edit");
    let (built, note) = shared.split_once('\n').expect(&shared);
    assert!(built.starts_with("Built "), "{shared}");
    assert!(note.starts_with("note: early presses in "), "{shared}");
    assert!(note.contains("index.html"), "{shared}");
    let own = terminal("b change=other");
    assert!(own.starts_with("Built ") && !own.contains('\n'), "{own}");
}

#[test]
fn an_indirect_model_is_located_at_the_first_written_value_in_its_own_file() {
    let fixture = tempfile::tempdir().unwrap();
    let dir = fixture.path();
    std::fs::write(
        dir.join("app.json"),
        r#"{"name":"Note","app":{"id":"dev.exact.fixture.note","name":"Note"}}"#,
    )
    .unwrap();
    std::fs::write(
        dir.join("app.contract"),
        "use Fields from \"./fields.contract\"\ncomponent App\n  view\n    Fields()\n",
    )
    .unwrap();
    let component = r#"component Fields
  state draft = ""
  action edit(v: string)
    draft = v
  view
    column
      input aria-label="First" value=draft input=edit
      input aria-label="Älpha" value=(draft == "" ? "empty" : draft) input=edit
      input aria-label="Last" value=(draft == "" ? "empty" : draft) input=edit
"#;
    std::fs::write(dir.join("fields.contract"), component).unwrap();
    let file = format!(
        "{}/fields.contract",
        dir.file_name().unwrap().to_str().unwrap()
    );
    let expected = component
        .lines()
        .nth(7)
        .unwrap()
        .split_once("value=")
        .unwrap()
        .0
        .chars()
        .count()
        + 1;
    for development in [false, true] {
        let built = crate::build(&crate::Build {
            app: dir.into(),
            out: dir.join(format!("site-{development}")),
            development,
            fragment: None,
        });
        assert_eq!(built.exit_code, 0, "{:?}", built.findings);
        let needs = &built.result["control_needs"]["index.html"];
        assert_eq!(needs["early_input"]["class"], "indirect-binding");
        let source = &needs["early_input_source"];
        assert_eq!(source["file"], file);
        assert_eq!(source["line"], 8);
        assert_eq!(source["column"], expected);
        assert_eq!(
            &component[source["start"].as_u64().unwrap() as usize
                ..source["end"].as_u64().unwrap() as usize],
            "value"
        );
    }
}

/// A publisher built without the admitted writer cannot publish unnoticed (LLP
/// 1172.011.000 §9): every rule's decision, an admitted class's included, is outside
/// admission with the one clause that names the build, so every document with a decision
/// gets a note whose fix is the build's; and the result is headed by the same words. Seeds,
/// each refused: the ordinary publisher's decision of an admitted class has no clause and
/// no note, and its result carries no mark.
#[test]
fn seeded_publisher_without_the_admitted_writer_says_so_of_every_document() {
    let rules: Vec<Rule<'static>> = serde_json::from_str(include_str!("admission.json")).unwrap();
    assert!(rules.iter().any(|rule| !rule.awaited));
    let mut seeded = 0;
    for rule in &rules {
        let decision = decide(rule, Some(WRITER_ABSENT));
        assert_eq!(decision.clause, Some(WRITER_ABSENT), "{}", rule.class);
        let note = notes([("index.html", &decision)].into_iter());
        let expected = format!("\nnote: early-control-interference in index.html ({}: {WRITER_ABSENT}): published without ordered early input; {REBUILD}", rule.class);
        assert_eq!(note, expected);
        let ordinary = decide(rule, None);
        assert_eq!(ordinary.clause, rule.clause, "{}", rule.class);
        assert_eq!(ordinary.awaited.is_some(), rule.awaited, "{}", rule.class);
        if !rule.awaited {
            assert_eq!(notes([("index.html", &ordinary)].into_iter()), "");
            seeded += 1;
        }
    }
    assert_eq!(seeded, 4, "the admitted classes");
    let headed = |absent| {
        let (mut text, mut result) = ("Built 1 file".to_owned(), serde_json::json!({"closure": 1}));
        mark(&mut text, &mut result, absent);
        (text, serde_json::to_string(&result).unwrap())
    };
    assert_eq!(
        headed(None),
        ("Built 1 file".into(), r#"{"closure":1}"#.into())
    );
    let (text, result) = headed(Some(WRITER_ABSENT));
    assert_eq!(text, format!("{WRITER_ABSENT}\nBuilt 1 file"));
    assert!(
        result
            .starts_with(r#"{"admitted_control_writer":"absent: this publisher was built without"#),
        "{result}"
    );
    // This test binary is the ordinary publisher.
    assert_eq!(absent(), None);
}

/// A refused operation's result is null, and a publisher without the admitted writer
/// leaves it null: the text's first line says what the build is. Seed, refused: the
/// mark written into a null result, which makes a refusal read as a result.
#[test]
fn seeded_mark_leaves_a_refused_result_null() {
    let (mut text, mut result) = ("refused".to_owned(), serde_json::Value::Null);
    mark(&mut text, &mut result, Some(WRITER_ABSENT));
    assert_eq!(text, format!("{WRITER_ABSENT}\nrefused"));
    assert!(result.is_null(), "{result}");
}

fn check_route(base: &Plan, url: &str, class: &str, refused: bool) {
    let runner = base.boot(url).unwrap();
    let mut plan = Plan::for_projection(base, runner.plan());
    plan.facts.route_arms = Some(crate::regions::selection(base, &runner)).into();
    assert_eq!(for_plan(&plan).decision.class, class, "{url}");
    assert_eq!(outside(&plan), refused, "{url}");
}

#[test]
fn seeded_route_scoped_and_mutation_then_admission() {
    let with_then = concat!(
        "type Reply = {\n  ok: bool,\n}\n",
        "source sendVip(email: string) -> Reply:\n  url \"https://example.test/vip\"\n  method \"POST\"\n  body json\n",
        "routes nav\n  home \"/\" render=build\n  other \"/other\" render=build\n",
        "component App\n",
        "  state email = \"\"\n",
        "  state other = \"\"\n",
        "  state sent = false\n",
        "  mutation vip as shape Reply then afterVip\n",
        "  action editEmail(v: string)\n    email = v\n",
        "  action editOther(v: string)\n    other = v\n",
        "  action submitVip\n    send vip = sendVip(email)\n",
        "  action afterVip\n    sent = true\n    email = \"\"\n",
        "  view\n    column\n",
        "      if top(nav).name == \"home\"\n",
        "        input value=email input=editEmail aria-label=\"Email\"\n",
        "        button \"Join\" press=submitVip\n",
        "      if top(nav).name == \"other\"\n",
        "        input value=other input=editOther aria-label=\"A\"\n",
        "        input value=other input=editOther aria-label=\"B\"\n",
    );
    let raw = contract::compile(with_then).unwrap();
    let base = Plan::new(&raw);
    assert_eq!(for_plan(&base).decision.class, "shared-slot");

    check_route(&base, "/", "editors", false);
    check_route(&base, "/other", "shared-slot", true);

    let sync_clear = with_then.replace(
        "button \"Join\" press=submitVip",
        "button \"Join\" press=submitVip\n        button \"Reset\" press=afterVip",
    );
    let raw_sync = contract::compile(&sync_clear).unwrap();
    check_route(&Plan::new(&raw_sync), "/", "foreign-writer", true);
}

#[test]
fn seeded_cold_absent_modal_control_exclusion() {
    let base_src = concat!(
        "routes nav\n  home \"/\" render=build\n  order \"/order\" render=build\n",
        "component App\n",
        "  state activeItemId = \"\"\n",
        "  state modifierNotes = \"\"\n",
        "  state customerName = \"\"\n",
        "  state showCheckout = true\n",
        "  state placed = \"\"\n",
        "  derive activeItem = activeItemId == \"\" ? none : some(activeItemId)\n",
        "  action openItem(id: string)\n    activeItemId = id\n    modifierNotes = \"\"\n",
        "  action editNotes(v: string)\n    modifierNotes = v\n",
        "  action editName(v: string)\n    customerName = v\n",
        "  action toggleCheckout\n    showCheckout = !showCheckout\n",
        "  action submitOrder\n    placed = customerName\n",
        "  view\n    column\n",
        "      if top(nav).name == \"home\"\n",
        "        text \"Home\"\n",
        "      if top(nav).name == \"order\"\n",
        "        button \"Customize\" press=openItem(\"d0\")\n",
        "        input value=customerName input=editName aria-label=\"Customer name\"\n",
        "        button \"Place Order\" press=submitOrder\n",
        "        match activeItem\n",
        "          case some(item)\n",
        "            input value=modifierNotes input=editNotes aria-label=\"Notes\"\n",
        "          case none\n",
        "            column\n",
    );
    let check_order = |source: &str, class, refused| {
        let raw = contract::compile(source).unwrap();
        check_route(&Plan::new(&raw), "/order", class, refused);
    };
    check_order(base_src, "editors", false);
    let always_visible = base_src.replace(
            "        match activeItem\n          case some(item)\n            input value=modifierNotes input=editNotes aria-label=\"Notes\"\n          case none\n            column\n",
            "        input value=modifierNotes input=editNotes aria-label=\"Notes\"\n",
        );
    check_order(&always_visible, "foreign-writer", true);
    let conditional = base_src.replace(
            "        input value=customerName input=editName aria-label=\"Customer name\"\n",
            "        button \"Toggle\" press=toggleCheckout\n        if showCheckout\n          input value=customerName input=editName aria-label=\"Customer name\"\n",
        );
    check_order(&conditional, "dependent-presence", true);
}
