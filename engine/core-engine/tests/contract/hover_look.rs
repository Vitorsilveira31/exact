//! What a host draws under a pointer reaches the scene with the element's resting look.
use super::super::{find, host, present, VIEWPORT};
use exact_core_engine::CoreEngine;
use exact_engine_api::Engine;
use exact_scene::{motion::hover_flag as flag, ColourRole, HoverFeedback, Snapshot};

fn open(source: &str) -> (CoreEngine, Snapshot) {
    let plan = contract::compile(source).unwrap();
    let mut engine = CoreEngine::new(&plan, 1, host(VIEWPORT)).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    present(&mut engine, &mut scene);
    (engine, scene)
}

fn row(page: &mut (CoreEngine, Snapshot), id: &str) -> Option<HoverFeedback> {
    let node = find(&mut page.0, id).unwrap();
    page.1.row::<HoverFeedback>(node).map(|(row, _)| *row)
}

#[test]
fn a_hover_block_publishes_each_property_that_it_writes() {
    let mut page = open(
        r##"theme
  raised="light-dark(#e5e7eb, #374151)"
component App:
  view:
    column:
      view testId="card" background-color="#ffffff" border-width=1 border-color="#cccccc" opacity=0.5 scale=0.9:
        :hover:
          background-color="raised"
          border-bottom-color="#ff0000"
          opacity=1
          scale="1.5 2"
        :active:
          background-color="#111111"
      view testId="faded":
        :hover:
          opacity=0.25
      view testId="accent":
        :hover:
          background-color="AccentColor"
      view testId="shadow":
        :hover:
          box-shadow="0 1px 2px #000000"
"##,
    );
    let card = row(&mut page, "card").unwrap();
    let bottom = 4 << flag::HAS_SIDE_SHIFT;
    assert_eq!(
        card.flags,
        flag::HAS_BG | flag::HAS_OPACITY | flag::HAS_SCALE | bottom
    );
    assert_eq!((card.up, card.roles, card.border_roles), (0, 0, 0));
    assert_eq!([card.bg_light, card.bg_dark], [0xe5e7ebff, 0x374151ff]);
    assert_eq!([card.bottom_light, card.bottom_dark], [0xff0000ff; 2]);
    assert_eq!([card.opacity, card.scale_x, card.scale_y], [1., 1.5, 2.]);
    let faded = row(&mut page, "faded").unwrap();
    assert_eq!((faded.flags, faded.opacity), (flag::HAS_OPACITY, 0.25));
    let accent = row(&mut page, "accent").unwrap();
    assert_eq!(accent.flags, flag::HAS_BG);
    assert_eq!(accent.roles, ColourRole::AccentColor as u32);
    assert_eq!(row(&mut page, "shadow"), None);
}

#[test]
fn a_hover_colour_reaches_the_texts_that_inherit_it() {
    let mut page = open(
        r##"component App:
  state many = true
  view:
    column testId="page":
      view testId="link" color="#000000" border-width=1:
        :hover:
          color="#0000ff"
        text "Plain" testId="plain"
        text "Own" testId="own" color="#00ff00"
        view:
          if many:
            text "Deep" testId="deep"
      text "Beside" testId="beside"
"##,
    );
    let link = row(&mut page, "link").unwrap();
    // The border names no colour, so it follows the text.
    assert_eq!(link.flags, flag::HAS_INK | 15 << flag::INK_SIDE_SHIFT);
    for (id, up) in [("link", 0), ("plain", 1), ("deep", 2)] {
        let text = row(&mut page, id).unwrap();
        assert_eq!(text.flags & flag::HAS_INK, flag::HAS_INK, "{id}");
        assert_eq!((text.ink_light, text.ink_up), (0x0000ffff, up), "{id}");
    }
    for id in ["page", "own", "beside"] {
        assert_eq!(row(&mut page, id), None, "{id}");
    }
}

#[test]
fn a_hover_block_dresses_the_children_that_it_names() {
    let mut page = open(
        r##"component App:
  view:
    view testId="row":
      :hover:
        #dot:
          background-color="#ff0000"
          scale=1
        #name:
          color="#0000ff"
      view:
        view#dot testId="dot" scale=0
      text#name "Name" testId="name"
"##,
    );
    assert_eq!(row(&mut page, "row"), None);
    let dot = row(&mut page, "dot").unwrap();
    assert_eq!((dot.flags, dot.up), (flag::HAS_BG | flag::HAS_SCALE, 2));
    assert_eq!([dot.scale_x, dot.scale_y], [1.; 2]);
    let name = row(&mut page, "name").unwrap();
    assert_eq!((name.ink_light, name.ink_up), (0x0000ffff, 1));
}

#[test]
fn an_app_without_a_hover_look_publishes_none() {
    let (_, scene) = open(
        r##"component App:
  view:
    view testId="card" background-color="#ffffff":
      :active:
        background-color="#111111"
      :focus-visible:
        background-color="#222222"
"##,
    );
    assert!(scene.rows::<HoverFeedback>().is_empty());
}
