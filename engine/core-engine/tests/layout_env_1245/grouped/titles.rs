//! The title that the separator under a grouped row starts at.
use super::*;
use exact_core_plan::{
    presentation::{resolve, GROUPED_TITLE},
    BindingKey,
};

/// The `testId`s of the titles that `row` marks, in a list of `style`.
fn marked(row: &str, style: &str) -> Vec<String> {
    let row: String = row.lines().map(|l| format!("          {l}\n")).collect();
    let plan = compile(&format!(
        "style Tile:\n  width=36\n  height=36\ncomponent App:\n  state on = true\n  view:\n    list listStyle=\"{style}\":\n      section:\n        row:\n{row}"
    ));
    resolve(&plan)
        .iter()
        .filter(|(_, policy)| policy.grouped_edges == GROUPED_TITLE)
        .map(|(id, _)| {
            let node = plan.node(exact_plan::NodesId(*id));
            let ids = node.bindings.iter().map(|b| plan.binding(b));
            let mut ids = ids.filter(|b| b.is_prop(exact_schema::PropId::TestId));
            ids.next().unwrap().direct_text(&plan).unwrap().to_owned()
        })
        .collect()
}

#[test]
fn a_title_after_artwork_starts_the_line() {
    let art = "view width=36 height=36 background-color=\"AccentColor\"";
    let text = "text \"Vocabulary\" testId=\"title\"";
    let column = "column testId=\"title\":\n  text \"Vocabulary\"\n  text \"12 cards\"";
    let mark: &[&str] = &["title"];
    for (row, titles) in [
        (format!("{art}\n{text}"), mark),
        (format!("{art}\n{column}"), mark),
        (format!("image \"/cover.png\" width=24\n{column}"), mark),
        // The value moves with the title into a box of the sheet.
        (format!("{art}\n{text}\ntext \"12\""), mark),
        // The initials of an avatar are not the title.
        (format!("view class=Tile:\n  text \"AB\"\n{column}"), mark),
        (
            format!("if on:\n  {art}\nimage \"symbol:star\"\n{text}"),
            mark,
        ),
        (
            format!(
                "{art}\nif on:\n  text \"A\" testId=\"yes\"\nelse:\n  text \"B\" testId=\"no\""
            ),
            &["yes", "no"],
        ),
        // The host places these lines itself.
        (text.into(), &[]),
        (format!("{text}\n{art}"), &[]),
        (format!("image \"symbol:star\"\n{text}"), &[]),
        // With a control or a second text in front, no part is the title alone.
        (format!("button \"Play\"\n{art}\n{text}"), &[]),
        (format!("{art}\nbutton \"Play\"\n{text}"), &[]),
        (format!("{art}\nview:\n  text \"New\"\n{text}"), &[]),
        // A box that holds a control is no artwork, whatever its size.
        (
            format!("view class=Tile:\n  row:\n    button \"Play\"\n{text}"),
            &[],
        ),
    ] {
        assert_eq!(marked(&row, "inset-grouped"), titles, "{row}");
    }
    // A section without a card has no lines.
    let bare = compile(&format!(
        "component App:\n  view:\n    list listStyle=\"plain\":\n      section background-color=\"transparent\":\n        row:\n          {art}\n          {text}\n"
    ));
    assert!(resolve(&bare)
        .iter()
        .all(|(_, policy)| policy.grouped_edges & GROUPED_TITLE == 0));
}

/// The edges of each row that its author has, as the hosts read them.
#[cfg(all(exact_native, exact_host_appkit))]
fn edges<const N: usize>(
    engine: &mut CoreEngine,
    scene: &mut Snapshot,
    rows: [&str; N],
) -> [u32; N] {
    sync_snapshot(engine, scene);
    rows.map(|name| {
        // A swipe has the row's place in the card.
        let mut id = node_id(engine, name);
        loop {
            match scene.row::<exact_scene::Site>(id) {
                Some((site, _)) if site.grouped_edges & 1 != 0 => return site.grouped_edges & 6,
                _ => id = scene.parent(id).unwrap(),
            }
        }
    })
}

#[cfg(all(exact_native, exact_host_appkit))]
#[test]
fn a_computed_zero_border_hides_a_line_only_while_it_is_there() {
    let plan = compile(
        r#"
component App:
  state joined = false
  action toggle:
    joined = !joined
  action remove:
    joined = false
  view:
    column:
      button "Join" press=toggle testId="toggle"
      list listStyle="inset-grouped" height=400:
        section:
          row border-bottom-width=(joined ? 0 : none) testId="deck":
            text "Vocabulary"
          row border-top-width=(joined ? 0 : none) border-bottom-width=0 testId="next":
            text "Grammar"
          row delete=remove border-bottom-width=(joined ? 0 : none) testId="gone":
            text "Verbs"
          row:
            text "Last"
"#,
    );
    let mut engine = CoreEngine::new(&plan, 1, host(sample_at(402., 874.).viewport())).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    for expected in [[0, 4, 0], [4, 6, 4], [0, 4, 0]] {
        let rows = ["deck", "next", "gone"];
        assert_eq!(edges(&mut engine, &mut scene, rows), expected);
        press_toggle(&mut engine);
    }
}

#[cfg(all(exact_native, exact_host_appkit))]
#[test]
fn none_leaves_the_edge_free_and_a_swipe_takes_each_spelling_of_no_border() {
    for (border, taken) in [
        ("border-bottom-width=none", 0),
        ("border-bottom-style=none", 0),
        ("border-top-width=(on ? none : none)", 0),
        ("border-bottom-width=0", 4),
        ("border-bottom-width=\"0rem\"", 4),
        ("border-bottom-style=\"none\"", 4),
        ("border-bottom=\"none\"", 4),
        ("border-width=0", 6),
        ("border-top-style=(on ? \"none\" : none)", 2),
        ("border-top-style=(on ? none : \"none\")", 0),
    ] {
        let plan = compile(&format!(
            r#"
component App:
  state on = true
  action remove:
    on = false
  view:
    list listStyle="inset-grouped" height=400:
      section:
        row {border} testId="plain":
          text "Grammar"
        row delete=remove {border} testId="swiped":
          text "Verbs"
        row:
          text "Last"
"#
        ));
        let mut engine = CoreEngine::new(&plan, 1, host(sample_at(402., 874.).viewport())).unwrap();
        engine.open("/").unwrap();
        let edges = edges(&mut engine, &mut Snapshot::default(), ["plain", "swiped"]);
        assert_eq!(edges, [taken; 2], "{border}");
    }
}
