//! What `lower-termination-bound` tells an author: what happens and where, at how many rows,
//! and which derive is charged again for each item.

fn warnings(src: &str) -> Vec<String> {
    let file = contract_syntax::parse(src).expect("source must parse");
    let checked =
        contract_types::check(&file, contract_lower::tags::style).expect("source must type-check");
    let analysis = contract_analyze::check(&checked).expect("source must analyze");
    let (plan, mapped) = contract_lower::lower_all(
        &checked,
        &analysis,
        None,
        true,
        contract_lower::Profile::Web,
        None,
    )
    .expect("source must lower");
    contract_lower::termination::plan_warnings_mapped(&plan, mapped.as_ref().unwrap())
        .into_iter()
        .map(|w| w.message)
        .collect()
}

const NATIVE: &str = "On iOS, macOS, Android, Linux and Windows";

#[test]
fn a_list_that_the_device_bounds_has_no_warning() {
    let source = r#"type Box = { width: number }
type View = { anyPointer: string[], segments: Box[] }
component App:
  resource view = exactViewport() as shape View
  view:
    column:
      text (view.anyPointer.includes("coarse") ? "Touch" : "Mouse")
      text (view.segments.some(s => s.width > 300) ? "Wide" : "Narrow")
"#;
    assert_eq!(warnings(source), [""; 0]);
}

#[test]
fn the_row_count_is_where_a_scan_for_each_row_passes_the_limit() {
    let app = |body: &str| {
        format!(
            r#"type Row = {{ id: string, tags: string[] }}
type Page = {{ rows: Row[], total: number }}
source rows() -> Row[]:
  url "https://rows.example/rows"
source page() -> Page:
  url "https://rows.example/page"
component App:
  resource items = rows() as shape Row[] else empty()
  resource more = rows() as shape Row[] else empty()
  resource sheet = page() as shape Page
  derive shown = {body}
  view:
    text `${{shown}}`
"#
        )
    };
    // `some` maps n rows and then looks through n answers, so doing it for each of n rows
    // takes n(2n + 1) steps, which passes 65,536 at 181 rows.
    for (body, at) in [
        (
            "items.map(i => i.id).length",
            " at about 65,000 rows of `items`;",
        ),
        (
            "items.filter(i => items.some(j => j.id == i.id)).length",
            " at about 180 rows of `items`;",
        ),
        (
            "items.filter(i => more.some(j => j.id == i.id)).length",
            " once `items` and `more` have about 180 rows each;",
        ),
        (
            "sheet.rows.map(i => i.id).length",
            " once a list in `sheet` has about 65,000 rows;",
        ),
        // The tags of each row are a second length that nothing relates to the rows.
        (
            "items.filter(i => i.tags.some(t => t == i.id)).length",
            " once a list is long enough;",
        ),
    ] {
        let found = warnings(&app(body));
        let start =
            format!("{NATIVE} the page can stop updating{at} a published web page only gets slow.");
        assert!(
            found.iter().any(|w| w.starts_with(&start)),
            "{body}: {found:#?}"
        );
    }
}

#[test]
fn a_bounded_app_reads_how_many_times_over_and_the_derive_charged_for_each_item() {
    let app = |found: &str| {
        format!(
            r#"type Row = {{ id: number, text: string }}
fn among(terms: Row[450], text: string) -> Row[450] = terms.filter(t => text.includes(t.text))
component App:
  state on = false
  state rows: Row[200] = []
  state terms: Row[450] = []
  action start:
    on = !on
  view:
    column:
      button "Start" press=start
      if on:
        Desk(rows=rows, terms=terms)

component Desk(rows: Row[200], terms: Row[450]):
  derive whole = rows.map(r => r.text).join(" ")
  derive found = {found}
  view:
    text `${{found.length}} of ${{whole.length}}`
"#
        )
    };
    let read = warnings(&app("terms.filter(t => whole.includes(t.text))"));
    let of_found = read.iter().find(|w| w.contains("derive `found`")).unwrap();
    // 450 terms, each with one step and the 400 of `whole`.
    for part in [
        "In the worst case derive `found` takes 180,450 list steps. The limit is 65,536.",
        "Derive `whole` is charged again for each item",
        "Pass its value as an argument of a `fn`",
    ] {
        assert!(of_found.contains(part), "missing {part:?}: {of_found}");
    }
    assert!(of_found.starts_with(NATIVE), "{of_found}");
    assert_eq!(warnings(&app("among(terms, whole)")), [""; 0]);
}

#[test]
fn an_action_that_joins_lists_stops_on_the_web_too() {
    let app = |write: &str| {
        format!(
            "component App:\n  state items: string[] = []\n  action add:\n    items = {write}\n  view:\n    button `${{items.length}}` press=add\n"
        )
    };
    let joined = &warnings(&app("items.concat([\"a\"])"))[0];
    assert!(
        joined.starts_with("On every platform an action can stop and undo its changes at about"),
        "{joined}"
    );
    let mapped = &warnings(&app("items.map(i => i.trim())"))[0];
    assert!(mapped.starts_with(NATIVE), "{mapped}");
}

/// Each reading of a component's derive costs its steps again, also where the value is kept.
#[test]
fn a_derive_read_again_in_one_text_is_named_with_the_function_that_reads_it_once() {
    let app = |uses: &str| {
        format!(
            r#"type Tool = {{ id: string, copies: number }}
fn words(count: number, total: number, pages: number) -> string = `${{count}} chosen, ${{total}} ${{total == 1 ? "label" : "labels"}}, ${{pages}} ${{pages == 1 ? "page" : "pages"}}`
component App:
  state tools: Tool[120] = []
  state ids: string[120] = []
  view:
    Labels(tools=tools, ids=ids)

component Labels(tools: Tool[120], ids: string[120]):
  state perCopy = false
  derive chosen = tools.filter(t => ids.includes(t.id))
  derive total = perCopy ? sum(chosen.map(t => t.copies)) : chosen.length
  derive pages = ceil(total / 24)
  action flip:
    perCopy = !perCopy
  view:
    column:
      button "Per copy" press=flip
      text {uses}
"#
        )
    };
    let read = r#"`${chosen.length} chosen, ${total} ${total == 1 ? "label" : "labels"}, ${pages} ${pages == 1 ? "page" : "pages"}`"#;
    let found = warnings(&app(read));
    let [text] = &found[..] else {
        panic!("{found:#?}")
    };
    for part in [
        " takes 73,560 list steps. The limit is 65,536.",
        " It reads derive `total` 2 times and derive `pages` 2 times, and each reading is charged in full. Pass each value once, as an argument of a `fn` that does the rest.",
    ] {
        assert!(text.contains(part), "missing {part:?}: {text}");
    }
    assert_eq!(
        warnings(&app("words(chosen.length, total, pages)")),
        [""; 0]
    );
    // A branch that may not run is no second reading.
    let branches = "(perCopy ? `${chosen.map(t => ids.includes(t.id)).length} ${total}` : `${total} ${pages} ${chosen.map(t => tools.map(u => u.copies).length).length} ${ids.map(i => tools.map(u => u.copies).length).length}`)";
    let once = warnings(&app(branches));
    assert!(
        once.len() == 1 && !once[0].contains("It reads"),
        "{once:#?}"
    );
}
