//! The Delete of a row with `delete=` on Android: its colours, its place and the action that
//! TalkBack offers (LLP 1263.004).
use super::swipe_toggle::{app, App, CARDS, GROUPED, PLAIN};
use exact_android::FLAG_SWIPE_ROW;

/// The WCAG contrast of two opaque ARGB colours.
fn contrast(a: u32, b: u32) -> f64 {
    let luminance = |argb: u32| {
        let part = |shift: u32| {
            let c = f64::from((argb >> shift) & 0xff) / 255.;
            if c <= 0.04045 {
                c / 12.92
            } else {
                ((c + 0.055) / 1.055).powf(2.4)
            }
        };
        0.2126 * part(16) + 0.7152 * part(8) + 0.0722 * part(0)
    };
    let (a, b) = (luminance(a), luminance(b));
    (a.max(b) + 0.05) / (a.min(b) + 0.05)
}

/// The error colours are those of Material's baseline palette, which a phone without a wallpaper palette has.
#[test]
fn delete_is_readable_in_both_schemes() {
    for list in [GROUPED, PLAIN, CARDS] {
        for (dark, ink, fill) in [
            (false, 0xffff_ffff, 0xffb3_261e),
            (true, 0xff60_1410, 0xfff2_b8b5),
        ] {
            let mut app = App::boot(&app(list, ""), dark);
            app.set_error(0xffb3_261e, 0xfff2_b8b5);
            let delete = app.scene.by_test_id("row-a-delete").unwrap();
            let words = app.scene.nodes[&delete].children[0];
            let shown = (
                app.scene.nodes[&words].text_color,
                app.scene.nodes[&delete].background,
            );
            assert_eq!(shown, (ink, fill), "{list}, dark {dark}");
            assert!(contrast(shown.0, shown.1) >= 4.5, "{list}, dark {dark}");
        }
    }
}

#[test]
fn delete_stands_inside_the_travel_of_its_row_in_both_directions() {
    for list in [GROUPED, PLAIN, CARDS] {
        for direction in ["ltr", "rtl"] {
            let source = app(list, "").replace(
                "height=\"100%\":",
                &format!("height=\"100%\" direction=\"{direction}\":"),
            );
            let app = App::new(&source);
            let (row, content, travel) = app.swipe("a");
            let delete = app.scene.by_test_id("row-a-delete").unwrap();
            let [x, _, width, _] = app.scene.nodes[&delete].frame;
            let body = &app.scene.nodes[&app.scene.by_test_id("row-a").unwrap()];
            let across = body.frame[2];
            let port = app.scene.nodes[&row].frame[2];
            let closed = if direction == "ltr" { 0. } else { travel };
            assert_eq!(
                content, closed,
                "{list}, {direction}: {across} in {port}, Delete at {x} width {width}"
            );
            assert_eq!(across, port, "{list}, {direction}");
            assert_eq!(travel, width, "{list}, {direction}");
            for child in [body, &app.scene.nodes[&delete]] {
                let (owner, _, _, [start, _, size, _]) = child.snap_area.unwrap();
                assert_eq!((owner, start, size), (row, child.frame[0], child.frame[2]));
            }
            // Delete shows at one end of the travel, and stands beside the content.
            let (shown, beside) = match direction {
                "ltr" => (travel, x >= content + across - 0.02),
                _ => (0., x + width <= content + 0.02),
            };
            assert!(
                x >= shown - 0.02 && x + width <= shown + port + 0.02,
                "{list}, {direction}: {x} and {width} at {shown}"
            );
            assert!(
                travel > 0. && beside,
                "{list}, {direction}: {x} beside {content}"
            );
        }
    }
}

#[test]
fn a_closed_row_offers_its_own_delete() {
    for list in [GROUPED, PLAIN, CARDS] {
        let mut app = App::new(&app(list, ""));
        let delete = |app: &App, item| {
            let id = app.scene.by_test_id(&format!("row-{item}-delete"));
            id.unwrap()
        };
        for item in ["a", "b", "c"] {
            let (row, ..) = app.swipe(item);
            let row = &app.scene.nodes[&row];
            assert_ne!(row.flags & FLAG_SWIPE_ROW, 0, "{list}");
            assert_eq!(row.children.last(), Some(&delete(&app, item)), "{list}");
        }

        // The second row is closed when the action presses its Delete.
        let button = delete(&app, "b");
        let generation = app.scene.nodes[&button].generation;
        assert!(app.press(button, generation));
        let shown = ["a", "b", "c"].map(|i| app.scene.by_test_id(&format!("row-{i}")).is_some());
        assert_eq!(shown, [true, false, true], "{list}");
        assert!(!app.press(button, generation), "a second press");
        assert!(app.scene.by_test_id("row-a").is_some() && app.scene.by_test_id("row-c").is_some());
    }
}

#[test]
fn a_static_swipe_cell_keeps_the_list_inset_inside_the_content() {
    let app = App::new(
        r#"component App:
  state removed = false
  action remove:
    removed = true
  view:
    list width=390 height=200:
      row width="100%" box-sizing="content-box" height=48 delete=remove testId="row-a":
        text "Alpha" testId="label"
"#,
    );
    let (row, content, _) = app.swipe("a");
    let label = app.scene.by_test_id("label").unwrap();
    let delete = app.scene.by_test_id("row-a-delete").unwrap();
    assert_eq!(content, 0.);
    assert_eq!(app.scene.nodes[&label].frame[0], 16.);
    assert_eq!(
        app.scene.nodes[&delete].frame[0],
        app.scene.nodes[&row].frame[2]
    );
}
