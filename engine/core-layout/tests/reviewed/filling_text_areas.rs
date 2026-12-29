//! How often the host of a `textarea` is asked that has the height its column leaves.
use super::*;
use exact_core::style_ir::literal::{value, Literal};

/// The host of a `textarea` that fills the rest of a column has nothing to tell at another width.
#[test]
fn a_text_area_that_fills_a_column_is_resized_without_its_host() {
    let css = |property, text| value(property, Literal::Str(text)).unwrap();
    // The questions of a first layout and of two resizes.
    let asked = |basis| {
        let asked = Rc::new(Cell::new(0));
        let mut s = CoreSession::with_text_measurer(1, Box::new(Grid(Counted(asked.clone()))));
        s.set_layout_factory(Some(driver_all_without_inline));
        let column = site(&[
            (StylePropId::DISPLAY, css(StylePropId::DISPLAY, "flex")),
            (
                StylePropId::FLEX_DIRECTION,
                css(StylePropId::FLEX_DIRECTION, "column"),
            ),
            (StylePropId::HEIGHT, px(300)),
        ]);
        let fills = site(&[
            (
                StylePropId::FLEX_GROW,
                value(StylePropId::FLEX_GROW, Literal::Number(1.)).unwrap(),
            ),
            (StylePropId::FLEX_BASIS, basis),
        ]);
        let space = Constraints::new(400 * 64, 400 * 64);
        let (column, area) = s
            .turn(|t| {
                let column = t.layout_node("", None, LayoutKind::Container, space, column)?;
                let area = t.layout_node("", Some(column), LayoutKind::TextArea, NONE, fills)?;
                Ok((column, area))
            })
            .unwrap();
        [400, 300, 200].map(|width| {
            if width < 400 {
                let width = StyleOperand::Value(px(width));
                s.turn(|t| t.set_style_value(column, StylePropId::WIDTH, Some(width)))
                    .unwrap();
            }
            assert_eq!(rect(&s, area).height, 300 * 64);
            asked.take()
        })
    };
    assert_eq!(asked(px(0)), [0, 0, 0]);
    assert_eq!(asked(css(StylePropId::FLEX_BASIS, "auto")), [1, 1, 1]);
}
