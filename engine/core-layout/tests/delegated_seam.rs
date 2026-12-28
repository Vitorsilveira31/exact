//! End-to-end tests of `CoreSession` delegating all layout to `exact-core-layout`
//! (LLP 1186 solvers): hello root text, 10,000-row incremental short-circuit,
//! transactional rollback, and Notes-shaped abspos + ButtonBox layout.
#![forbid(unsafe_code)]
use exact_core::{
    layout_seam::{Constraints, LayoutKind, Rect},
    style_ir::*,
    CoreFault, CoreSession, CoreVerdict, RefusalCause, SlotId,
};
use exact_core_layout::{
    driver_block_without_inline, driver_flex_buttons_without_inline, driver_flex_without_inline,
};

fn rule(property: StylePropId, value: StyleValue) -> StyleRule {
    StyleRule {
        selector: Selector::default(),
        specificity: 1,
        order: 0,
        property,
        operand: StyleOperand::Value(value),
    }
}

fn site(rules: &[StyleRule]) -> StyleSite {
    StyleSite::new(StyleIr::compile(rules).unwrap())
}

#[test]
fn hello_single_root_text_delegates_to_block_solver() {
    let mut s = CoreSession::new(1);
    s.set_layout_factory(Some(driver_block_without_inline));
    let id = s
        .turn(|t| {
            t.layout_node(
                "Hello world",
                None,
                LayoutKind::Text,
                Constraints::new(320 * 64, 640 * 64),
                StyleSite::default(),
            )
        })
        .unwrap();
    let out = s.reader().get(id).unwrap().layout.unwrap();
    assert_eq!(
        out.rect,
        Rect {
            x: 0,
            y: 0,
            width: 320 * 64,
            height: 16 * 64,
        }
    );
}

#[test]
fn ten_thousand_rows_same_height_edit_short_circuits_in_constant_work() {
    #[cfg(debug_assertions)]
    let mut stats = Vec::new();
    for n in [10usize, 10_000] {
        let mut s = CoreSession::new(1);
        s.set_layout_factory(Some(driver_flex_without_inline));
        let col = site(&[
            rule(StylePropId::DISPLAY, StyleValue::Display(Display::Flex)),
            rule(
                StylePropId::FLEX_DIRECTION,
                StyleValue::FlexDirection(FlexDirection::Column),
            ),
        ]);
        let (root, rows) = s
            .turn(|t| {
                let root = t.layout_node(
                    "",
                    None,
                    LayoutKind::Container,
                    Constraints::new(320 * 64, 640 * 64),
                    col,
                )?;
                let mut rows = Vec::with_capacity(n);
                for i in 0..n {
                    let row = t.layout_node(
                        "",
                        Some(root),
                        LayoutKind::Container,
                        Constraints::default(),
                        StyleSite::default(),
                    )?;
                    let txt = t.layout_node(
                        &format!("Row {i}"),
                        Some(row),
                        LayoutKind::Text,
                        Constraints::default(),
                        StyleSite::default(),
                    )?;
                    rows.push((row, txt));
                }
                Ok((root, rows))
            })
            .unwrap();
        let rev = s.take_revision().unwrap();
        s.acknowledge(rev.epoch).unwrap();

        let target = rows[n / 2].1;
        s.turn(|t| t.set_text(target, "Edited!")).unwrap();
        let rev = s.take_revision().unwrap();
        // Scene delta contains ONLY the 1 edited text node!
        assert_eq!(
            rev.delta.records().count(),
            1,
            "n={n} delta must touch 1 node"
        );
        #[cfg(debug_assertions)]
        {
            let c = s.layout_counters();
            assert_eq!(c.containers_laid_out, 0, "n={n} must not relayout root");
            assert_eq!(c.boundary_short_circuits, 1, "n={n} must short-circuit");
            assert_eq!(c.host_measurements, 1, "n={n} must ask host once");
            stats.push((
                c.nodes_measured,
                c.solver_work,
                c.solver_questions,
                c.host_measurements,
            ));
        }
        let _ = root;
    }
    #[cfg(debug_assertions)]
    assert_eq!(
        stats[0], stats[1],
        "work at 10 and 10,000 rows must match exactly"
    );
}

#[test]
fn refused_mid_turn_query_rolls_back_driver_cleanly() {
    let mut s = CoreSession::new(1);
    s.set_layout_factory(Some(driver_flex_without_inline));
    let (root, rows): (SlotId, Vec<SlotId>) = s
        .turn(|t| {
            let root = t.layout_node(
                "",
                None,
                LayoutKind::Container,
                Constraints::new(320 * 64, 640 * 64),
                StyleSite::default(),
            )?;
            let mut rows = Vec::new();
            for _ in 0..4 {
                rows.push(t.layout_node(
                    "a",
                    Some(root),
                    LayoutKind::Text,
                    Constraints::default(),
                    StyleSite::default(),
                )?);
            }
            Ok((root, rows))
        })
        .unwrap();
    let before_root = s.reader().get(root).unwrap().layout.unwrap();
    let before_row = s.reader().get(rows[1]).unwrap().layout.unwrap();

    s.limits().committed_effects = 0;
    let verdict = s.turn(|t| {
        t.propose_effect(1)?;
        t.set_layout_style(
            rows[1],
            site(&[rule(StylePropId::HEIGHT, StyleValue::Length(4096))]),
        )?;
        t.into_view(|q| {
            assert_eq!(q.layout(rows[1])?.rect.height, 4096);
            Ok(())
        })
    });
    assert_eq!(
        verdict,
        Err(CoreVerdict::Refused(RefusalCause::Fault(
            CoreFault::AllocationRefused
        )))
    );
    assert_eq!(s.reader().get(root).unwrap().layout.unwrap(), before_root);
    assert_eq!(s.reader().get(rows[1]).unwrap().layout.unwrap(), before_row);

    // Next read-only query does zero work and observes original geometry.
    let after = s.turn(|t| t.into_view(|q| q.layout(rows[1]))).unwrap();
    assert_eq!(after, before_row);
    #[cfg(debug_assertions)]
    assert_eq!(s.layout_counters().nodes_measured, 0);
}

#[test]
fn notes_abspos_and_button_box_lay_out_through_driver() {
    let mut s = CoreSession::new(1);
    s.set_layout_factory(Some(driver_flex_buttons_without_inline));
    let main_site = site(&[
        rule(StylePropId::WIDTH, StyleValue::Percent(10_000)),
        rule(StylePropId::HEIGHT, StyleValue::Percent(10_000)),
        rule(StylePropId::POSITION, StyleValue::Keyword(1)),
    ]);
    let card_site = site(&[
        rule(StylePropId::DISPLAY, StyleValue::Display(Display::Flex)),
        rule(
            StylePropId::FLEX_DIRECTION,
            StyleValue::FlexDirection(FlexDirection::Column),
        ),
        rule(StylePropId::POSITION, StyleValue::Keyword(2)),
        rule(StylePropId::TOP, StyleValue::Length(0)),
        rule(StylePropId::RIGHT, StyleValue::Length(0)),
        rule(StylePropId::BOTTOM, StyleValue::Length(0)),
        rule(StylePropId::LEFT, StyleValue::Length(0)),
        rule(StylePropId::GAP, StyleValue::Length(8 * 64)),
    ]);
    let (card, btn) = s
        .turn(|t| {
            let main = t.layout_node(
                "",
                None,
                LayoutKind::Container,
                Constraints::new(320 * 64, 640 * 64),
                main_site,
            )?;
            let card = t.layout_node(
                "",
                Some(main),
                LayoutKind::Container,
                Constraints::default(),
                card_site,
            )?;
            let btn = t.layout_node(
                "",
                Some(card),
                LayoutKind::ButtonBox,
                Constraints::default(),
                site(&[rule(StylePropId::ALIGN_SELF, StyleValue::Keyword(5))]), // flex-start
            )?;
            t.layout_node(
                "Save",
                Some(btn),
                LayoutKind::Text,
                Constraints::default(),
                StyleSite::default(),
            )?;
            Ok((card, btn))
        })
        .unwrap();
    let card_rect = s.reader().get(card).unwrap().layout.unwrap().rect;
    assert_eq!(
        card_rect,
        Rect {
            x: 0,
            y: 0,
            width: 320 * 64,
            height: 640 * 64,
        }
    );
    let btn_rect = s.reader().get(btn).unwrap().layout.unwrap().rect;
    // "Save" is 4 chars * 8px = 32px wide, 16px tall!
    assert_eq!(btn_rect.width, 32 * 64);
    assert_eq!(btn_rect.height, 16 * 64);
}

#[test]
fn changing_case_remeasures_the_displayed_text() {
    let mut s = CoreSession::new(1);
    s.set_layout_factory(Some(driver_block_without_inline));
    let bounds = Constraints::new(48 * 64, 100 * 64);
    let id = s
        .turn(|t| {
            t.layout_node(
                "straße",
                None,
                LayoutKind::Text,
                bounds,
                StyleSite::default(),
            )
        })
        .unwrap();
    let height = |s: &CoreSession| s.layout_output(id).unwrap().rect.height;
    assert_eq!(height(&s), 16 * 64);
    for (case, lines) in [(1, 2), (2, 1)] {
        let style = site(&[rule(StylePropId::TEXT_TRANSFORM, StyleValue::Keyword(case))]);
        s.turn(|t| t.set_layout_style(id, style)).unwrap();
        assert_eq!(height(&s), lines * 16 * 64);
    }
}

#[test]
fn text_root_rolls_back_the_measurement_and_the_published_frame() {
    use exact_core::layout_seam::{LayoutRefusalKey, SessionInputs};
    use std::rc::Rc;
    let run = |factory| {
        let mut session = SessionInputs {
            driver: Some(factory),
            measure: Some(Rc::new(|r| {
                if r.width < 8. {
                    return [1., 5., 6.];
                }
                let (width, height) = if r.width < 50. {
                    (30., 26.25)
                } else {
                    (50., 13.125)
                };
                [width, height, 10.125]
            })),
            ..SessionInputs::from(1)
        }
        .session();
        let space = |width| Constraints::new(width * 64, 640 * 64);
        let id = session
            .turn(|t| {
                t.layout_node(
                    "Label",
                    None,
                    LayoutKind::Text,
                    space(100),
                    StyleSite::default(),
                )
            })
            .unwrap();
        let initial = session.layout_output(id).unwrap();
        let refused = session.resize_roots(&[id], space(4));
        assert_eq!(
            refused,
            Err(CoreVerdict::Refused(RefusalCause::Fault(
                CoreFault::LayoutRefused(LayoutRefusalKey::Leaf)
            )))
        );
        session.limits().committed_effects = 0;
        let refused = session.turn(|t| {
            t.propose_effect(1)?;
            t.constrain_root(id, space(35))?;
            t.into_view(|q| q.layout(id))
        });
        assert_eq!(
            refused,
            Err(CoreVerdict::Refused(RefusalCause::Fault(
                CoreFault::AllocationRefused
            )))
        );
        assert_eq!(session.layout_output(id), Some(initial));
        session.resize_roots(&[id], space(35)).unwrap();
        let resized = session.layout_output(id).unwrap();
        assert_eq!(resized.rect.height, 26 * 64 + 16);
        (initial, resized)
    };
    assert_eq!(
        run(exact_core_layout::driver_text_root),
        run(driver_block_without_inline)
    );
}

/// A flex container sizes a text by the text's width, whatever the text's own display is. Each
/// step below edits the texts and resizes the container, whose first layouts and later ones take
/// different paths in the solver.
#[test]
fn the_own_display_of_a_text_does_not_change_its_size_in_a_flex_container() {
    use StylePropId as P;
    use StyleValue as V;
    const MAX_CONTENT: V = V::Keyword(1);
    const FIT_CONTENT: V = V::Keyword(2);
    let texts = ["Row", "A title long enough to wrap over three lines"];
    let run = |display, direction, width, shrink: f32| {
        let mut s = CoreSession::new(1);
        s.set_layout_factory(Some(driver_flex_without_inline));
        let container = |width: i32| {
            site(&[
                rule(P::DISPLAY, V::Display(Display::Flex)),
                rule(P::FLEX_DIRECTION, V::FlexDirection(direction)),
                rule(P::WIDTH, V::Length(width * 64)),
            ])
        };
        let ids = s
            .turn(|t| {
                let bounds = Constraints::new(400 * 64, 640 * 64);
                let root =
                    t.layout_node("", None, LayoutKind::Container, bounds, container(200))?;
                let mut text = |text| {
                    let style = site(&[
                        rule(P::DISPLAY, V::Display(display)),
                        rule(P::WIDTH, width),
                        rule(P::SHRINK, V::Factor(shrink.to_bits())),
                    ]);
                    t.layout_node(
                        text,
                        Some(root),
                        LayoutKind::Text,
                        Constraints::default(),
                        style,
                    )
                };
                Ok([root, text(texts[0])?, text(texts[1])?])
            })
            .unwrap();
        let mut seen = Vec::new();
        for (first, width) in [(0, 200), (1, 200), (1, 100), (0, 100), (1, 900), (1, 200)] {
            s.turn(|t| {
                t.set_text(ids[1], texts[first])?;
                t.set_layout_style(ids[0], container(width))
            })
            .unwrap();
            let size = |id| s.layout_output(id).unwrap().rect;
            seen.push(ids.map(|id| [size(id).width, size(id).height].map(|v| v / 64)));
        }
        seen
    };
    for direction in [FlexDirection::Row, FlexDirection::Column] {
        for width in [MAX_CONTENT, FIT_CONTENT] {
            for shrink in [0., 1.] {
                let block = run(Display::Block, direction, width, shrink);
                let [_, _, long] = block[0];
                let line =
                    width == MAX_CONTENT && (direction == FlexDirection::Column || shrink == 0.);
                assert_eq!(long == [352, 16], line, "{block:?}");
                assert_eq!(
                    run(Display::Flex, direction, width, shrink),
                    block,
                    "{direction:?} {width:?} {shrink}"
                );
            }
        }
    }
}
