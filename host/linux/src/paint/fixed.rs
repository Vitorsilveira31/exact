//! `position="fixed"` boxes, painted by the box that holds them.
use super::*;
use exact_scene::fixed::Fixed;
use std::borrow::Cow;

/// The children that `id` draws: its own, without the fixed boxes that another box draws,
/// and the fixed boxes that it holds, each after the child that it is written in.
pub(super) fn children<'a>(navigation: &Navigation, id: u32, own: &'a [u32]) -> Cow<'a, [u32]> {
    let fixed = &navigation.fixed;
    let involved = |f: &Fixed| f.path.first() == Some(&id) || f.holder() == Some(id);
    if !fixed.iter().any(involved) {
        return own.into();
    }
    let mut children = Vec::with_capacity(own.len() + fixed.len());
    for &child in own {
        let moved = |f: &Fixed| f.node == child && f.under().is_some();
        if !fixed.iter().any(moved) {
            children.push(child);
        }
        let held = fixed
            .iter()
            .filter(|f| f.holder() == Some(id) && f.under() == Some(child));
        children.extend(held.map(|f| f.node));
    }
    children.into()
}

/// What `child` inherits from the boxes that it is written in, where `below` is what the box
/// that draws it passes on. None if one of them is not displayed.
pub(super) fn inherit(
    view: &View<'_>,
    navigation: &Navigation,
    child: u32,
    mut below: Inherited,
) -> Option<Inherited> {
    let Some(fixed) = navigation.fixed.iter().find(|f| f.node == child) else {
        return Some(below);
    };
    let scene = view.snapshot;
    if fixed.pinned {
        let window = Rect::new(0, 0, view.size.0 as i32, view.size.1 as i32);
        below.clip = Clip::to(window);
        #[cfg(feature = "pointing")]
        {
            below.edges = (None, view.size.1 as f32);
        }
        let root = &scene.item(fixed.holder()?)?.node;
        below.origin = (root.x, root.y);
    }
    // The holder has passed on its own look. Take that of the boxes between them.
    for &id in fixed.path.iter().rev().skip(1) {
        let node = &scene.item(id).filter(|_| !scene.display_none(id))?.node;
        below.origin.0 += node.x;
        below.origin.1 += node.y;
        below.palette = below.palette.enter(view.companion, id);
        below.ink = below.palette.text_ink(scene, id).or(below.ink);
        below.alpha = below
            .palette
            .opacity(below.alpha, node, view.companion.node(id));
    }
    Some(below)
}

#[cfg(all(test, feature = "desktop"))]
mod tests {
    use super::super::paint;

    const RED: u32 = 0xffff0000;
    const WHITE: u32 = 0xffffffff;

    fn boot(source: &str) -> crate::Host {
        let plan = contract::compile(source).unwrap();
        let links = exact_linux_api::desktop_links();
        let mut host = crate::Host::boot_product(plan, "/", (), (), (100, 100), links).unwrap();
        host.frame().unwrap();
        host
    }

    /// The colour in the middle of a 40 px square at the bottom right of a 100 px window,
    /// once the port has scrolled by 150 px.
    fn seen(host: &crate::Host) -> u32 {
        let port = host.find("port").unwrap();
        let mut view = host.view();
        let scroll = [(port, 150.)].into();
        view.scroll = &scroll;
        paint(&view).frame.pixels[80 * 100 + 80]
    }

    #[test]
    fn seeded_a_fixed_box_is_painted_in_the_window_where_css_orders_it() {
        const COVER: &str = r##"view position="absolute" inset=0 background-color="#0000ff""##;
        const BLUE: u32 = 0xff0000ff;
        for (around, fixed, after, expected) in [
            ("", "", "", RED),
            ("", "", COVER, BLUE),
            ("", "z-index=1", COVER, RED),
            ("position=\"relative\" z-index=1", "", COVER, RED),
            ("position=\"relative\" z-index=0", "z-index=9", COVER, BLUE),
            ("display=\"none\"", "", "", WHITE),
            ("opacity=0.5", "", "", 0xffff7f7f),
            // A box with a transform moves its fixed boxes with its content.
            ("translate=\"0px 0px\"", "", "", WHITE),
            ("scale=1", "", "", WHITE),
            ("rotate=\"0deg\"", "", "", WHITE),
            ("transform=\"scale(1)\"", "", "", WHITE),
            ("transition=\"translate 1s\"", "", "", WHITE),
        ] {
            let source = format!(
                r##"component App:
  view:
    view width="100%" height="100%":
      scroll width="100%" height="100%" testId="port" {around}:
        view height=300
        view:
          view position="fixed" right=0 bottom=0 width=40 height=40 background-color="#ff0000" {fixed}
      {after}
"##
            );
            assert_eq!(seen(&boot(&source)), expected, "{source}");
        }
    }

    #[test]
    fn seeded_a_fixed_box_in_another_keeps_its_level() {
        const BLUE: u32 = 0xff0000ff;
        for (outer, inner, expected) in [
            ("z-index=0", "z-index=9", BLUE),
            ("", "z-index=9", BLUE),
            ("z-index=5", "", RED),
            ("z-index=5", "z-index=-1", RED),
        ] {
            let source = format!(
                r##"component App:
  view:
    view width="100%" height="100%":
      scroll width="100%" height="100%" testId="port":
        view height=300
        view position="fixed" top=0 left=0 {outer}:
          view position="fixed" right=0 bottom=0 width=40 height=40 background-color="#ff0000" {inner}
      view position="absolute" inset=0 z-index=1 background-color="#0000ff"
"##
            );
            assert_eq!(seen(&boot(&source)), expected, "{source}");
        }
    }

    #[test]
    fn seeded_an_earlier_fixed_box_that_mounts_later_stays_below() {
        let mut host = boot(
            r##"component App:
  state on = false
  action flip:
    on = !on
  view:
    view width="100%" height="100%":
      scroll width="100%" height="100%" testId="port":
        view height=300
        view:
          if on:
            view position="fixed" right=0 bottom=0 width=40 height=40 background-color="#0000ff"
          view position="fixed" right=0 bottom=0 width=40 height=40 background-color="#ff0000"
        button "Flip" press=flip testId="flip"
"##,
        );
        for _ in 0..3 {
            assert_eq!(seen(&host), RED);
            host.press(host.find("flip").unwrap()).unwrap();
            host.frame().unwrap();
        }
    }

    #[test]
    fn seeded_a_box_becomes_fixed_where_it_stands_and_can_come_and_go() {
        const SQUARE: &str = r##"right=0 bottom=0 width=40 height=40 background-color="#ff0000""##;
        for square in [
            format!(r#"view position=(on ? "fixed" : "absolute") {SQUARE}"#),
            format!(r#"view position=(on ? "fixed" : "absolute") z-index=1 {SQUARE}"#),
            format!("if on:\n            view position=\"fixed\" {SQUARE}"),
        ] {
            let mut host = boot(&format!(
                r#"component App:
  state on = false
  action flip:
    on = !on
  view:
    view width="100%" height="100%":
      scroll width="100%" height="100%" testId="port":
        view height=300
        view:
          {square}
        button "Flip" press=flip testId="flip"
"#
            ));
            for expected in [WHITE, RED, WHITE, RED] {
                assert_eq!(seen(&host), expected, "{square}");
                host.press(host.find("flip").unwrap()).unwrap();
                host.frame().unwrap();
            }
        }
    }
}
