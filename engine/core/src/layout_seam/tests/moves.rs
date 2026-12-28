//! A style edit that only moves a box.
use super::*;

#[test]
fn retained_offsets_match_full_cascades_and_restore_on_refusal() {
    let mut s = CoreSession::new(17);
    s.set_layout_driver(Some(Box::new(MockDriver::default())));
    let id = s
        .turn(|t| {
            t.layout_node(
                "",
                None,
                LayoutKind::Container,
                Constraints::new(6400, 6400),
                StyleSite::default(),
            )
        })
        .unwrap();
    let px = |v| Some(StyleOperand::Value(StyleValue::Length(v)));
    let move_to = |t: &mut crate::Turn<'_>, x, y| {
        t.with_style_run(id, None, 2, |t| {
            t.set_style_value(id, StylePropId::LEFT, px(x))?;
            t.set_style_value(id, StylePropId::TOP, px(y))
        })
    };
    s.turn(|t| move_to(t, 90, 25)).unwrap();
    let initial = s.layout.style(id).unwrap().clone();
    let before = s.layout.recomputed;
    s.turn(|t| move_to(t, -31, 17)).unwrap();
    let retained = s.layout.style(id).unwrap().clone();
    assert_ne!(initial, retained);
    assert_eq!(s.layout.recomputed, before);
    // Seed the same edit outside the block. Each setter runs the full cascade.
    s.turn(|t| {
        t.set_style_value(id, StylePropId::LEFT, px(90))?;
        t.set_style_value(id, StylePropId::TOP, px(25))
    })
    .unwrap();
    assert_eq!(*s.layout.style(id).unwrap(), initial);
    assert_eq!(s.layout.recomputed, before + 2);
    s.turn(|t| {
        t.set_style_value(id, StylePropId::LEFT, px(-31))?;
        t.set_style_value(id, StylePropId::TOP, px(17))
    })
    .unwrap();
    assert_eq!(*s.layout.style(id).unwrap(), retained);
    // A length between the lines of the layout grid moves the box alike.
    let part = |v: f32| Some(StyleOperand::Value(StyleValue::Points(v.to_bits())));
    let before = s.layout.recomputed;
    s.turn(|t| {
        t.with_style_run(id, None, 2, |t| {
            t.set_style_value(id, StylePropId::LEFT, part(1.3))?;
            t.set_style_value(id, StylePropId::TOP, px(17))
        })
    })
    .unwrap();
    assert_eq!(
        s.layout.style(id).unwrap().insets[3],
        StyleValue::Points(1.3f32.to_bits())
    );
    s.turn(|t| move_to(t, -31, 17)).unwrap();
    assert_eq!(*s.layout.style(id).unwrap(), retained);
    assert_eq!(s.layout.recomputed, before);
    assert!(s.turn(|t| move_to(t, 32, i32::MIN)).is_err());
    assert_eq!(*s.layout.style(id).unwrap(), retained);
    let refused = s.turn(|t| {
        move_to(t, 7, 22)?;
        Err::<(), _>(CoreFault::BudgetExceeded)
    });
    assert!(refused.is_err());
    assert_eq!(*s.layout.style(id).unwrap(), retained);
    let before = s.layout.recomputed;
    s.turn(|t| {
        t.with_style_run(id, None, 3, |t| {
            t.set_style_value(id, StylePropId::LEFT, None)?;
            t.set_style_value(id, StylePropId::TOP, px(50))?;
            t.set_style_value(id, StylePropId::WIDTH, px(37))
        })
    })
    .unwrap();
    assert_eq!(s.layout.recomputed, before + 1);
    let final_style = s.layout.style(id).unwrap();
    assert_eq!(final_style.insets[3], StyleValue::Auto);
    assert_eq!(final_style.width, StyleValue::Length(37));
}

#[test]
fn a_move_changes_the_hash_that_finds_a_shared_style() {
    let placed = |insets| {
        let mut style = ComputedStyle::default();
        style.insets = insets;
        style_hash(&style)
    };
    let at = |x, y| [y, StyleValue::Auto, StyleValue::Auto, x];
    let (one, two) = (StyleValue::Length(64), StyleValue::Length(128));
    assert_eq!(placed(at(one, two)), placed(at(one, two)));
    assert_ne!(placed(at(one, two)), placed(at(two, two)));
    assert_ne!(placed(at(one, two)), placed(at(one, one)));
}
