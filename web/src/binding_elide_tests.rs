use super::*;
use crate::plan::Plan;

#[test]
fn seeded_tx_scalar_leaf_elision_and_cost_soundness() {
    let pad: String = (0..45).map(|i| format!("      text \"P{i}\"\n")).collect();
    let src = format!(
        concat!(
            "type Item = {{\n",
            "  id: string,\n",
            "  title: string,\n",
            "  done: bool,\n",
            "  count: number,\n",
            "  tags: string[],\n",
            "}}\n\n",
            "component App\n",
            "  state selected: string = \"a\"\n",
            "  state filterText: string = \"\"\n",
            "  state activeTags: string[] = [\"x\"]\n",
            "  derive expensive = selected == \"a\" ? \"Primary\" : \"Other\"\n",
            "  state items: Item[] = [Item(id=\"a\", title=\"Alpha\", done=false, count=1, tags=[\"x\"])]\n",
            "  action pick(id: string)\n",
            "    selected = id\n",
            "  action setFilter(v: string)\n",
            "    filterText = v\n",
            "  action addItem\n",
            "    items = items.concat([Item(id=\"b\", title=\"Beta\", done=true, count=2, tags=[\"y\"])])\n",
            "  view\n",
            "    column\n",
            "{pad}",
            "      input type=\"text\" value=filterText input=setFilter aria-label=\"Filter\"\n",
            "      button press=addItem\n",
            "        text \"Add\"\n",
            "      for item in items key=item.id\n",
            "        column\n",
            "          text item.title\n",
            "          text (item.id == selected ? \"Selected\" : \"Idle\")\n",
            "          text (item.done ? \"Done\" : \"Open\")\n",
            "          text `${{item.count + 1}}`\n",
            "          text expensive\n",
            "          text (item.tags == activeTags ? \"SameTags\" : \"DiffTags\")\n",
            "          if item.done\n",
            "            text \"StructuralDone\"\n",
            "          button press=pick(item.id)\n",
            "            text \"Pick\"\n",
        ),
        pad = pad,
    );
    let compiled = contract::compile(&src).unwrap();
    let mut plan = Plan::new(&compiled);
    let mut scalar_elided = 0usize;
    let mut derive_refused = 0usize;
    let mut list_eq_refused = 0usize;
    for b in plan.bindings.iter() {
        if b.kind != exact_plan::BindingKind::Prop
            || b.id != exact_kernel_style::PropId::Text as u16
        {
            continue;
        }
        let ops = crate::active::walk(&plan, vec![b.expr]);
        let has_derive = ops.iter().any(|op| op.op == Opcode::LoadDerive);
        let has_eq = ops.iter().any(|op| op.op == Opcode::Eq);
        let is_o1 = is_proven_o1_scalar_leaf(&plan, b.expr);
        if has_derive {
            assert!(
                !is_o1,
                "LoadDerive binding must NOT be elided as O(1) scalar leaf"
            );
            derive_refused += 1;
        } else if has_eq && ops.iter().any(|op| op.op == Opcode::LoadSlot) {
            let is_tags_eq = ops.iter().any(|op| {
                op.op == Opcode::Str
                    && plan
                        .strings
                        .get(op.args[0] as usize)
                        .is_some_and(|s| s == "SameTags")
            });
            if is_tags_eq {
                assert!(
                    !is_o1,
                    "composite list equality (`item.tags == activeTags`) must NOT be elided"
                );
                list_eq_refused += 1;
            } else {
                assert!(
                    is_o1,
                    "scalar equality leaf (`item.id == selected`) must elide"
                );
                scalar_elided += 1;
            }
        } else if !ops.is_empty() && is_o1 {
            scalar_elided += 1;
        }
    }
    assert!(
        scalar_elided >= 4,
        "expected >= 4 O(1) scalar leaves elided, got {scalar_elided}"
    );
    assert_eq!(derive_refused, 1, "expected LoadDerive leaf refused");
    assert_eq!(list_eq_refused, 1, "expected list-equality leaf refused");

    // Looking up a derive owner clones its scope. Keep one copy of the column's input script.
    plan.facts.binding_graph.set(true);
    plan.facts.release_single_session = true;
    let (_, column) = enter_row(&plan, 0, false, &Scope::default(), false).unwrap();
    let column = column.unwrap();
    let owner = column.owner(&plan, None).unwrap();
    assert!(std::ptr::eq(
        column.enclosing_kept.as_deref().unwrap(),
        owner.enclosing_kept.as_deref().unwrap(),
    ));
    // A row with the inputs of the row around it takes no entry of its own.
    let (row, inner) = enter_row(&plan, 0, false, &column, false).unwrap();
    assert!(row.is_none() && inner.is_none());

    // End-to-end release check: O(1) scalar leaves inside `for` omit `kept(` while LoadDerive
    // and list-equality keep `kept(` in the emitted script.
    let dir = tempfile::tempdir().unwrap();
    let out = dir.path().join("out");
    std::fs::write(
        dir.path().join("app.json"),
        r#"{"name":"Elide","app":{"id":"test.elide","name":"Elide"}}"#,
    )
    .unwrap();
    std::fs::write(dir.path().join("app.contract"), src).unwrap();
    let html = crate::tests::publish(dir.path(), &out);
    assert!(
        !html.contains("kept('p") || !html.contains("=>item[1]"),
        "direct scalar field reads inside `for` must not wrap in kept()"
    );
    assert!(
        html.contains("kept("),
        "LoadDerive / list-equality / structural region must still retain kept()"
    );
}

#[test]
fn shared_arithmetic_counts_toward_the_scalar_leaf_limit() {
    let source = r#"type Row = { x: number }
fn score(x: number, y: number) -> number = x * 31 + y * 17 - x % 7
component App:
  state rows = [Row(x=1)]
  view:
    column:
      for row in rows key=row.x:
        text `${score(row.x, 1)}`
        text `${score(row.x, 1) + score(row.x, 2) + score(row.x, 3)}`
"#;
    let compiled = contract::compile(source).unwrap();
    assert_eq!(compiled.functions.len(), 1);
    let plan = Plan::new(&compiled);
    let leaves: Vec<_> = plan
        .bindings
        .iter()
        .filter(|b| {
            b.kind == exact_plan::BindingKind::Prop
                && b.id == exact_kernel_style::PropId::Text as u16
        })
        .map(|b| is_proven_o1_scalar_leaf(&plan, b.expr))
        .collect();
    assert_eq!(leaves, [true, false]);
}

#[test]
fn a_fixed_button_holds_its_literal_caption_in_its_own_entry() {
    // Writing the list gives this small page a binding graph. The page is too small for the
    // release specializations that leave out equal entries by themselves.
    let source = r#"component App
  state count: number = 0
  state busy: bool = false
  state rows: number[] = [1]
  action add
    count = count + 1
    busy = !busy
    rows = rows.concat([2])
  view
    column
      button press=add
        text "Fixed"
      button press=add
        text `Count ${count}`
      button press=add disabled=busy
        text "Busy"
      for row in rows key=row
        text `${row}`
"#;
    let manifest = r#"{"name":"Caption","app":{"id":"test.caption","name":"Caption"}}"#;
    // The column is node 0. Each button is followed by its caption.
    let buttons = [(1, 2), (3, 4), (5, 6)];
    for (development, own_entry) in [(false, [false, true, true]), (true, [true; 3])] {
        let (dir, built) = crate::tests::build_app(manifest, source, development);
        assert_eq!(built.exit_code, 0, "{:?}", built.findings);
        let page = std::fs::read_to_string(dir.path().join("out/index.html")).unwrap();
        for ((button, caption), own) in buttons.into_iter().zip(own_entry) {
            let case = format!("development {development}, button n{button}");
            assert!(page.contains(&format!("kept('n{button}',")), "{case}");
            assert_eq!(page.contains(&format!("kept('n{caption}',")), own, "{case}");
            let entry = page
                .split("function ")
                .find(|body| body.contains(&format!("key:'n{button}'+k")))
                .unwrap();
            let inside = entry.contains(&format!("key:'n{caption}'+k"));
            assert_eq!(inside, !own, "{case}: {entry}");
        }
    }
}

#[test]
fn a_choice_of_literals_keeps_only_the_derived_condition() {
    let compiled = contract::compile(
        r##"fn badge(enabled: bool) -> string = enabled ? "On" : "Off"
component App:
  state count = 1
  state label = "Ready"
  derive available = count > 0
  view:
    column width=(available ? 96 : "100%") color=(available ? none : "#123456"):
      text (available ? "Open" : "Closed")
      text badge(available)
      text (available ? label : "Closed")
"##,
    )
    .unwrap();
    let plan = Plan::new(&compiled);
    let mut scope = Scope::default();
    scope.flat = true;
    let elides = |scope: &Scope, development| {
        plan.bindings
            .iter()
            .filter(|b| !exact_plan::bytecode::is_literal(&plan, plan.code(b.expr)))
            .map(|b| elide_value_binding(&plan, b.expr, scope, development).unwrap())
            .collect::<Vec<_>>()
    };
    assert_eq!(elides(&scope, false), [false; 5]);
    plan.facts.derive_cache.set(true);
    assert_eq!(elides(&Scope::default(), false), [false; 5]);
    assert_eq!(elides(&scope, true), [false; 5]);
    assert_eq!(elides(&scope, false), [true, true, true, true, false]);
}
