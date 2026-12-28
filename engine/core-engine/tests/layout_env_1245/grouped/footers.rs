//! A section's conditional labels: their space and the field beside them.
use super::*;

/// Two sections with the same label, the second the list's last.
fn source(list: &str, section: &str, label: &str) -> String {
    let heading = label.starts_with("header");
    let lines: String = label.lines().map(|l| format!("          {l}\n")).collect();
    let (header, footer) = if heading {
        (lines.as_str(), "")
    } else {
        ("", lines.as_str())
    };
    format!(
        r#"
style Tight:
  margin-bottom=4
style TightTop:
  margin-top=4

component App:
  state name = ""
  state problem: option<string> = none
  action edit(v: string):
    name = v
    problem = v == "taken" ? some("That name is taken") : none
  view:
    list {list} testId="list":
      for s in range(2) key=s:
        section testId=`section-${{s}}` {section}:
{header}          row:
            input value=name input=edit aria-label="Deck name" testId=`field-${{s}}`
{footer}"#
    )
}

/// Where the sections stand, and how far the list scrolls.
fn places(engine: &mut CoreEngine, scene: &Snapshot) -> ([[f32; 2]; 2], Option<f32>) {
    let list = node_id(engine, "list");
    let sections = ["section-0", "section-1"].map(|name| {
        let id = node_id(engine, name);
        let frame = scene.window_frame(id).unwrap();
        [frame.1, frame.3]
    });
    let extent = scene.row::<exact_scene::ScrollExtent>(list);
    (sections, extent.map(|(row, _)| row.height))
}

fn open(source: &str, column: Column) -> (CoreEngine, Snapshot) {
    let mut inputs = host(sample_at(390., 800.).viewport());
    inputs.column = column;
    let mut engine = CoreEngine::new(&compile(source), 1, inputs).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    sync_snapshot(&mut engine, &mut scene);
    (engine, scene)
}

fn enter(engine: &mut CoreEngine, scene: &mut Snapshot, node: u32, text: &str) {
    let text = text.into();
    let edit = exact_engine_api::Event::Text { node, text };
    assert_eq!(engine.post(edit), Verdict::Queued);
    assert_eq!(engine.run(), Verdict::Accepted);
    sync_snapshot(engine, scene);
}

#[test]
fn a_header_appears_above_the_same_field_and_leaves_no_gap() {
    let form = |style: &str, margin: &str, header: &str| {
        format!(
            r#"component App:
  state name = ""
  view:
    list listStyle="{style}" height=70 testId="list":
      section testId="section-0" {margin}:
{header}
        row:
          input bind=name aria-label="Deck name" testId="field"
      section testId="section-1":
{header}
        row:
          text "Review settings"
"#
        )
    };
    for column in [Column::Ios, Column::Mac, Column::Web] {
        for (style, margin, label) in [
            ("inset-grouped", "", "header"),
            ("grouped", "", "header"),
            ("plain", "", "header"),
            ("grouped compact", "", "header"),
            ("inset-grouped", "margin-top=18", "header"),
            ("grouped", "", "header margin-top=16"),
        ] {
            let open = |header: &str| open(&form(style, margin, header), column);
            let fixed = |header: &str| {
                let (mut engine, scene) = open(header);
                places(&mut engine, &scene)
            };
            let bare = fixed("");
            let titled = fixed(&format!(
                "        {label}:\n          text \"Deck details\""
            ));
            assert_ne!(bare, titled);
            let (mut engine, mut scene) = open(&format!(
                "        {label}:\n          if name == \"に\":\n            text \"Deck details\"\n          elif name != \"\":\n            text \"Deck details\""
            ));
            let field = node_id(&mut engine, "field");
            assert_eq!(places(&mut engine, &scene), bare);
            for (text, expected) in [("に", titled), ("日本", titled), ("", bare)] {
                enter(&mut engine, &mut scene, field, text);
                assert_eq!(node_id(&mut engine, "field"), field);
                assert_eq!(
                    places(&mut engine, &scene),
                    expected,
                    "{column:?} {style} {margin} {text}"
                );
            }
        }
    }
}

#[test]
fn a_conditional_header_uses_the_section_gap_when_a_margin_clears() {
    for column in [Column::Ios, Column::Mac, Column::Web] {
        for margin in [
            "margin-top=(s == 1 ? 4 : none)",
            "class=(s == 1 ? TightTop : none)",
        ] {
            check_header(column, "listStyle=\"grouped\"", margin);
        }
    }
}

#[test]
fn a_virtualized_plain_list_tracks_a_conditional_header() {
    check_header(
        Column::Ios,
        "listStyle=\"plain\" virtualized=true estimated-item-height=120",
        "",
    );
}

fn check_header(column: Column, list: &str, margin: &str) {
    let list = format!("{list} height=300");
    let load = |header| open(&source(&list, margin, header), column);
    let (mut engine, mut scene) = load("header:\n  if name != \"\":\n    text \"Title\"");
    let field = node_id(&mut engine, "field-0");
    for (text, header) in [("x", "header:\n  text \"Title\"\n"), ("", "")] {
        enter(&mut engine, &mut scene, field, text);
        let (mut fixed, snapshot) = open(&source(&list, "", header), column);
        assert_eq!(
            places(&mut engine, &scene).0[0],
            places(&mut fixed, &snapshot).0[0],
            "{column:?} {margin} {text}"
        );
        let (mut fixed, snapshot) = load(header);
        assert_eq!(
            places(&mut engine, &scene),
            places(&mut fixed, &snapshot),
            "{column:?} {list} {margin} {text}"
        );
    }
}

/// After each edit the sections stand where a section with that footer, or with none, puts
/// them, and the field is the node it was.
#[test]
fn a_conditional_footer_takes_its_space_along_and_leaves_the_field() {
    let hint = "Enter a deck name";
    let long = "Use a shorter name";
    let taken = "That name is taken";
    // Each footer, and what it says while the name is each of the four edits.
    let edits = ["あ", "", "taken", "a longer deck name"];
    let footers = [
        (
            "footer:\n  if name == \"\":\n    text \"Enter a deck name\" testId=`hint-${s}`",
            [None, Some(hint), None, None],
        ),
        (
            "footer:\n  if name == \"\":\n    text \"Enter a deck name\" testId=`hint-${s}`\n  elif name.length > 9 && name.trim() != \"\":\n    text \"Use a shorter name\" testId=`hint-${s}`",
            [None, Some(hint), None, Some(long)],
        ),
        (
            "footer:\n  match problem:\n    case some(p):\n      text p testId=`hint-${s}`\n    case none:\n      if name == \"\":\n        text \"Enter a deck name\" testId=`hint-${s}`",
            [None, Some(hint), Some(taken), None],
        ),
        (
            "footer:\n  match problem:\n    case some(p):\n      text p testId=`hint-${s}` opacity=(p == \"\" ? 0 : 1)\n    case none:",
            [None, None, Some(taken), None],
        ),
    ];
    let lists = [
        ("listStyle=\"inset-grouped\" height=100", ""),
        ("listStyle=\"grouped\" height=100", ""),
        ("listStyle=\"plain\" height=100", ""),
        ("listStyle=\"inset-grouped\" height=100", "margin-bottom=4"),
        (
            "listStyle=\"plain\" virtualized=true estimated-item-height=160 height=600",
            "",
        ),
    ];
    for column in [Column::Ios, Column::Mac, Column::Web] {
        for (list, section) in lists {
            let still = |footer: &str| {
                let (mut engine, scene) = open(&source(list, section, footer), column);
                places(&mut engine, &scene)
            };
            let bare = still("");
            for (footer, said) in &footers {
                let (mut engine, mut scene) = open(&source(list, section, footer), column);
                let field = node_id(&mut engine, "field-0");
                for (text, words) in edits.iter().zip(said) {
                    enter(&mut engine, &mut scene, field, text);
                    let at = format!("{column:?} {list} {section} {text:?}\n{footer}");
                    let expected =
                        words.map_or(bare, |words| still(&format!("footer:\n  text \"{words}\"")));
                    let placed = places(&mut engine, &scene);
                    assert_eq!(placed, expected, "{at}");
                    assert_eq!(node_id(&mut engine, "field-0"), field, "{at}");
                    let test_id = "hint-0".into();
                    let shown = engine.sync(Question::Find { test_id }).unwrap();
                    assert_eq!(shown != Answered::Node(None), words.is_some(), "{at}");
                    if let Some(words) = words {
                        assert_eq!(node_text(&mut engine, &scene, "hint-0"), *words, "{at}");
                        assert_ne!(placed, bare, "{at}");
                    }
                }
            }
        }
    }
}

/// A margin that the section or the footer writes counts as it does beside a fixed footer.
#[test]
fn a_conditional_footer_collapses_authored_margins_as_a_fixed_one_does() {
    let sections = [
        "",
        "margin-bottom=(s == 0 ? 4 : none)",
        "margin-bottom=(s == 0 ? none : 40)",
        "class=(s == 0 ? Tight : none)",
    ];
    let footers = [
        "",
        " margin-bottom=8",
        " margin-bottom=50",
        " margin-bottom=-8",
        " margin-bottom=(s == 0 ? 8 : none)",
        " display=\"none\"",
    ];
    let mut wrong = Vec::new();
    for column in [Column::Ios, Column::Mac, Column::Web] {
        for style in ["inset-grouped", "grouped", "plain"] {
            let list = format!("listStyle=\"{style}\" height=100");
            for section in sections {
                let still = |footer: &str| {
                    let (mut engine, scene) = open(&source(&list, section, footer), column);
                    places(&mut engine, &scene)
                };
                for footer in footers {
                    let at = format!("{column:?} {style} {section}\nfooter{footer}");
                    let shown = format!("footer{footer}:\n  if name == \"\":\n    text \"Hint\"");
                    let (mut engine, mut scene) = open(&source(&list, section, &shown), column);
                    let fixed = still(&format!("footer{footer}:\n  text \"Hint\""));
                    if places(&mut engine, &scene) != fixed {
                        wrong.push(format!("shown: {at}"));
                    }
                    let field = node_id(&mut engine, "field-0");
                    enter(&mut engine, &mut scene, field, "x");
                    if places(&mut engine, &scene) != still("") {
                        wrong.push(format!("hidden: {at}"));
                    }
                }
            }
        }
    }
    assert!(wrong.is_empty(), "{}", wrong.join("\n"));
}
