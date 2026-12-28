//! A product's generated colours follow `setMode` as the full engine's do.
use super::*;

fn plan() -> Plan {
    Plan::decode(include_bytes!(concat!(env!("OUT_DIR"), "/modes.plan"))).unwrap()
}

pub(super) fn press(engine: &mut impl Engine, scene: &mut Snapshot, id: &str) {
    let node = find(engine, id);
    assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
    assert_eq!(engine.run(), Verdict::Accepted);
    drain_scene(engine, scene);
}

fn check(mut product: impl Engine, column: StyleColumn) {
    let inputs = HostInputs {
        column,
        ..measured()
    };
    let mut full = CoreEngine::new(&plan(), 7, inputs).unwrap();
    let (mut shown, mut expected) = (Snapshot::default(), Snapshot::default());
    product.open("/").unwrap();
    full.open("/").unwrap();
    drain_scene(&mut product, &mut shown);
    drain_scene(&mut full, &mut expected);
    let first = shown.tables();
    assert_eq!(first, expected.tables());
    let node = find(&mut product, "bar");
    let dark = |scene: &Snapshot| {
        let (paint, _) = scene.row::<exact_scene::Paint>(node).unwrap();
        paint.background_dark
    };
    for (id, bar) in [
        ("dim", 0x1d9bf0ff),
        ("green", 0x00ba7cff),
        ("choose", 0x1e2732ff),
        ("black", 0x000000ff),
        ("choose", 0x00ba7cff),
    ] {
        press(&mut product, &mut shown, id);
        press(&mut full, &mut expected, id);
        assert_eq!(dark(&shown), bar, "{id}");
        assert_eq!(shown.tables(), expected.tables(), "{id}");
    }
}

macro_rules! generated {
    ($name:ident, $links:literal, $column:expr) => {
        #[test]
        fn $name() {
            const LINKS: Links = include!(concat!(env!("OUT_DIR"), $links));
            let inputs = HostInputs {
                column: $column,
                ..measured()
            };
            let product = CoreEngine::<
                { LINKS.data.is_some() },
                { edits(&LINKS) },
                { routes(&LINKS) },
                { LINKS.selection() },
            >::product(&plan(), 7, inputs, LINKS)
            .unwrap();
            check(product, $column);
        }
    };
}

generated!(
    generated_ios_links_follow_a_mode,
    "/modes.links.rs",
    StyleColumn::Ios
);
generated!(
    generated_android_links_follow_a_mode,
    "/modes.android.rs",
    StyleColumn::Web
);
