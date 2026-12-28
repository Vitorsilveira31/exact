//! A product computes the colours that follow `setDial` as the full engine does.
use super::{modes::press, *};

#[test]
fn generated_links_follow_a_dial() {
    const LINKS: Links = include!(concat!(env!("OUT_DIR"), "/dials.links.rs"));
    let plan = Plan::decode(include_bytes!(concat!(env!("OUT_DIR"), "/dials.plan"))).unwrap();
    let mut product = CoreEngine::<
        { LINKS.data.is_some() },
        { edits(&LINKS) },
        { routes(&LINKS) },
        { LINKS.selection() },
    >::product(&plan, 7, measured(), LINKS)
    .unwrap();
    let mut full = CoreEngine::new(&plan, 7, measured()).unwrap();
    let (mut shown, mut expected) = (Snapshot::default(), Snapshot::default());
    product.open("/").unwrap();
    full.open("/").unwrap();
    drain_scene(&mut product, &mut shown);
    drain_scene(&mut full, &mut expected);
    assert_eq!(shown.tables(), expected.tables());
    for id in ["120", "choose", "dim", "7", "choose"] {
        let before = shown.tables();
        press(&mut product, &mut shown, id);
        press(&mut full, &mut expected, id);
        assert_ne!(shown.tables(), before, "{id}");
        assert_eq!(shown.tables(), expected.tables(), "{id}");
    }
}
