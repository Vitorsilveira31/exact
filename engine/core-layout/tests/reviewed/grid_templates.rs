use super::*;

/// A bare grid of 4,097 children needs 4,097 implicit rows: the grid solver's limit
/// of 4,096 tracks reaches the session as that refusal.
#[test]
fn a_grid_past_its_track_limit_is_refused_by_name() {
    let mut s = session();
    let verdict = s.turn(|t| {
        let space = Constraints::new(800 * 64, 600 * 64);
        let grid = site(&[(StylePropId::DISPLAY, StyleValue::Display(Display::Grid))]);
        let grid = t.layout_node("", None, LayoutKind::Container, space, grid)?;
        for _ in 0..4097 {
            let cell = site(&[(StylePropId::HEIGHT, px(1))]);
            t.layout_node("", Some(grid), LayoutKind::Container, NONE, cell)?;
        }
        t.into_view(|q| q.layout(grid).map(|_| grid))
    });
    assert_eq!(refused(verdict), Some("layout.grid-track-limit"));
    // Admission counts against the limit the solver holds.
    assert_eq!(
        exact_core::layout_seam::GRID_TRACK_LIMIT,
        exact_layout_grid::MAX_GRID_TRACKS
    );
}

/// Both axes need a template resolver even when the grid has only one child.
#[test]
fn a_grid_template_without_a_resolver_is_refused() {
    let grid = |property: Option<StylePropId>| {
        let mut s = session();
        s.turn(|t| {
            let space = Constraints::new(800 * 64, 600 * 64);
            let mut rules = vec![(StylePropId::DISPLAY, StyleValue::Display(Display::Grid))];
            rules.extend(property.map(|p| (p, StyleValue::GridTracks(1))));
            let grid = t.layout_node("", None, LayoutKind::Container, space, site(&rules))?;
            let cell = site(&[(StylePropId::HEIGHT, px(1))]);
            t.layout_node("", Some(grid), LayoutKind::Container, NONE, cell)?;
            t.into_view(|q| q.layout(grid).map(|_| grid))
        })
    };
    assert!(grid(None).is_ok());
    for axis in [StylePropId::GRID_COLUMNS, StylePropId::GRID_ROWS] {
        assert!(matches!(
            grid(Some(axis)),
            Err(CoreVerdict::Refused(RefusalCause::Fault(
                CoreFault::MalformedStyle
            )))
        ));
    }
}

/// The rows of a template, and a repeat of rows, reach the solver with the items' own rows, and
/// a change of the template moves the items.
#[test]
fn a_row_template_places_items_in_the_rows_they_name() {
    use exact_core_layout::templates::{Breadth::*, Track::*};
    let line = |n: i16| (1 << 30) | u32::from(n as u16);
    let templates = [
        (1, vec![Size(Px(12.)), Size(Fr(1.)), Size(Px(30.))]),
        (2, vec![AutoFill(Px(25.), None)]),
    ];
    let driver = driver_all_without_inline();
    let mut s = CoreSession::new(1);
    s.set_layout_driver(Some(
        exact_core_layout::templates::install(driver, templates.into()).unwrap(),
    ));
    let (grid, cells) = s
        .turn(|t| {
            let rules = [
                (StylePropId::DISPLAY, StyleValue::Display(Display::Grid)),
                (StylePropId::HEIGHT, px(100)),
                (StylePropId::GRID_ROWS, StyleValue::GridTracks(1)),
            ];
            let space = Constraints::new(80 * 64, 600 * 64);
            let grid = t.layout_node("", None, LayoutKind::Container, space, site(&rules))?;
            let mut cells = vec![];
            for (row, height) in [(3, 5), (1, 6), (-2, 7)] {
                let place = StyleValue::GridPlacement([line(row), 0]);
                let cell = site(&[
                    (StylePropId::GRID_ROW, place),
                    (StylePropId::HEIGHT, px(height)),
                ]);
                cells.push(t.layout_node("", Some(grid), LayoutKind::Container, NONE, cell)?);
            }
            Ok((grid, cells))
        })
        .unwrap();
    for (template, tops) in [(1, [70, 0, 70]), (2, [50, 0, 75]), (1, [70, 0, 70])] {
        s.turn(|t| {
            t.set_style_value(
                grid,
                StylePropId::GRID_ROWS,
                Some(StyleOperand::Value(StyleValue::GridTracks(template))),
            )
        })
        .unwrap();
        s.turn(|t| t.into_view(|q| q.layout(grid).map(|_| grid)))
            .unwrap();
        assert_eq!([0, 1, 2].map(|i| rect(&s, cells[i]).y / 64), tops);
    }
}
