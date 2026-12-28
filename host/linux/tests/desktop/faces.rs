//! The GTK face that each `buttonStyle` of a native button takes.
use super::hover::Page;
use gtk4::prelude::*;

const PAGE: &str = r##"component App:
  state warm = false
  action turn:
    warm = true
  view:
    column width=400 height=300 background-color="#ffffff":
      column accent-color=(warm ? "#7a1fa2" : "#fde047"):
        button "x" testId="yellow" buttonStyle="bordered-prominent" press=turn width=100 height=30
        button "x" testId="off" buttonStyle="filled" disabled=true press=turn width=100 height=30
        button "x" testId="plain" buttonStyle="plain" press=turn width=100 height=30
        button "x" testId="raised" buttonStyle="bordered" press=turn width=100 height=30
        button testId="icon" buttonStyle="filled" aria-label="Add" press=turn width=100 height=30:
          image "symbol:add"
        button testId="both" buttonStyle="bordered-prominent" press=turn width=100 height=30:
          image "symbol:add"
          text "Add"
        button "Delete" testId="delete" buttonStyle="filled" destructive=true press=turn width=100 height=30
      column accent-color="light-dark(#fde047, #7a1fa2)" color-scheme="dark":
        button "x" testId="purple" buttonStyle="filled" press=turn width=100 height=30
      button "x" testId="system" buttonStyle="filled" press=turn width=100 height=30
      button "x" testId="late" buttonStyle=(warm ? "filled" : "gray") press=turn width=100 height=30
"##;

const YELLOW: u32 = 0xfffde047;
const PURPLE: u32 = 0xff7a1fa2;
const IDS: [&str; 10] = [
    "yellow", "off", "plain", "raised", "purple", "system", "late", "icon", "both", "delete",
];

#[gtk4::test]
#[ignore = "requires a GTK display"]
fn a_prominent_button_takes_the_accent_around_it() {
    let mut page = Page::pressing(PAGE, &IDS, Some("yellow"));
    let face = |page: &Page, id| page.pixel(id, 12., 15.);
    assert_eq!(face(&page, "yellow"), YELLOW);
    assert_eq!(face(&page, "purple"), PURPLE);
    for id in ["off", "delete"] {
        assert!(!page.widget(id).has_css_class("suggested-action"));
    }
    assert!(page.widget("delete").has_css_class("destructive-action"));
    let inks = |page: &Page| ["yellow", "icon", "both"].map(|id| page.ink(id));
    assert_eq!(inks(&page), [[0.; 3]; 3]);
    assert_eq!(page.ink("purple"), [1.; 3]);
    let system = face(&page, "system");
    let others = ["off", "plain", "raised", "late"];
    for id in others {
        let shown = face(&page, id);
        assert!(shown != YELLOW && shown != system, "{id}: {shown:x}");
    }
    assert_eq!(face(&page, "plain"), 0, "no face at rest");

    // The theme's feedback shows over the accent.
    page.enter(Some("yellow"));
    assert_ne!(face(&page, "yellow"), YELLOW);
    page.enter(None);
    assert_eq!(face(&page, "yellow"), YELLOW);

    page.turn();
    assert_eq!(face(&page, "yellow"), PURPLE);
    assert_eq!(inks(&page), [[1.; 3]; 3]);
    assert_eq!(face(&page, "purple"), PURPLE);
    assert_eq!(face(&page, "late"), system);
}
