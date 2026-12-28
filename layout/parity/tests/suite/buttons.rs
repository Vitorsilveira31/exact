//! The recorded web button resets its control font and inherits the page face.
use super::{attribution::Browser, departures, engine, generated, Case, Node};

/// A source without the control font cannot supply a text measurement.
pub(super) fn check_font(
    case: &super::Case,
    tree: &dyn exact_layout::LayoutTree,
    keys: &std::collections::HashMap<u32, exact_layout::NodeKey>,
    hidden: &std::collections::HashSet<u32>,
) -> Result<(), super::Outcome> {
    if case.inherit_button_font {
        return Ok(());
    }
    for n in &case.nodes {
        let key = keys[&n.id];
        if hidden.contains(&n.id)
            || n.text.is_empty() && !exact_layout_block::is_inline(tree.style(key))
        {
            continue;
        }
        if std::iter::successors(Some(key), |&k| tree.parent(k)).any(|k| {
            tree.style(k).leaf_sizing == exact_layout::LeafSizing::Button
                && (k != key || !n.text.is_empty())
        }) {
            return Err(super::Outcome::unsupported("button-text-font"));
        }
    }
    Ok(())
}

#[test]
#[ignore = "requires the pinned browser and font"]
fn browser_reset_button_contents() {
    let mut browser = Browser::start().unwrap();
    let mut failures = Vec::new();
    let mut refused = 0;
    let mut hidden_seed = 0;
    for display in ["block", "flex", "grid", "none"] {
        for size in [10, 20] {
            for child in [true, false] {
                let mut case = generated::document_case();
                case.nodes
                    .push(Node::view(1, None, format!("width:150px;font-size:{size}")));
                case.nodes.push(Node {
                    id: 2,
                    parent: Some(1),
                    kind: "Pressable".into(),
                    css: format!("display:{display};width:70px;height:36px"),
                    text: if child { String::new() } else { "xx xx".into() },
                });
                if child {
                    case.nodes.push(Node {
                        id: 3,
                        parent: Some(2),
                        kind: "Text".into(),
                        css: "position:relative".into(),
                        text: "x xx".into(),
                    });
                }
                case.nodes.push(Node::view(4, Some(1), "height:9px".into()));
                let observed = browser.measure(&[departures::page(&case)]).unwrap();
                let verdict = engine::solved(&case).map(|s| {
                    for (&id, b) in &observed[0] {
                        if let Some(frame) = b.frame {
                            let actual = s.nodes[&id].0;
                            if actual[..4] != frame {
                                return Err(format!("#{id}: {frame:?} vs {actual:?}"));
                            }
                        }
                    }
                    Ok(())
                });
                if !matches!(verdict, Ok(Ok(()))) {
                    failures.push(format!("{display} {size} {child}: {verdict:?}"));
                }
                if display == "none" {
                    case.nodes[1].css = "display:block;width:70px;height:36px".into();
                    let seeded = engine::solved(&case).unwrap();
                    hidden_seed +=
                        usize::from(seeded.nodes[&4].0[1] != observed[0][&4].frame.unwrap()[1]);
                } else {
                    case.inherit_button_font = false;
                    refused += usize::from(
                        matches!(engine::solved(&case), Err(super::Outcome::Unsupported(key)) if key == "button-text-font"),
                    );
                }
            }
        }
    }
    assert_eq!((refused, hidden_seed), (12, 4));
    assert!(failures.is_empty(), "{failures:#?}");
}

#[test]
#[ignore = "requires the pinned browser and font"]
fn browser_button_columns() {
    let mut browser = Browser::start().unwrap();
    let mut failures = Vec::new();
    let mut lost_fit = 0;
    for width in ["auto", "92px"] {
        for count in [2, 3] {
            for children in [0, 3] {
                let mut case = generated::document_case();
                case.nodes.push(Node::view(1, None, "width:200px".into()));
                case.nodes.push(Node {
                    id: 2,
                    parent: Some(1),
                    kind: "Pressable".into(),
                    text: String::new(),
                    css: format!(
                        "width:{width};column-count:{count};column-gap:4px;padding-left:3px"
                    ),
                });
                for i in 0..children {
                    case.nodes
                        .push(Node::view(3 + i, Some(2), "width:16px;height:12px".into()));
                }
                let observed = browser.measure(&[departures::page(&case)]).unwrap();
                let verdict = engine::solved(&case).map(|s| {
                    super::attribution::compare(
                        &case.nodes.iter().map(|n| n.id).collect::<Vec<_>>(),
                        &observed[0],
                        &super::attribution::solver_values(&s),
                        &s.scrollers,
                        super::attribution::Side::Solver,
                        "solver",
                    )
                    .disagreements
                });
                let divided = observed[0].values().any(|v| v.rects > 1);
                let agrees = matches!(&verdict, Ok(d) if d.is_empty());
                if !divided && width == "auto" {
                    let expected_width = observed[0][&2].frame.unwrap()[2];
                    case.nodes[1].kind = "View".into();
                    let unfitted = engine::solved(&case).unwrap();
                    lost_fit += usize::from(unfitted.nodes[&2].0[2] != expected_width);
                }
                if !agrees {
                    failures.push(format!("{width} {count} {children}: {verdict:?}"));
                }
            }
        }
    }
    assert!(lost_fit >= 2, "{lost_fit} unfitted widths differed");
    assert!(failures.is_empty(), "{failures:#?}");
}

#[test]
#[ignore = "requires the pinned browser and font"]
fn browser_recorded_button_measurements() {
    let mut browser = Browser::with_args(&["--fixture-viewport"]).unwrap();
    let mut wrong = generated::document_case();
    wrong.nodes.push(Node::view(1, None, "width:10px".into()));
    let wrong_offer = departures::page(&wrong);
    let error = browser.measure(&[wrong_offer]).unwrap_err();
    assert!(
        error.contains("The viewport differs from the recorded offer"),
        "{error}"
    );
    let mut count = 0;
    for entry in super::corpus::inventory() {
        if !matches!(
            entry.id.as_str(),
            "browser_cases.rs/776/a text label" | "browser_controls.rs/858/1"
        ) {
            continue;
        }
        let super::corpus::Input::Rust(source) = entry.input else {
            unreachable!()
        };
        let mut case = super::corpus::rust_case(&source);
        let observed = browser.measure(&[departures::page(&case)]).unwrap();
        let actual =
            engine::solved(&case).expect("the source supplies the button's text measurement");
        for (id, fields) in &case.expected {
            let frame = observed[0][id].frame.unwrap();
            for (axis, want) in fields.iter().take(4).enumerate() {
                if let Some(want) = want {
                    assert_eq!((frame[axis], actual.nodes[id].0[axis]), (*want, *want));
                }
            }
        }
        assert!(matches!(
            engine::evaluate(&case, 0.),
            super::Outcome::Partial(_)
        ));
        case.inherit_button_font = false;
        assert_eq!(
            engine::evaluate(&case, 0.),
            super::Outcome::unsupported("button-text-font")
        );
        count += 1;
    }
    assert_eq!(count, 2);
}

#[test]
#[ignore = "requires the pinned browser and font"]
fn browser_nested_button_labels() {
    let mut browser = Browser::start().unwrap();
    let mut failures = Vec::new();
    let mut seeded = 0;
    let mut flattened = 0;
    for outer_size in [";width:96px;height:56px", ""] {
        for display in ["block", "inline-block", "flex", "grid"] {
            for inner in ["block", "flex", "grid"] {
                for label in ["block", "flex", "grid"] {
                    for font in [10, 20] {
                        for size in ["", ";width:31px", ";height:19px", ";width:29px;height:18px"] {
                            if outer_size.is_empty() && !size.is_empty() {
                                continue;
                            }
                            let mut case = generated::document_case();
                            case.nodes = vec![
                                Node::view(1, None, format!("width:180px;font-size:{font}")),
                                Node {
                                    kind: "Pressable".into(),
                                    ..Node::view(
                                        2,
                                        Some(1),
                                        format!("display:{display}{outer_size}"),
                                    )
                                },
                                Node::view(3, Some(2), format!("display:{inner}")),
                                Node {
                                    kind: "Text".into(),
                                    text: "xx xx".into(),
                                    ..Node::view(4, Some(3), format!("display:{label}{size}"))
                                },
                                Node::view(5, Some(3), "width:12px;height:7px".into()),
                                Node::view(6, Some(1), "height:9px".into()),
                            ];
                            let observed = browser.measure(&[departures::page(&case)]).unwrap();
                            match engine::solved(&case) {
                                Ok(s) => {
                                    let fields = super::attribution::compare(
                                        &[1, 2, 3, 4, 5, 6],
                                        &observed[0],
                                        &super::attribution::solver_values(&s),
                                        &s.scrollers,
                                        super::attribution::Side::Solver,
                                        "solver",
                                    );
                                    failures.extend(fields.disagreements.into_iter().map(|e| {
                                    format!("{display}{outer_size} {inner} {label}{size} {font}: {e}")
                                }));
                                }
                                Err(reason) => failures.push(format!(
                                "{display}{outer_size} {inner} {label}{size} {font}: {reason:?}"
                            )),
                            }
                            let mut flat = super::attribution::clone_case(&case);
                            flat.nodes[2].css = "display:block".into();
                            let flat = engine::solved(&flat).unwrap();
                            flattened +=
                                usize::from([3, 4, 5].iter().any(|id| {
                                    flat.nodes[id].0[..4] != observed[0][id].frame.unwrap()
                                }));
                            case.inherit_button_font = false;
                            seeded += usize::from(
                                matches!(engine::solved(&case), Err(super::Outcome::Unsupported(reason)) if reason == "button-text-font"),
                            );
                        }
                    }
                }
            }
        }
    }
    eprintln!(
        "{flattened} of 360 buttons changed when their inner formatting context was flattened"
    );
    assert!(flattened > 0);
    assert_eq!(seeded, 360);
    assert!(failures.is_empty(), "{}", failures.join("\n"));
}

#[test]
#[ignore = "requires the pinned browser and font"]
fn browser_positioned_button_contents() {
    let mut browser = Browser::start().unwrap();
    let mut failures = Vec::new();
    let mut dependent = 0;
    for columns in [2, 3] {
        for before in [14, 49] {
            for width in [17, 29] {
                let mut case = generated::document_case();
                case.nodes = vec![
                    Node::view(
                        1,
                        None,
                        format!("width:240px;height:52px;column-count:{columns};column-fill:auto"),
                    ),
                    Node::view(2, Some(1), format!("height:{before}px")),
                    Node {
                        kind: "Pressable".into(),
                        ..Node::view(
                            3,
                            Some(1),
                            "position:relative;display:flex;width:63px;height:30px".into(),
                        )
                    },
                    Node::view(
                        4,
                        Some(3),
                        format!("position:absolute;top:4px;width:{width}px;overflow-y:hidden"),
                    ),
                    Node::view(5, Some(4), "width:8px;height:9px".into()),
                ];
                let page = browser.measure(&[departures::page(&case)]).unwrap();
                let solved = engine::solved(&case).unwrap();
                failures.extend(
                    super::attribution::compare(
                        &[1, 2, 3, 4, 5],
                        &page[0],
                        &super::attribution::solver_values(&solved),
                        &solved.scrollers,
                        super::attribution::Side::Solver,
                        "solver",
                    )
                    .disagreements,
                );
                case.nodes[3].css = "position:absolute;top:4px;width:50%;overflow-y:hidden".into();
                dependent += usize::from(
                    matches!(engine::solved(&case), Err(super::Outcome::Unsupported(reason)) if reason == "positioned subtree in fragmented flow"),
                );
            }
        }
    }
    assert!(failures.is_empty(), "{failures:?}");
    assert_eq!(dependent, 8);
}

#[test]
fn rectangle_capture_lays_out_the_same_button() {
    let mut case = super::Case::default();
    case.nodes.push(Node::view(1, None, "width:120px".into()));
    case.nodes.push(Node {
        id: 2,
        parent: Some(1),
        kind: "Pressable".into(),
        css: "display:block;width:60px;height:24px".into(),
        text: String::new(),
    });
    let ordinary = engine::solved(&case).unwrap().nodes[&2];
    case.columns = Some(super::columns::Capture::from_rectangles(vec![(
        2,
        vec![[0., 0., 60., 24.]],
    )]));
    assert_eq!(engine::solved(&case).unwrap().nodes[&2], ordinary);
}

#[test]
#[ignore = "compares custom button captions with the pinned browser"]
fn sized_captions_in_flex_and_grid_match_the_browser() {
    let mut browser = Browser::start().unwrap();
    for parent in [
        "display:flex",
        "display:flex;flex-direction:column",
        "display:grid;grid-template-columns:1fr 36px",
    ] {
        for button in ["block", "flex", "grid"] {
            for width in [100, 250] {
                for (wrapper, size) in [
                    (None, "width:64px;height:36px"),
                    (Some("flex"), "width:64px"),
                    (Some("grid"), "height:36px"),
                ] {
                    let mut case = generated::document_case();
                    case.nodes = vec![
                        Node::view(
                            1,
                            None,
                            format!("{parent};width:{width}px;height:90px;font-size:10px"),
                        ),
                        Node {
                            kind: "Pressable".into(),
                            ..Node::view(
                                2,
                                Some(1),
                                format!("display:{button};width:120px;height:60px"),
                            )
                        },
                    ];
                    let owner = if let Some(display) = wrapper {
                        case.nodes
                            .push(Node::view(5, Some(2), format!("display:{display}")));
                        5
                    } else {
                        2
                    };
                    case.nodes.push(Node {
                        kind: "Text".into(),
                        text: "xx xx xx xx".into(),
                        ..Node::view(3, Some(owner), format!("display:block;{size}"))
                    });
                    case.nodes
                        .push(Node::view(4, Some(1), "width:36px;height:16px".into()));
                    let observed = browser.measure(&[departures::page(&case)]).unwrap();
                    let solved = engine::solved(&case).unwrap_or_else(|err| {
                        panic!("{parent}, {button}, {width}, {size}: {err:?}")
                    });
                    let ids: Vec<_> = case.nodes.iter().map(|node| node.id).collect();
                    let comparison = super::attribution::compare(
                        &ids,
                        &observed[0],
                        &super::attribution::solver_values(&solved),
                        &solved.scrollers,
                        super::attribution::Side::Solver,
                        "solver",
                    );
                    assert!(
                        comparison.disagreements.is_empty(),
                        "{parent}, {button}, {width}, {size}: {:?}",
                        comparison.disagreements
                    );
                }
            }
        }
    }
}

/// A label of any width and place, in a button of any size, where the block solver lays out
/// the text. An inline-block button is left out: the solver takes the baseline of a line from
/// inside a scroll container, in a button and in any other box.
#[test]
#[ignore = "compares custom button captions with the pinned browser"]
fn inline_labels_in_buttons_match_the_browser() {
    let mut cases = Vec::new();
    for parent in [
        "display:block;width:240px",
        "display:flex;align-items:baseline;width:240px",
        "display:flex;flex-direction:column;align-items:flex-start;width:140px",
        "display:grid;grid-template-columns:1fr 1fr;width:240px;height:90px;overflow-y:auto",
    ] {
        for button in ["block", "flex", "flex;flex-direction:column", "grid"] {
            for size in [
                "",
                "width:100%;padding:12px;box-sizing:border-box",
                "height:100%;max-width:90px",
                "width:120px;height:40px;overflow:hidden",
            ] {
                for wrapper in [
                    None,
                    Some("display:flex"),
                    Some("display:flex;flex-direction:column;align-items:flex-start;width:100%"),
                    Some("display:flex;flex-direction:column;align-items:flex-start;flex-grow:1;flex-basis:0;min-width:0"),
                    Some("display:block;overflow:hidden"),
                ] {
                    for label in [
                        "width:100%",
                        "width:100%;overflow:hidden",
                        "width:50%;height:50%",
                        "position:absolute;top:4px;left:6px;width:50%",
                    ] {
                        let mut case = generated::document_case();
                        case.inline_button_labels = true;
                        case.nodes = vec![
                            Node::view(1, None, format!("{parent};font-size:10px")),
                            Node {
                                kind: "Pressable".into(),
                                ..Node::view(2, Some(1), format!("display:{button};{size}"))
                            },
                        ];
                        let owner = wrapper.map_or(2, |css| {
                            case.nodes.push(Node::view(3, Some(2), css.into()));
                            3
                        });
                        for (id, text, css) in [(4, "xx xx xx xx xx", label), (5, "x xx", "")] {
                            case.nodes.push(Node {
                                kind: "Text".into(),
                                text: text.into(),
                                ..Node::view(id, Some(owner), format!("display:block;{css}"))
                            });
                        }
                        case.nodes
                            .push(Node::view(6, Some(1), "width:12px;height:7px".into()));
                        cases.push(case);
                    }
                }
            }
        }
    }
    match_browser(&cases);
    for mut case in cases {
        case.inline_button_labels = false;
        assert!(engine::solved(&case).is_err());
    }
}

/// A button moved by its insets still gives a baseline-aligned row its baseline, also when it
/// clips its content. In a column flow the button holds a box, since a label there is refused.
#[test]
#[ignore = "compares custom button captions with the pinned browser"]
fn a_shifted_button_gives_a_row_its_baseline() {
    let mut cases = Vec::new();
    for columns in ["", "column-count:2"] {
        for holder in [
            "",
            "align-self:baseline",
            "padding:3px",
            "overflow:hidden;height:20px",
        ] {
            for shift in ["top:5px", "top:-7px", "bottom:5px", "top:10%"] {
                for size in ["", "height:30px", "width:60px;height:12px;padding:4px"] {
                    for overflow in ["visible", "hidden", "auto"] {
                        for label in ["", "font-size:20px", "margin-top:9px"] {
                            cases.push(shifted([columns, holder, shift, size, overflow, label]));
                        }
                    }
                }
            }
        }
    }
    for inline_button_labels in [false, true] {
        for case in &mut cases {
            case.inline_button_labels = inline_button_labels;
        }
        match_browser(&cases);
    }
}

fn shifted([columns, holder, shift, size, overflow, label]: [&str; 6]) -> Case {
    let text = |id, parent, text: &str, css: String| Node {
        kind: "Text".into(),
        text: text.into(),
        ..Node::view(id, Some(parent), css)
    };
    let button = format!("display:flex;position:relative;{shift};{size};overflow:{overflow}");
    let mut case = generated::document_case();
    case.nodes = vec![
        Node::view(1, None, format!("width:240px;font-size:10px;{columns}")),
        Node::view(2, Some(1), "display:flex;align-items:baseline".into()),
        Node::view(3, Some(2), holder.into()),
        Node {
            kind: "Pressable".into(),
            ..Node::view(4, Some(3), button)
        },
        if columns.is_empty() {
            text(5, 4, "xx xx xx", format!("display:block;{label}"))
        } else {
            Node::view(5, Some(4), format!("width:30px;height:11px;{label}"))
        },
        text(6, 2, "xx xx", "display:block;font-size:30px".into()),
        Node::view(7, Some(1), "height:40px".into()),
    ];
    case
}

fn match_browser(cases: &[Case]) {
    let mut browser = Browser::start().unwrap();
    let mut failures = Vec::new();
    let pages: Vec<_> = cases.iter().map(departures::page).collect();
    let observed = browser.measure(&pages).unwrap();
    for (case, seen) in cases.iter().zip(&observed) {
        let ids: Vec<_> = case.nodes.iter().map(|node| node.id).collect();
        let solved = engine::solved(case).expect("a button lays out its labels");
        let found = super::attribution::compare(
            &ids,
            seen,
            &super::attribution::solver_values(&solved),
            &solved.scrollers,
            super::attribution::Side::Solver,
            "solver",
        );
        if !found.disagreements.is_empty() {
            let css: Vec<_> = case.nodes.iter().map(|node| &node.css).collect();
            failures.push(format!("{css:?}: {:?}", found.disagreements));
        }
    }
    assert!(failures.is_empty(), "{}", failures.join("\n"));
}
