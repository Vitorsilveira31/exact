//! A state that hides a text or clips a box must match the app that writes the same value.
use super::*;

const IDS: [&str; 13] = [
    "still-box",
    "still-hidden",
    "still-line",
    "note",
    "part",
    "box",
    "tall",
    "wide",
    "edge",
    "mixed",
    "line",
    "one-note",
    "two-box",
];

/// The first ids, whose boxes no state moves.
const STILL: usize = 3;

/// The frame, visibility and clip of each node.
fn look(engine: &mut impl Engine, scene: &Snapshot) -> Vec<(&'static str, [f32; 4], bool, String)> {
    let looks = IDS.map(|id| {
        let node = find(engine, id);
        let n = &scene.item(node).unwrap().node;
        let clip = scene.row::<exact_scene::ClipRect>(node).map(|(r, _)| *r);
        let clip = clip.map_or(String::new(), |r| {
            format!("{} {} {} {}", r.x, r.y, r.width, r.height)
        });
        (
            id,
            [n.x, n.y, n.width, n.height],
            scene.display_none(node),
            clip,
        )
    });
    looks.into()
}

fn check(mut engine: impl Engine, name: &str) {
    let written = [
        include_bytes!(concat!(env!("OUT_DIR"), "/clip-choice.on.plan")).as_slice(),
        include_bytes!(concat!(env!("OUT_DIR"), "/clip-choice.off.plan")),
    ]
    .map(|bytes| {
        let plan = Plan::decode(bytes).unwrap();
        let mut engine = CoreEngine::new(&plan, 7, measured()).unwrap();
        engine.open("/").unwrap();
        let mut scene = Snapshot::default();
        drain_scene(&mut engine, &mut scene);
        look(&mut engine, &scene)
    });
    let clip = |state: usize, id| {
        let at = IDS.iter().position(|other| *other == id).unwrap();
        written[state][at].3.as_str()
    };
    for id in [
        "still-box",
        "still-hidden",
        "still-line",
        "box",
        "wide",
        "mixed",
        "line",
    ] {
        assert_eq!([clip(0, id), clip(1, id)], ["0 0 40 20", ""], "{id}");
    }
    assert_eq!([clip(0, "edge"), clip(1, "edge")], ["2 2 40 20", ""]);
    assert_eq!([clip(0, "two-box"), clip(1, "two-box")], ["", "0 0 40 20"]);

    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    let mut state = [0, 0];
    // `flip` moves no box, so only the clips of the first nodes can report it.
    for (turn, press) in ["", "flip", "toggle", "flip", "toggle"].iter().enumerate() {
        if turn > 0 {
            let node = find(&mut engine, press);
            assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
            assert_eq!(engine.run(), Verdict::Accepted);
            state[usize::from(*press == "flip")] ^= 1;
        }
        drain_scene(&mut engine, &mut scene);
        let found = look(&mut engine, &scene);
        let [toggled, flipped] = state.map(|state| &written[state]);
        let expected = [&flipped[..STILL], &toggled[STILL..]].concat();
        assert_eq!(found, expected, "{name} at turn {turn}");
    }
}

#[test]
fn a_chosen_clip_or_hidden_text_matches_the_written_one() {
    let plan = include_bytes!(concat!(env!("OUT_DIR"), "/clip-choice.plan"));
    let plan = Plan::decode(plan).unwrap();
    check(CoreEngine::new(&plan, 7, measured()).unwrap(), "full");
    macro_rules! product {
        ($($name:literal)*) => {$({
            const L: Links = include!(concat!(env!("OUT_DIR"), "/clip-choice.", $name, ".rs"));
            let product = CoreEngine::<
                { L.data.is_some() },
                { edits(&L) },
                { routes(&L) },
                { L.selection() },
            >::product(&plan, 7, measured(), L.in_column(StyleColumn::Web));
            check(product.unwrap(), $name);
        })*};
    }
    product!("generic" "android" "ios" "mac");
}
