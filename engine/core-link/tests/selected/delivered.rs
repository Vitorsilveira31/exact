//! Delivered lists selected by the plans that have one.
use super::*;

/// What a metric column decides is emitted as an answer for each column that has one, and
/// none is taken from the column the building process shows: here a base length an author
/// names on a box. A base length on a corner, or chosen by state, has no place in the
/// links yet, and its plan is refused before a product is built.
/// The path of a delivered list, in the decoder, the regions and the session, is selected by
/// a plan with a keyed region that can match at the list's places, and by no other, and the
/// links name those regions and the resources they read; the regions are the plan's own, with
/// panels where it has them. No product holds the rule that decides it. Seed: the rule that
/// asks for a fetch and a keyed region anywhere in the plan selects it for each of the plans
/// that cannot use it.
#[test]
fn a_delivered_list_is_selected_by_a_plan_that_has_one() {
    let sources = "type Row = {\n  id: number,\n  title: string,\n}\nsource rows() -> Row[]:\n  url \"https://rows.example/rows\"\nsource count() -> number:\n  url \"https://rows.example/count\"\nsource part(id: number) -> Row[]:\n  url \"https://rows.example/{id}\"\n";
    let rooted = |routes: &str, state: &str, root: &str, view: &str| {
        let source = format!("{routes}{sources}component App\n{state}  view\n    {root}\n{view}");
        Plan::decode(&contract::compile(&source).unwrap().encode()).unwrap()
    };
    let app = |routes: &str, state: &str, view: &str| rooted(routes, state, "column", view);
    let list = "  resource list = rows() as shape Row[] else empty()\n";
    let scalar = "  state items = [1, 2]\n  resource n = count() as shape number\n";
    let family = "  state ids = [1, 2]\n  resource parts = part(id) for id in ids as shape Row[]\n";
    let two = format!("{list}  resource more = rows() as shape Row[] else empty()\n");
    let rows = "      for item in list key=item.id\n        text item.title\n";
    let keyed = |key: &str| format!("      for item in list key={key}\n        text item.title\n");
    let unused = [
        (
            "a scalar beside a keyed region",
            app("", scalar, "      text `${n}`\n      for item in items key=item\n        text `${item}`\n"),
        ),
        (
            "a list no region reads",
            app("", &format!("{list}  state items = [1, 2]\n"), "      text `${list.length}`\n      for item in items key=item\n        text `${item}`\n"),
        ),
        (
            "a subject computed from the list",
            app("", list, "      for item in list.filter(i => i.id > 0) key=item.id\n        text item.title\n"),
        ),
        (
            "a branch that asks the list",
            app("", list, "      if list.length > 0\n        text \"some\"\n      for item in [1, 2] key=item\n        text `${item}`\n"),
        ),
        (
            "a family's members",
            app("", family, "      for part in parts key=part.length\n        text `${part.length}`\n"),
        ),
        (
            "a key that branches",
            app("", list, &keyed("(item.id > 5 ? item.id : 0 - item.id)")),
        ),
        (
            "a key that reads the list",
            app("", list, &keyed("(item.id + list.length)")),
        ),
        (
            "a region whose rows are not kept",
            app("", list, "      for n in [1, 2] key=n\n        column\n          for m in [1, 2] key=m\n            text `${m}`\n          for item in list key=item.id\n            text item.title\n"),
        ),
    ];
    let given = "type Row = {\n  id: number,\n  title: string,\n}\ncomponent App:\n  resource list = rows() as shape Row[] else empty()\n  view:\n    column:\n      for item in list key=item.id:\n        text item.title\n";
    let given = Plan::decode(&contract::compile(given).unwrap().encode()).unwrap();
    let selected = |p: &Plan| {
        let links = exact_core_link::emit(p).unwrap();
        let mask = links.split("property_mask: ").nth(1).unwrap();
        let mask: u32 = mask.split(',').next().unwrap().parse().unwrap();
        let named = |call: &str| Some(links.split(call).nth(1)?.split(')').next()?.to_owned());
        assert!(
            !links.contains("delivered_regions"),
            "a product decides nothing"
        );
        (
            mask & exact_core_plan::DELIVERED != 0,
            named("|_, resource| matches!(resource, "),
            links.split("|_, region| match region { ").nth(1).map(|at| {
                let arms = at.split("_ => None").next().unwrap();
                (arms.to_owned(), links.contains("delivered_tabs("))
            }),
            links.contains("exact_core_plan::tab_regions_without_windows::"),
        )
    };
    for (name, plan) in &unused {
        assert_eq!(selected(plan), (false, None, None, false), "{name}");
        assert!(!exact_core_plan::delivers(plan), "{name}");
        let anywhere = !plan.fetches.is_empty() && !plan.regions.is_empty();
        assert!(anywhere, "{name}: the seeded rule selects it");
    }
    // A list no declared source answers, whose decoder is not this one.
    assert_eq!(selected(&given), (false, None, None, false), "a given list");
    let chosen = |resources: &str, arms: &str, tabs: bool| {
        let arms = Some((arms.to_owned(), tabs));
        (true, Some(resources.to_owned()), arms, tabs)
    };
    let panels = "routes nav\n  tab t0 \"/\"\n  tab t1 \"/t1\"\n  notfound\n";
    let plain = app("", list, rows);
    assert_eq!(selected(&plain), chosen("0", "0 => Some(0), ", false));
    // The root keeps a list beside another one of its node, on either side.
    let other = "      for n in [1, 2] key=n\n        text `${n}`\n";
    let first = app("", list, &format!("{rows}{other}"));
    assert_eq!(selected(&first), chosen("0", "0 => Some(0), ", false));
    let second = app("", list, &format!("{other}{rows}"));
    assert_eq!(selected(&second), chosen("0", "1 => Some(0), ", false));
    let window = app(
        "",
        &format!("  state shown = true\n{list}"),
        r#"      if shown
        list listStyle="none" virtualized=true estimated-item-height=24 height=96 width=120
          for item in list key=item.id
            text item.title height=24
"#,
    );
    assert_eq!(selected(&window), chosen("0", "1 => Some(0), ", false));
    let computed = app("", list, &keyed("`k${max(item.id, 2)}`"));
    assert_eq!(selected(&computed), chosen("0", "0 => Some(0), ", false));
    let routed = app(panels, list, rows);
    assert_eq!(
        selected(&routed),
        chosen("0", "0 => Some(0), ", false),
        "no panel"
    );
    // Two resources of one source, each in a kept region, whose one key can use the places:
    // its resource alone asks.
    let nest = |keys: [&str; 2]| {
        let [first, second] = keys;
        app("", &two, &format!("      for n in [1, 2] key=n\n        column\n          for item in list key={first}\n            text item.title\n        column\n          for item in more key={second}\n            text item.title\n"))
    };
    let branching = "(item.id > 5 ? item.id : 0 - item.id)";
    assert_eq!(
        selected(&nest(["item.id", branching])),
        chosen("0", "1 => Some(0), ", false)
    );
    assert_eq!(
        selected(&nest([branching, "item.id"])),
        chosen("1", "2 => Some(1), ", false)
    );
    let both = chosen("0 | 1", "1 => Some(0), 2 => Some(1), ", false);
    assert_eq!(selected(&nest(["item.id", "item.id"])), both);
    let stack = "main navigationKey=`${top(nav).id}` navigationBack=\"back\" position=\"relative\"";
    let pick = format!("{list}  action pick(name: string)\n    nav = select(nav, name)\n");
    let tabbed = |inner: &[&str]| {
        let lines = [
            "      row role=\"tablist\"",
            "        button role=\"tab\" aria-controls=\"panel-t0\" aria-selected=(nav.tab == \"t0\") press=pick(\"t0\")",
            "          text \"0\"",
            "        button role=\"tab\" aria-controls=\"panel-t1\" aria-selected=(nav.tab == \"t1\") press=pick(\"t1\")",
            "          text \"1\"",
            "      for tab in nav.tabs key=tab.name",
            "        column position=\"absolute\" inset=0 role=\"tabpanel\" id=`panel-${tab.name}`",
        ];
        let view = [&lines[..], inner, &[""]].concat().join("\n");
        rooted(panels, &pick, stack, &view)
    };
    // A region reached through a panel is made with the panel's occurrence, shown or not, so
    // none is named: not one that is the only content of a node in the panel. Seed: the same
    // node beside the panel, in the row that holds both, is named, and its resource asks.
    let inner = [
        "          column",
        "            for item in list key=item.id",
        "              text item.title",
    ];
    let reached = (false, None, None, true);
    assert_eq!(selected(&tabbed(&inner)), reached, "a panel's column");
    let deeper = [
        "          column",
        "            column",
        "              for item in list key=item.id",
        "                text item.title",
    ];
    assert_eq!(selected(&tabbed(&deeper)), reached, "a column in it");
    let twice = [
        "          column",
        "            for n in [1, 2] key=n",
        "              column",
        "                for item in list key=item.id",
        "                  text item.title",
    ];
    assert_eq!(selected(&tabbed(&twice)), reached, "a row in it");
    let beside = [
        "          text tab.name",
        "        column",
        "          for item in list key=item.id",
        "            text item.title",
    ];
    let (mask, resources, arms, tabs) = selected(&tabbed(&beside));
    assert_eq!(
        (mask, resources, tabs),
        (true, Some("0".to_owned()), true),
        "panels"
    );
    let (arms, by_tabs) = arms.expect("the region");
    assert!(arms.ends_with("=> Some(0), ") && by_tabs, "{arms}");
    let unkept = tabbed(&[
        "          for item in list key=item.id",
        "            text item.title",
    ]);
    assert_eq!(
        selected(&unkept),
        (false, None, None, true),
        "the arm's root"
    );
    // A virtual list is retained independently, including when its port is the panel.
    let written = |role: &str| {
        let panel = format!("      list virtualized=true height=384 estimated-item-height=48{role}\n        for item in list key=item.id\n          row height=48\n            text item.title\n");
        rooted(panels, &pick, stack, &panel)
    };
    let shown = written(" role=\"tabpanel\" id=\"panel-t0\"");
    assert_eq!(
        selected(&shown),
        (
            true,
            Some("0".into()),
            Some(("0 => Some(0), ".into(), true)),
            false
        ),
        "a panel that owns a retained window"
    );
    assert_eq!(selected(&written("")), chosen("0", "0 => Some(0), ", false));
}

/// A served collection with a mapped field and a two-field key is off the path of a delivered
/// list. Its window's subject is no resource, so no region of its plan matches at places and
/// nothing is selected; its reply is asked for by the collection's own engine, under no
/// capability of a session, and decoded with no held list, so every row is built anew and the
/// answer is the list, which names no place. The window is matched whole. Seeds: the rule that
/// asks for a fetch and a keyed region takes the plan, and the same two fields key a fetched
/// list that is matched at places.
#[test]
fn a_served_collection_with_a_mapped_field_and_two_key_fields_names_no_place() {
    let path = std::path::Path::new(env!("CARGO_MANIFEST_DIR"))
        .join("tests/fixtures/served_two_key.contract");
    let compiled = contract::compile_path_collection_mapped(&path).unwrap();
    let declaration = compiled.plan.declaration();
    assert!(declaration.has_mapped_fields() && declaration.has_composite_key());
    assert_eq!(
        exact_core_link::emit_collection(&compiled.plan),
        "exact_engine_origin::CollectionLinks::FLAT.with_mapped_fields().with_composite_window()"
    );
    let plan = compiled.plan.plan();
    assert_eq!(exact_core_plan::delivered_regions(plan), []);
    assert!(!plan.fetches.is_empty() && !plan.regions.is_empty(), "seed");
    // The same rows as a fetched list, with the same two fields for a key.
    let fetched = "type Product = {\n  org: string,\n  id: number,\n  title: string,\n}\nsource products() -> Product[]:\n  url \"https://products.example/items\"\ncomponent Products:\n  resource items = products() as shape Product[] else empty()\n  view:\n    column:\n      list virtualized=true height=384 estimated-item-height=48 testId=\"items\":\n        for item in items key=`${item.org}:${item.id}`:\n          row height=48:\n            text item.title\n";
    let fetched = contract::compile(fetched).unwrap();
    assert_eq!(exact_core_plan::delivered_regions(&fetched), [(0, 0)]);
    let links = exact_core_link::emit(plan).unwrap();
    for name in ["delivering(", "listing(", "listed("] {
        assert!(!links.contains(name), "{name}");
    }
    let served = declaration.served.as_ref().unwrap();
    let row = &plan.fetches[served.source.0 as usize];
    let ty = plan.sources[row.source.0 as usize].ty;
    let body = br#"[{"org":"a","id":1,"name":"one"},{"org":"b","id":1,"name":"two"}]"#;
    let decode = || {
        let (value, _) =
            exact_core_fetch::decode_bound_mapped(plan, row, ty, &served.field_pointers, body);
        match value {
            Some(Ok(Value::List(rows))) => rows,
            other => panic!("the reply's list, beside no place: {other:?}"),
        }
    };
    let (first, second) = (decode(), decode());
    assert_eq!(first, second);
    for (a, b) in first.iter().zip(second.iter()) {
        let (Value::Record(a), Value::Record(b)) = (a, b) else {
            panic!("a record");
        };
        assert!(!exact_plan::Items::ptr_eq(a, b), "a row no list shares");
    }
    // A session of the plan issues no request, so no reply of the collection is decoded or
    // delivered by one.
    let links = exact_core_link::dynamic(exact_core_plan::StyleColumn::Web);
    let mut s =
        exact_core_plan::boot_selected(plan, 7, Default::default(), "/", 0., links).unwrap();
    assert!(s.take_http().is_empty());
}
