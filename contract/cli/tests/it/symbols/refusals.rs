//! The symbols of a program that the check refuses.

use super::*;

#[test]
fn a_syntax_refusal_in_one_file_keeps_the_symbols_of_what_parsed() {
    let f = Fixture::new("partial-syntax");
    let app = "use Row from \"./row.contract\"\ncomponent App\n  state count = 0\n  view\n    column\n      text `${count}`\n      Row(label=\"x\")\n";
    let row = "component Row\n  props\n    label: string\n  state taps = 0\n  action tap\n    taps = = 1\n  action reset\n    taps = 0\n  view\n    button press=reset\n      text label\n";
    f.write("row.contract", row);
    let root = f.write("app.contract", app);
    let graph = refused(&root, &["tap"]);
    assert!(graph["errors"][0]["file"]
        .as_str()
        .unwrap()
        .ends_with("row.contract"));
    for (kind, name) in [
        ("component", "App"),
        ("state", "count"),
        ("component", "Row"),
        ("prop", "label"),
        ("state", "taps"),
        ("action", "reset"),
    ] {
        definition(&graph, kind, name, None);
    }
    let edges = |name: &str, line: usize| -> Vec<&str> {
        at_line(&graph, name, line)
            .iter()
            .map(|r| target(&graph, r)["kind"].as_str().unwrap())
            .collect()
    };
    assert_eq!(edges("count", 6), ["state"]);
    assert_eq!(edges("Row", 7), ["component"]);
    assert_eq!(edges("label", 7), ["prop"]);
    assert_eq!(edges("taps", 8), ["state"]);
    assert_eq!(edges("reset", 10), ["action"]);
    assert_eq!(edges("label", 11), ["prop"]);
}

#[test]
fn a_program_that_does_not_load_keeps_each_file_that_parsed() {
    let f = Fixture::new("partial-load");
    // A `use` that names no file: the root and its members file still read.
    let more = f.write(
        "more.contract",
        "members App\n  derive doubled = 2\n  derive twice = doubled * 2\n",
    );
    let root = f.write(
        "app.contract",
        "use Row from \"./missing.contract\"\ncomponent App\n  state count = 0\n  members \"./more.contract\"\n  view\n    text `${count} ${doubled}`\n    Row()\n",
    );
    let graph = refused(&root, &[]);
    assert_eq!(
        graph["errors"][0]["id"], "contract-use-unreadable",
        "{graph}"
    );
    definition(&graph, "component", "App", None);
    assert_eq!(edges(&graph, "count", 6), ["state"]);
    assert!(at_line(&graph, "Row", 7).is_empty());
    // No edge leaves a file when the program does not load.
    assert!(at_line(&graph, "doubled", 6).is_empty());
    let more = more.canonicalize().unwrap();
    let more = more.to_string_lossy();
    let doubled = definition(&graph, "derive", "doubled", None);
    assert_eq!(
        (doubled["file"].as_str(), doubled["component"].as_str()),
        (Some(more.as_ref()), Some("App"))
    );
    assert_eq!(edges(&graph, "doubled", 3), ["derive"]);
    let components = defs(&graph).iter().filter(|d| d["kind"] == "component");
    assert_eq!(components.count(), 1, "{graph}");

    // An imported file whose first component's view is refused: it has no
    // symbols, and the root and the files after it keep theirs.
    let broken = f.write(
        "row.contract",
        "component Row\n  props\n    label: string\n  view\n    text = =\n",
    );
    let label = f.write("label.contract", "fn label(n: number) -> string = `${n}`\n");
    let root = f.write(
        "app.contract",
        "use Row from \"./row.contract\"\nuse label from \"./label.contract\"\ncomponent App\n  state count = 0\n  view\n    text label(count)\n    Row(label=\"x\")\n",
    );
    let graph = refused(&root, &[]);
    let broken = broken.canonicalize().unwrap();
    assert!(defs(&graph)
        .iter()
        .chain(refs(&graph))
        .all(|s| s["file"] != broken.to_string_lossy().as_ref()));
    assert_eq!(edges(&graph, "count", 6), ["state"]);
    assert!(at_line(&graph, "label", 6).is_empty());
    assert!(at_line(&graph, "Row", 7).is_empty());
    let function = definition(&graph, "fn", "label", None);
    assert_eq!(
        function["file"],
        label.canonicalize().unwrap().to_string_lossy().as_ref()
    );
}

#[test]
fn a_name_declared_twice_in_one_scope_has_no_edge() {
    let f = Fixture::new("partial-twice");
    let source = "component App\n  state count = 0\n  state count = 1\n  state other = 0\n  derive shown = 1\n  action shown\n    other = 2\n  view\n    text `${count} ${shown} ${other}`\n";
    let root = f.write("app.contract", source);
    let graph = refused(&root, &[]);
    let twice = defs(&graph).iter().filter(|d| d["name"] == "count").count();
    assert_eq!(twice, 2, "{graph}");
    definition(&graph, "derive", "shown", None);
    definition(&graph, "action", "shown", None);
    assert!(at_line(&graph, "count", 9).is_empty(), "{graph}");
    assert!(at_line(&graph, "shown", 9).is_empty(), "{graph}");
    assert_eq!(edges(&graph, "other", 9), ["state"]);
    assert_eq!(edges(&graph, "other", 7), ["state"]);
}

#[test]
fn a_refused_member_hides_its_name_in_its_own_component_only() {
    let f = Fixture::new("partial-scope");
    let source = "component App\n  state count = 0\n  view\n    text `${count}`\n    Row()\n\ncomponent Row\n  state count = 0\n  state taps = 0\n  action count\n    taps = = 1\n  action go\n    let count = 5\n    taps = count\n  view\n    button press=go\n      text `${count}`\n";
    let root = f.write("app.contract", source);
    let graph = refused(&root, &[]);
    // Another component's member and a local keep their edges.
    assert_eq!(edges(&graph, "count", 4), ["state"]);
    assert_eq!(edges(&graph, "count", 14), ["local"]);
    assert_eq!(edges(&graph, "go", 16), ["action"]);
    // In Row, `count` may be the refused action.
    assert!(at_line(&graph, "count", 17).is_empty(), "{graph}");
}

#[test]
fn a_refused_shape_or_function_leaves_the_others_their_edges() {
    let f = Fixture::new("partial-declarations");
    let source = "type Good = {\n  x: number,\n}\ntype Bad = {\n  y: Missing,\n}\nfn add(a: number, b: number) -> number = a + b\nfn bad(a: number) -> string = a\ncomponent App:\n  derive sum = add(1, 2)\n  derive good = Good(x=1)\n  derive odd = bad(1)\n  view:\n    text `${sum}`\n";
    let root = f.write("app.contract", source);
    let graph = refused(&root, &[]);
    assert_eq!(edges(&graph, "add", 10), ["fn"]);
    assert_eq!(edges(&graph, "Good", 11), ["shape"]);
    assert_eq!(edges(&graph, "x", 11), ["field"]);
    assert!(at_line(&graph, "bad", 12).is_empty(), "{graph}");
    definition(&graph, "fn", "bad", None);
    definition(&graph, "shape", "Bad", None);
}

#[test]
fn a_fn_that_calls_t_keeps_its_edges_when_something_else_is_refused() {
    let f = Fixture::new("partial-strings");
    f.write("strings/en.json", r#"{ "hi": "Hello" }"#);
    let source = "fn greeting() -> string = t(\"hi\")\ncomponent App:\n  view:\n    text greeting()\n    text nope\n";
    let root = f.write("app.contract", source);
    let graph = refused(&root, &[]);
    assert_eq!(edges(&graph, "greeting", 4), ["fn"], "{graph}");
}

#[test]
fn a_type_refusal_keeps_what_names_alone_resolve() {
    let f = Fixture::new("partial-types");
    let source = "type Item = {\n  label: string,\n}\ncomponent App:\n  state count = 0\n  state item = Item(label=\"a\")\n  action bump:\n    count = \"many\"\n  view:\n    button press=bump:\n      text item.label\n";
    let root = f.write("app.contract", source);
    let graph = refused(&root, &[]);
    assert!(graph["errors"][0]["id"]
        .as_str()
        .unwrap()
        .starts_with("type-"));
    let edges = |name: &str, line: usize| -> Vec<&str> {
        at_line(&graph, name, line)
            .iter()
            .map(|r| target(&graph, r)["kind"].as_str().unwrap())
            .collect()
    };
    definition(&graph, "action", "bump", None);
    definition(&graph, "field", "label", Some("Item"));
    assert_eq!(edges("Item", 6), ["shape"]);
    assert_eq!(edges("label", 6), ["field"]);
    assert_eq!(edges("count", 8), ["state"]);
    assert_eq!(edges("bump", 10), ["action"]);
    assert_eq!(edges("item", 11), ["state"]);
    // A field read is resolved through the type the check inferred, which
    // a refused check may have inferred wrongly: it has no edge.
    assert_eq!(edges("label", 11), Vec::<&str>::new());
}

#[test]
fn an_unresolved_name_has_no_reference_and_the_rest_resolve() {
    let f = Fixture::new("partial-unknown");
    let source = "component App\n  state label = \"a\"\n  derive broken = missing\n  view\n    text `${label} ${broken}`\n";
    let root = f.write("app.contract", source);
    let graph = refused(&root, &["missing"]);
    assert!(graph["errors"][0]["message"]
        .as_str()
        .unwrap()
        .contains("missing"));
    assert_eq!(at_line(&graph, "label", 5).len(), 1);
    assert_eq!(
        target(&graph, at_line(&graph, "broken", 5)[0])["kind"],
        "derive"
    );
}

#[test]
fn a_refusal_in_a_members_file_keeps_its_other_members() {
    let f = Fixture::new("partial-members");
    let more = f.write(
        "more.contract",
        "members App\n  derive doubled = count * 2\n  action broken\n    count = = 2\n",
    );
    let root = f.write(
        "app.contract",
        "component App\n  state count = 1\n  members \"./more.contract\"\n  view\n    text `${count} ${doubled}`\n",
    );
    let graph = refused(&root, &["broken"]);
    let more = more.canonicalize().unwrap();
    let more = more.to_string_lossy();
    assert_eq!(graph["errors"][0]["file"], more.as_ref());
    let doubled = definition(&graph, "derive", "doubled", None);
    assert_eq!(doubled["file"], more.as_ref());
    let read = refs(&graph)
        .iter()
        .find(|r| r["name"] == "count" && r["file"] == more.as_ref())
        .unwrap_or_else(|| panic!("{graph}"));
    assert_eq!(target(&graph, read)["line"], 2);
    assert_eq!(target(&graph, at_line(&graph, "doubled", 5)[0]), doubled);
}

#[test]
fn a_program_with_no_refusal_prints_exactly_its_definitions_and_references() {
    let f = Fixture::new("whole");
    let root = f.write("app.contract", SOURCE);
    let (code, graph, stderr) = cli(&root);
    assert_eq!((code, stderr.as_str()), (Some(0), ""));
    let keys: Vec<_> = graph.as_object().unwrap().keys().collect();
    assert_eq!(keys, ["definitions", "references"]);
    assert!(defs(&graph).iter().all(|d| d.get("type").is_none()));
    assert_eq!(
        serde_json::to_string(&graph).unwrap(),
        contract::symbols_json(&root, None).unwrap()
    );
}
