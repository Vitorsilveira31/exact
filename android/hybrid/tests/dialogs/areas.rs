//! A popover with a `position-area` and no `position-anchor` stands at the button that opened it.

use super::dialog_tests::{boot_popovers, pump_all};

const ABOVE: u32 = 1;
const BELOW: u32 = 2;
const LEFT: u32 = 3;
const RIGHT: u32 = 4;

#[test]
fn a_position_area_places_a_popover_at_the_button_that_opened_it() {
    let source = r#"component App:
  view:
    column direction="DIRECTION":
      button "Menu" popovertarget="menu" testId="open"
      column id="menu" popover="auto" role="menu" aria-label="Menu" AREA:
        button "Edit"
"#;
    let toward_start = "position-area=\"block-end span-inline-start\"";
    for (area, direction, place) in [
        (toward_start, "ltr", Some(BELOW | LEFT << 3)),
        (toward_start, "rtl", Some(BELOW | RIGHT << 3)),
        ("position-area=\"top\"", "ltr", Some(ABOVE)),
        ("position-area=\"none\"", "ltr", None),
        ("", "ltr", None),
    ] {
        let source = source.replace("AREA", area).replace("DIRECTION", direction);
        let (mut session, mut scene) = boot_popovers(&source);
        let button = scene.any_by_test_id("open")[0];
        let generation = scene.nodes[&button].generation;
        assert!(session.press(scene.revision, button, generation, 1));
        pump_all(&mut session, &mut scene);
        let tail = scene.dialogs.as_ref().unwrap();
        let [open] = tail.open_stack[..] else {
            panic!("{area}: {:?}", tail.open_stack)
        };
        let row = tail.dialogs.iter().find(|row| row.node == open).unwrap();
        let expected = place.map(|area| [0, button, area]);
        assert_eq!(row.place, expected, "{area} {direction}");
    }
}
