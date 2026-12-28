//! The words after a style in `listStyle`, and a section's prominent heading, in each host's look.
use super::*;

const COLUMNS: [Column; 6] = [
    Column::Web,
    Column::Neutral,
    Column::Material,
    Column::Terminal,
    Column::Mac,
    Column::Ios,
];

fn open(column: Column, width: f32, list: &str) -> (CoreEngine, Snapshot) {
    let plan = compile(&format!(
        "component App:\n  view:\n    column width={width} height=700:\n{list}"
    ));
    let mut inputs = host(sample_at(width, 700.).viewport());
    inputs.column = column;
    let mut engine = if column == Column::Mac {
        // AppKit opens a web column session with its own metric reader.
        inputs.column = Column::Web;
        CoreEngine::product(
            &plan,
            1,
            inputs,
            exact_core_link::apple_development(true, false),
        )
    } else {
        CoreEngine::new(&plan, 1, inputs)
    }
    .unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    sync_snapshot(&mut engine, &mut scene);
    (engine, scene)
}

/// The top of each row in the list's content, and its height.
fn rows(column: Column, list: &str, names: &[&str]) -> Vec<(f32, f32)> {
    let (mut engine, scene) = open(column, 390., list);
    let port = node_id(&mut engine, "list");
    let top = scene.window_frame(port).unwrap().1;
    names
        .iter()
        .map(|name| {
            let (_, y, _, height) = scene.window_frame(node_id(&mut engine, name)).unwrap();
            (y - top, height)
        })
        .collect()
}

#[test]
fn compact_spacing_shrinks_only_the_sides_without_a_label() {
    let sections = r#"
        section:
          row testId="a":
            text "One"
        section:
          row testId="b":
            text "Two"
          footer:
            text "Note"
        section:
          row testId="c":
            text "Three"
          footer:
            text "Note"
        section:
          header:
            text "Monday, December 14"
          row testId="d":
            text "Four"
        section:
          header:
            text "Tuesday"
          row testId="e":
            text "Five"
"#;
    for column in COLUMNS {
        for style in ["inset-grouped", "grouped"] {
            let [ordinary, compact] = ["", " compact"].map(|word| {
                let list = format!(
                    "      list listStyle=\"{style}{word}\" flex=1 testId=\"list\":{sections}"
                );
                rows(column, &list, &["a", "b", "c", "d", "e"])
            });
            // Space saved between cards with neither label, only a footer, both,
            // or only a heading. On iOS a bare side adds six points after a footer.
            let saved = match column {
                Column::Mac => [0.; 4],
                Column::Ios => [23., 29., 0., 11.33],
                Column::Neutral => [12., 12., 0., 10.],
                _ => [23., 23., 0., 11.33],
            };
            assert_eq!(
                compact[0], ordinary[0],
                "{column:?} {style}: the first card moved"
            );
            for (at, saved) in saved.into_iter().enumerate() {
                let gap = |rows: &[(f32, f32)]| rows[at + 1].0 - rows[at].0 - rows[at].1;
                let less = gap(&ordinary) - gap(&compact);
                assert!(
                    (less - saved).abs() < 0.05,
                    "{column:?} {style} {at}: {less}, not {saved}"
                );
                assert_eq!(
                    compact[at + 1].1,
                    ordinary[at + 1].1,
                    "{column:?}: a row's height"
                );
            }
        }
    }
}

#[test]
fn a_section_margin_replaces_the_compact_space_on_its_side() {
    let list = r#"      list listStyle="inset-grouped compact" flex=1 testId="list":
        section margin-bottom=0:
          row testId="a":
            text "One"
        section margin-top=8 margin-bottom=0:
          row testId="b":
            text "Two"
        section:
          row testId="c":
            text "Three"
"#;
    let cards = rows(Column::Ios, list, &["a", "b", "c"]);
    let gap = |i: usize| cards[i + 1].0 - cards[i].0 - cards[i].1;
    assert_eq!(gap(0), 8.);
    assert_eq!(gap(1), 6.);
    for (choice, expected) in [("true ? 8 : none", 8.), ("false ? 8 : none", 6.)] {
        let placed = |attrs: &str| {
            let chosen = list.replace("margin-top=8 margin-bottom=0", attrs);
            rows(Column::Ios, &chosen, &["a", "b", "c"])
        };
        let edges = placed(&format!("margin-top=({choice}) margin-bottom=({choice})"));
        assert_eq!(edges[1].0 - edges[0].0 - edges[0].1, expected);
        assert_eq!(
            placed(&format!("margin-block=({choice})")),
            edges,
            "{choice}"
        );
    }
}

/// A loop makes every section alike, so the list holds the space above the first card.
#[test]
fn compact_days_from_a_loop_keep_the_first_card_in_place() {
    for column in COLUMNS {
        for (label, window) in [
            ("", ""),
            ("          header:\n            text `Day ${day}`\n", ""),
            ("", " virtualized=true estimated-item-height=80"),
            (
                "          header:\n            text `Day ${day}`\n",
                " virtualized=true estimated-item-height=80",
            ),
        ] {
            let [ordinary, compact] = ["", " compact"].map(|word| {
                let list = format!(
                    "      list listStyle=\"inset-grouped{word}\"{window} height=600 testId=\"list\":\n        for day in range(3) key=day:\n         section:\n{label}          row testId=`row-${{day}}`:\n            text \"Word\"\n"
                );
                rows(column, &list, &["row-0", "row-1", "row-2"])
            });
            let case = format!("{column:?} {label:?}{window}");
            assert!(
                (compact[0].0 - ordinary[0].0).abs() < 0.05,
                "{case}: {compact:?} {ordinary:?}"
            );
            let gap = |rows: &[(f32, f32)], at: usize| rows[at + 1].0 - rows[at].0 - rows[at].1;
            for at in [0, 1] {
                if column == Column::Mac {
                    assert_eq!(gap(&compact, at), gap(&ordinary, at), "{case}");
                } else {
                    assert!(
                        gap(&compact, at) + 7. < gap(&ordinary, at),
                        "{case}: {compact:?}"
                    );
                }
            }
        }
    }
}

/// A class or a media query that sets no `padding-top` leaves the list its own.
#[test]
fn a_choice_without_a_padding_keeps_the_first_card_in_place() {
    let first = |column, style: &str, attrs: &str, wide: &str| {
        let source = format!(
            "style Padded:\n  background-color=\"white\"\n  padding-top=50\nstyle Plain:\n  background-color=\"white\"\nstyle Look:\n  listStyle=\"{style}\"\nstyle LookPadded:\n  listStyle=\"{style}\"\n  padding-top=50\ncomponent App:\n  state padded = false\n  view:\n    column width=390 height=700:\n      list {attrs} height=600 testId=\"list\":\n{wide}        for day in range(3) key=day:\n         section:\n          row testId=`row-${{day}}`:\n            text \"Word\"\n"
        );
        let mut inputs = host(sample_at(390., 700.).viewport());
        inputs.column = column;
        let mut engine = CoreEngine::new(&compile(&source), 1, inputs).unwrap();
        engine.open("/").unwrap();
        let mut scene = Snapshot::default();
        sync_snapshot(&mut engine, &mut scene);
        let mut top = |name| scene.window_frame(node_id(&mut engine, name)).unwrap().1;
        top("row-0") - top("list")
    };
    for column in COLUMNS {
        for style in ["inset-grouped", "inset-grouped compact"] {
            let direct = format!("listStyle=\"{style}\"");
            let plain = first(column, style, &direct, "");
            let wide = "        @media (min-width: 5000px):\n          padding-top=50\n";
            for (attrs, wide) in [
                (format!("{direct} class=(padded ? Padded : Plain)"), ""),
                ("class=(padded ? LookPadded : Look)".into(), ""),
                (direct.clone(), wide),
            ] {
                let chosen = first(column, style, &attrs, wide);
                assert!(
                    (chosen - plain).abs() < 0.05,
                    "{column:?} {attrs}{wide}: {chosen}, not {plain}"
                );
            }
        }
    }
}

#[test]
fn readable_keeps_the_ordinary_margins_of_a_plain_list() {
    let list = |word: &str| {
        format!("      list listStyle=\"plain{word}\" flex=1 testId=\"list\":\n        section:\n          header:\n            text \"Day\"\n          row testId=\"row\":\n            text \"Word\"\n")
    };
    let encoded = |word: &str| {
        let source = format!("component App:\n  view:\n    column:\n{}", list(word));
        contract::compile(&source).unwrap().encode()
    };
    assert_eq!(encoded(" readable"), encoded(""));
}

/// The size, weight and colour a heading is drawn in, and the height of its header.
fn heading(column: Column, width: f32, style: &str, header: &str) -> (f32, u32, [u32; 2], f32) {
    let list = format!("      list listStyle=\"{style}\" flex=1 testId=\"list\":\n        section:\n          {header}\n          row:\n            text \"42 pages\"\n");
    let (mut engine, scene) = open(column, width, &list);
    let node = node_id(&mut engine, "words");
    // The scene leaves out the root's size.
    let size = scene
        .row::<exact_scene::Font>(node)
        .map_or(16., |(font, _)| font.size);
    let style = scene.row::<exact_scene::TextStyle>(node).unwrap().0;
    let ink = scene.row::<exact_scene::TextColour>(node).unwrap().0;
    let header = node_id(&mut engine, "header");
    (
        size,
        style.weight,
        [ink.light, ink.dark],
        scene.window_frame(header).unwrap().3,
    )
}

#[test]
fn a_strong_heading_takes_the_looks_prominent_type() {
    let header = |attrs: &str, label: &str| {
        format!("header testId=\"header\" {attrs}:\n            {label} testId=\"words\"")
    };
    for column in COLUMNS {
        for style in ["inset-grouped", "grouped", "inset-grouped compact"] {
            let of = |header: &str| heading(column, 390., style, header);
            let ordinary = of(&header("", "text \"This week\""));
            let strong = of(&header("", "strong \"This week\""));
            let own = of(&header("font-size=13", "strong \"This week\""));
            assert_eq!(own.0, 13., "{column:?} {style}");
            let medium = of(&header("font-weight=500", "strong \"This week\""));
            assert_eq!(medium.1, 500, "{column:?} {style}");
            if column == Column::Mac {
                // The grouped form already uses bold body type and label ink.
                assert_eq!(strong, ordinary, "{style}");
                continue;
            }
            let weight = if column == Column::Ios { 600 } else { 700 };
            let by_hand = of(&header(
                &format!(r#"font-size="-exact-title3" color="-exact-label" font-weight={weight}"#),
                "text \"This week\"",
            ));
            assert_eq!(strong, by_hand, "{column:?} {style}");
            assert!(
                strong.0 > ordinary.0,
                "{column:?} {style}: {strong:?} {ordinary:?}"
            );
        }
        let words = "strong \"This week and every week before it\"";
        let wide = heading(column, 390., "grouped", &header("", words)).3;
        let narrow = heading(column, 200., "grouped", &header("", words)).3;
        assert!(narrow > wide, "{column:?}: a long heading wraps");
        // A plain list has no prominent heading.
        let plain = |label: &str| heading(column, 390., "plain", &header("", label));
        let (size, _, ink, _) = plain("strong \"This week\"");
        let (ordinary, _, ordinary_ink, _) = plain("text \"This week\"");
        assert_eq!((size, ink), (ordinary, ordinary_ink), "{column:?}");
    }
}
