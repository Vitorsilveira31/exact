//! `Count` in a link of a grouped list, as WinUI's InfoBadge (LLP 1084).
#![cfg(feature = "standard")]
mod support;
use exact_windows::{paint::Contrast, Display};
use exact_windows_app::Standard;
use support::*;

const PAGE: &str = r#"use Count from "exact:content"
component App:
  state unread = 128
  action read:
    unread = unread == 128 ? 7 : unread == 7 ? 0 : 128
  view:
    column width=240 height=400:
      button "Read" press=read testId="read"
      view width=8 height=8 background-color="AccentColor" testId="accent"
      list listStyle="inset-grouped" flex=1:
        section:
          link href="https://example.com/notes" testId="notes":
            text "Notes about the garden and all that grows in it" testId="title"
            Count(value=unread)
"#;

/// The box of the row's second child.
fn badge(display: &Display<Standard>) -> [i32; 4] {
    let scene = &display.host.view().snapshot;
    let row = display.host.find("notes").unwrap();
    let node = scene
        .item(scene.item(row).unwrap().children[1])
        .unwrap()
        .node;
    let [x, y, ..] = bounds(display, "notes");
    let [left, top] = [node.x, node.y].map(|n| n.round() as i32);
    let [width, height] = [node.width, node.height].map(|n| n.round() as i32);
    [x + left, y + top, width, height]
}

#[test]
fn a_count_is_an_info_badge_that_keeps_its_digits_and_leaves_at_zero() {
    let folder = tempfile::tempdir().unwrap();
    let path = folder.path().join("app.contract");
    std::fs::write(&path, PAGE).unwrap();
    let plan = match contract::compile_path_ported_for_target(&path, "windows") {
        Ok(contract::PortCompiled::Ordinary(plan, _)) => plan,
        Ok(_) => panic!("the page has no collection"),
        Err(errors) => panic!("{}", contract::format_compile_errors(&errors)),
    };
    let root = std::path::Path::new(env!("CARGO_MANIFEST_DIR")).join("../../../apps/apple-images");
    let app = exact_windows_api::describe(&root, false).unwrap();
    let mut display = launch(&root, app, plan, None, || {});
    let watch = display.targets().watch();
    show(&mut display);
    let title = "Notes about the garden and all that grows in it";
    let parts = |d: &Display<Standard>| {
        let row = d.host.find("notes").unwrap();
        d.host.view().snapshot.item(row).unwrap().children.len()
    };
    let named = |name: &str| {
        let tree = watch.tree();
        let of = |part: &str| tree.items.iter().filter(|e| e.name.contains(part)).count();
        assert_eq!(of(title), 1, "{:?}", tree.items);
        assert!(
            tree.items.iter().any(|e| e.name == name),
            "{:?}",
            tree.items
        );
    };

    let [x, y, width, height] = badge(&display);
    assert_eq!(height, 16);
    assert!(width > height);
    let [left, _, room, _] = bounds(&display, "title");
    assert!(left + room <= x);
    // The accent fills the badge up to its round corners.
    let fill = pixel(&display, x + width / 2, y + 1);
    let row = pixel(&display, x - 3, y + height / 2);
    assert_ne!(fill, row);
    let [accent_x, accent_y, ..] = bounds(&display, "accent");
    assert_eq!(fill, pixel(&display, accent_x + 4, accent_y + 4));
    assert_eq!(pixel(&display, x, y), row);
    let inks = colours(&display, [x, y, width, height]);
    assert!(inks.iter().any(|(ink, _)| *ink == 0xffffff));
    named(&format!("{title} 128"));

    // A contrast theme shows the digits in its text colour, without the fill.
    let (window, text) = (0x101112, 0xfefd01);
    display.host.set_contrast(Some(Contrast {
        window: window << 8 | 0xff,
        text: text << 8 | 0xff,
        link: 0x01fefdff,
        disabled: 0x31fe32ff,
        button: 0x212223ff,
        button_text: 0xfdfe02ff,
        highlight: 0x8a02fdff,
        highlight_text: 0x020304ff,
    }));
    show(&mut display);
    let inks = colours(&display, badge(&display));
    assert!(inks.iter().map(|(ink, _)| *ink).eq([window, text]));
    display.host.set_contrast(None);
    show(&mut display);

    // One digit is a circle.
    click(&mut display, "read");
    let [_, _, width, height] = badge(&display);
    assert_eq!((width, height), (16, 16));
    // The painter centres the digit: the test's font is too wide to show it.
    let scene = &display.host.view().snapshot;
    let row = scene.item(display.host.find("notes").unwrap()).unwrap();
    let style = scene.row::<exact_scene::TextStyle>(row.children[1]);
    assert_eq!(style.unwrap().0.alignment, 2);
    named(&format!("{title} 7"));

    assert_eq!(parts(&display), 3);
    click(&mut display, "read");
    assert_eq!(parts(&display), 2);
    named(title);
}
