//! A drawing names what its other fields cannot hold.
mod support;
#[cfg(exact_vectors)]
use exact_painted::Figure;
use exact_painted::{read, read_part, Drawing, Part, Read, APART};

fn unread(element: &str) -> Vec<&'static str> {
    let page = support::source(&format!(
        "component Page:\n  view:\n    column width=200 height=200:\n      {element}\n"
    ));
    let read = read(page.snapshot()).unwrap();
    read.display.iter().filter_map(|d| d.unread).collect()
}

const SVG: &str = "svg width=20 height=20 viewBox=\"0 0 20 20\":\n        path d=\"M0 0H20V20Z\" fill=\"#ff0000\"";

#[cfg(not(exact_vectors))]
#[test]
fn a_scene_without_vector_rows_names_a_vector() {
    assert_eq!(unread(SVG), ["a vector"]);
}

#[cfg(exact_vectors)]
#[test]
fn a_vector_holds_its_parts() {
    let page = support::source(&format!(
        "component Page:\n  view:\n    column width=200 height=200:\n      {SVG}\n"
    ));
    let read = read(page.snapshot()).unwrap();
    assert!(read.display.iter().all(|drawing| drawing.unread.is_none()));
    let figures = read
        .display
        .iter()
        .filter_map(|drawing| drawing.figure.as_deref());
    let [Figure::Vector(vector)] = figures.collect::<Vec<_>>()[..] else {
        panic!("not one vector");
    };
    let sites: Vec<u32> = vector.parts.iter().map(|part| part.site).collect();
    assert_eq!(sites, [vector.site, vector.site + 1]);
    assert_eq!(vector.parts[1].fill, [1, 0xff0000ff, 0xff0000ff]);
    assert_eq!(read.owned.len(), 1);
}

#[test]
fn a_drawing_names_the_kinds_it_cannot_hold() {
    for (element, what) in [
        ("iframe src=\"/page/index.html\"", "a web view"),
        ("video src=\"/clip.mp4\" width=20 height=20", "a video"),
    ] {
        assert_eq!(unread(element).first(), Some(&what), "{element}");
    }
    let plain = "column width=20 height=20 background-color=\"#ff0000\" border-radius=4";
    assert_eq!(unread(plain), [""; 0]);
}

#[cfg(exact_native)]
#[test]
fn a_drawing_names_the_effect_it_cannot_hold() {
    let moved = "column width=20 height=20 translate=\"4px 0\"";
    assert_eq!(unread(moved), ["a transform"]);
}

/// The lines of a Markdown text say how each run looks.
#[cfg(all(exact_native, exact_markdown_labels))]
#[test]
fn a_drawing_holds_markdown() {
    let shown = r#"text "**One** [two](https://example.org/)" markup="markdown""#;
    assert_eq!(unread(shown), [""; 0]);
}

#[cfg(exact_native)]
#[test]
fn a_drawing_knows_the_translucent_boxes_around_it() {
    let page = support::source(
        "component Page:\n  view:\n    column width=200 height=200:\n      column opacity=0.5:\n        text \"One\"\n        column opacity=0.25 overflow=\"hidden\":\n          text \"Two\"\n      text \"Three\" opacity=1\n",
    );
    let read = read(page.snapshot()).unwrap();
    let opacities = |text: &str| {
        let mut drawings = read.display.iter();
        let drawing = drawings.find(|d| d.text.as_deref() == Some(text)).unwrap();
        let around = std::iter::successors(drawing.faded.as_deref(), |it| it.around.as_deref());
        around.map(|it| it.opacity).collect::<Vec<_>>()
    };
    assert_eq!(opacities("One"), [0.5]);
    assert_eq!(opacities("Two"), [0.25, 0.5]);
    assert_eq!(opacities("Three"), [0.; 0]);
}

/// An alert that a button opens. `style` can give the page an order of its own to paint in.
#[cfg(exact_native)]
#[test]
fn what_a_command_opens_is_a_layer_and_not_on_the_page() {
    for style in ["", " position=\"relative\" z-index=1"] {
        let page = support::source(&format!(
            "component Page:\n  view:\n    column width=200 height=200:\n      row width=9 height=9{style}\n      dialog(id=\"ask\", role=\"alertdialog\", aria-label=\"Sure?\"):\n        text \"It is gone.\"\n        button(commandfor=\"ask\", command=\"close\"):\n          text \"OK\"\n      button(commandfor=\"ask\", command=\"show-modal\"):\n        text \"Ask\"\n"
        ));
        let ranks = page.snapshot().rows::<exact_scene::PaintOrder>();
        assert_eq!(ranks.is_empty(), style.is_empty());
        let read = read(page.snapshot()).unwrap();
        let faces: Vec<_> = read
            .display
            .iter()
            .filter_map(|d| d.text.as_deref())
            .collect();
        assert_eq!(faces, ["Ask"], "{style}");
        assert_eq!(read.layers.len(), 1);
        assert!(read.accessibility_text().contains("OK"));
    }
}

/// A part has what is in its top and none of what moves or clips the top.
#[test]
fn each_part_of_a_page_is_read_apart_from_the_others() {
    let page = support::source(
        "component Page:\n  view:\n    column width=200 height=200:\n      text \"Under\"\n      column opacity=0.5 overflow=\"hidden\":\n        column:\n          text \"In\"\n      text \"Over\" position=\"relative\"\n",
    );
    let s = page.snapshot();
    let whole = read(s).unwrap();
    let of = |drawing: &Drawing| drawing.text.as_deref() == Some("In");
    let top = s.parent(whole.display.iter().find(|it| of(it)).unwrap().node);
    let faces = |read: &Read| {
        let face = |d: &Drawing| d.unread.or(d.text.as_deref()).map(str::to_owned);
        read.display.iter().filter_map(face).collect::<Vec<_>>()
    };
    let apart = [top.unwrap()];
    let around = read_part(
        s,
        Part {
            top: None,
            apart: &apart,
        },
    )
    .unwrap();
    assert_eq!(faces(&around), ["Under", APART, "Over"]);
    let part = read_part(s, Part { top, apart: &[] }).unwrap();
    assert_eq!(faces(&part), ["In"]);
    let text = part.display.iter().find(|it| of(it)).unwrap();
    assert!(text.faded.is_none() && text.within.is_none());
}

#[cfg(exact_native)]
#[test]
fn the_view_of_a_part_moves_and_fades_it() {
    let page = support::source(
        "component Page:\n  view:\n    column width=200 height=200:\n      column opacity=0.5 transform=\"translateX(5px)\":\n        text \"In\"\n",
    );
    let s = page.snapshot();
    let whole = read(s).unwrap();
    let moved = |d: &&Drawing| d.unread == Some("a transform");
    let top = Some(whole.display.iter().find(moved).unwrap().node);
    let part = read_part(s, Part { top, apart: &[] }).unwrap();
    let apart = [top.unwrap()];
    let apart = Part {
        top: None,
        apart: &apart,
    };
    let around = read_part(s, apart).unwrap();
    let stands = around.display.iter().find(|d| d.unread == Some(APART));
    assert!(stands.unwrap().faded.is_none());
    assert_eq!(part.display.len(), 2);
    assert!(part
        .display
        .iter()
        .all(|d| d.unread.is_none() && d.faded.is_none()));
}

#[test]
fn what_is_not_displayed_has_no_place_on_the_page() {
    for style in ["", " position=\"relative\" z-index=1"] {
        let page = support::source(&format!(
            "component Page:\n  view:\n    column width=200 height=200:\n      row width=9 height=9{style}\n      row display=\"none\":\n        text \"Gone\"\n      button:\n        text \"Shown\"\n        text \"Gone too\" display=\"none\"\n"
        ));
        let read = read(page.snapshot()).unwrap();
        let faces: Vec<_> = read
            .display
            .iter()
            .filter_map(|d| d.text.as_deref())
            .collect();
        assert_eq!(faces, ["Shown"], "{style}");
        assert_eq!(read.hidden.len(), 2);
    }
}
