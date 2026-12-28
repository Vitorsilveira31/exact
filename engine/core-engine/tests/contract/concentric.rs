//! `border-radius="-exact-concentric"`: the arc of a corner has the centre of the arc around it.
use super::super::{find, host, present, sample, Engine, Event, Snapshot, Verdict};
use exact_core_engine::CoreEngine;

type Corners = [[f32; 2]; 4];

struct Shown {
    engine: CoreEngine,
    scene: Snapshot,
}

impl Shown {
    fn open(boxes: &str) -> Self {
        let source = format!(
            "component App:\n  state inset = 8\n  state outer = 24\n  state own = 5\n  state shift = 0\n  action tighten:\n    inset = 4\n  action sharpen:\n    outer = 20\n  action follow:\n    own = own + 1\n  action move:\n    shift = 10\n  view:\n    column width=300 height=600:\n{boxes}\n      button \"Tighten\" press=tighten testId=\"tighten\"\n      button \"Sharpen\" press=sharpen testId=\"sharpen\"\n      button \"Follow\" press=follow testId=\"follow\"\n      button \"Move\" press=move testId=\"move\"\n"
        );
        let plan = contract::compile(&source).unwrap_or_else(|e| panic!("{source}\n{e}"));
        let mut engine = CoreEngine::new(&plan, 1, host(sample(300.))).unwrap();
        engine.open("/").unwrap();
        let mut scene = Snapshot::default();
        present(&mut engine, &mut scene);
        Self { engine, scene }
    }

    fn corners(&mut self, id: &str) -> Corners {
        let node = find(&mut self.engine, id).unwrap();
        let paint = self.scene.row::<exact_scene::Paint>(node);
        paint.map_or([[0.; 2]; 4], |(p, _)| {
            [
                [p.top_left_x, p.top_left_y],
                [p.top_right_x, p.top_right_y],
                [p.bottom_right_x, p.bottom_right_y],
                [p.bottom_left_x, p.bottom_left_y],
            ]
        })
    }

    fn press(&mut self, id: &str) {
        let node = find(&mut self.engine, id).unwrap();
        assert_eq!(self.engine.post(Event::Press { node }), Verdict::Queued);
        assert_eq!(self.engine.run(), Verdict::Accepted);
        present(&mut self.engine, &mut self.scene);
    }
}

/// A box in a card. `inner` states the size, because a corner cannot be larger than its box.
fn card(card: &str, inner: &str) -> String {
    format!(
        "      view {card} background-color=\"white\":\n        view height=100 {inner} background-color=\"red\" testId=\"inner\""
    )
}

const FOLLOWS: &str = r#"border-radius="-exact-concentric""#;

#[test]
fn a_corner_is_the_radius_around_it_less_the_distance_to_it() {
    let all = |r: f32| [[r; 2]; 4];
    let least = r#"border-radius="max(14px, -exact-concentric)""#;
    let flipped = r#"border-radius="max(-exact-concentric, 14px)""#;
    for (outer, inner, expected) in [
        ("border-radius=24 padding=8", FOLLOWS, all(16.)),
        ("border-radius=24 padding=12", FOLLOWS, all(12.)),
        ("border-radius=24 padding=24", FOLLOWS, all(0.)),
        ("border-radius=24 padding=30", FOLLOWS, all(0.)),
        // A border counts as distance, as the corner is the one of the border box.
        (
            "border-radius=24 padding=6 border=\"2px solid black\"",
            FOLLOWS,
            all(16.),
        ),
        // Each side has a distance of its own.
        (
            r#"border-radius=24 padding="4px 8px 12px 16px""#,
            FOLLOWS,
            [[8., 20.], [16., 20.], [16., 12.], [8., 12.]],
        ),
        // An arc that has no width or no height is none.
        (
            r#"border-radius=24 padding="8px 8px 8px 30px""#,
            FOLLOWS,
            [[0.; 2], [16.; 2], [16.; 2], [0.; 2]],
        ),
        (
            r#"border-radius="24px 40px 0 10px" padding=8"#,
            FOLLOWS,
            [[16.; 2], [32.; 2], [0.; 2], [2.; 2]],
        ),
        // Corners that overlap shrink first, here to 58: half the height of the card.
        ("border-radius=999 padding=8", FOLLOWS, all(50.)),
        ("border-radius=24 padding=8", least, all(16.)),
        ("border-radius=24 padding=12", least, all(14.)),
        ("border-radius=24 padding=30", flipped, all(14.)),
        // Without a round box around it a corner has the least radius.
        ("padding=8", FOLLOWS, all(0.)),
        ("padding=8", least, all(14.)),
        (
            "border-radius=24 padding=8",
            r#"border-top-left-radius="-exact-concentric" border-top-right-radius=3"#,
            [[16.; 2], [3.; 2], [0.; 2], [0.; 2]],
        ),
        (
            "border-radius=24 padding=8",
            r#"border-radius="-exact-concentric" border-top-right-radius=3"#,
            [[16.; 2], [3.; 2], [16.; 2], [16.; 2]],
        ),
    ] {
        let mut shown = Shown::open(&card(outer, inner));
        assert_eq!(shown.corners("inner"), expected, "{outer} {inner}");
    }
}

/// The box with the round corner can be several boxes up, and can itself follow another.
#[test]
fn plain_boxes_between_the_two_only_add_distance() {
    let mut shown = Shown::open(
        r#"      view border-radius=40 padding=4 background-color="white":
        column padding=2:
          view padding=2:
            view border-radius="max(14px, -exact-concentric)" padding=10 background-color="red" testId="middle":
              view transform="translateX(9px)":
                view height=100 border-radius="-exact-concentric" background-color="white" testId="inner""#,
    );
    assert_eq!(shown.corners("middle"), [[32.; 2]; 4]);
    assert_eq!(shown.corners("inner"), [[22.; 2]; 4]);
}

/// The radius changes with the card, also when nothing about the inner box itself does.
#[test]
fn a_corner_keeps_up_with_the_card() {
    let mut shown = Shown::open(
        r#"      view height=shift testId="above"
      view border-radius=outer padding=inset background-color="white":
        view width=100 height=100 border-radius="-exact-concentric" background-color="red" testId="inner"
        view width=100 height=100 border-radius=(own == 5 ? "3px" : "-exact-concentric") background-color="red" testId="later""#,
    );
    // The other corners of these small boxes are far from those of the card.
    assert_eq!(
        shown.corners("inner"),
        [[16.; 2], [0.; 2], [0.; 2], [0.; 2]]
    );
    assert_eq!(shown.corners("later"), [[3.; 2]; 4]);
    shown.press("sharpen");
    assert_eq!(shown.corners("inner")[0], [12.; 2]);
    shown.press("tighten");
    assert_eq!(shown.corners("inner")[0], [16.; 2]);
    shown.press("move");
    assert_eq!(shown.corners("inner")[0], [16.; 2]);
    shown.press("follow");
    assert_eq!(shown.corners("later")[3], [16.; 2]);
    let mut fresh = Shown::open(
        r#"      view height=10 testId="above"
      view border-radius=20 padding=4 background-color="white":
        view width=100 height=100 border-radius="-exact-concentric" background-color="red" testId="inner"
        view width=100 height=100 border-radius="-exact-concentric" background-color="red" testId="later""#,
    );
    for id in ["inner", "later"] {
        assert_eq!(shown.corners(id), fresh.corners(id), "{id}");
    }
}

/// A popover and a dialog are drawn over the card that declares them, not in it.
#[test]
fn a_surface_of_its_own_has_no_box_around_it() {
    for (tag, radius) in [
        ("column", 50.),
        (r#"column id="own" popover="manual""#, 0.),
        (r#"dialog id="own" closedby="any""#, 0.),
    ] {
        let mut shown = Shown::open(&format!(
            r#"      view border-radius=60 padding=4 background-color="white":
        {tag} padding=6:
          view width=200 height=200 border-radius="-exact-concentric" background-color="red" testId="inner""#
        ));
        assert_eq!(shown.corners("inner")[0], [radius; 2], "{tag}");
    }
}
