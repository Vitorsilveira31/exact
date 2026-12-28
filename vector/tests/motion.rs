use exact_svg_parse::{NodeType, StyleId};
use exact_vector::{
    bake_android, bake_uikit,
    lower::{lower_catalogue, lower_plan, shape_wire, Lowered},
    record::{decode_runtime, Dynamic, Moving},
    uikit_moves, Catalogue,
};

/// One drawing whose shapes read `n`, `on` and `path`.
fn app(svg: &str, body: &str) -> exact_plan::Plan {
    let source = format!(
        "component App:\n  state n = 0\n  state on = false\n  state path = \"M0 0H9\"\n  view:\n    svg width=100 height=100 {svg}:\n      {body}\n"
    );
    contract::compile(&source).unwrap_or_else(|e| panic!("{source}\n{e:?}"))
}

fn lower(plan: &exact_plan::Plan) -> Lowered {
    let (mut records, issues) = lower_plan(plan, None);
    assert!(issues.is_empty(), "{issues:?}");
    records.remove(0)
}

const RING: &str = "circle cx=50 cy=50 r=40 fill=\"none\" stroke=\"red\" stroke-width=8 stroke-dasharray=\"252\"";

#[test]
fn a_bound_dash_offset_leaves_the_dashes_to_uikit() {
    let still = app("", &format!("{RING} stroke-dashoffset=20"));
    let ring = app("", &format!("{RING} stroke-dashoffset=(252 - n)"));
    let drawing = lower(&ring);
    assert_eq!(drawing.record.rows[0].what, Dynamic::DashOffset(0));
    assert_eq!(drawing.record.nodes[0].shape.as_ref().unwrap().dashes, [252.0, 252.0]);
    assert!(uikit_moves(&ring) && !uikit_moves(&still));
    // The drawing has no viewBox, so its node starts after a 6-byte header.
    let bits = |plan: &_| bake_uikit(plan).unwrap()[12 + 6 + 3];
    assert_eq!((bits(&still) & 128, bits(&ring) & 128), (0, 128));
    let mut streamed = bake_uikit(&still).unwrap()[12..].to_vec();
    assert!(decode_runtime(&streamed).is_ok());
    streamed[6 + 3] |= 128;
    assert!(decode_runtime(&streamed).is_err());
    // A line with no dashes or no stroke has nothing to move.
    let thin = "circle r=4 stroke=\"red\" stroke-width=0 stroke-dasharray=4";
    for shape in ["circle r=4 stroke=\"red\"", "circle r=4 stroke-dasharray=4", thin] {
        let list = "transition=\"stroke-dashoffset 1s\"";
        assert!(!uikit_moves(&app("", &format!("{shape} stroke-dashoffset=n {list}"))), "{shape}");
    }
    // The outline of a gradient fill has a layer of its own.
    let gradient =
        "linearGradient id=\"g\":\n        stop stop-color=\"red\"\n        stop offset=1 stop-color=\"blue\"\n      ";
    for (clip, node) in [("", 2), (" clip-path=\"url(#c)\"", 2)] {
        let clipped = if clip.is_empty() { "" } else { "\n      clipPath id=\"c\":\n        circle r=9" };
        let split = format!("{gradient}{} stroke-dashoffset=n{clip}{clipped}", RING.replace("none", "url(#g)"));
        assert_eq!(lower(&app("", &split)).record.rows[0].what, Dynamic::DashOffset(node));
    }
    for (svg, shape, what) in [
        ("stroke-dashoffset=n", RING.into(), "a dynamic stroke-dashoffset"),
        ("", format!("g stroke-dashoffset=n:\n        {RING}"), "a dynamic stroke-dashoffset"),
        ("", format!("{gradient}{} stroke-dashoffset=n", RING.replace("\"red\"", "\"url(#g)\"")), "a gradient on"),
    ] {
        let refusal = bake_uikit(&app(svg, &shape)).unwrap_err();
        assert!(refusal.contains(what), "{shape}: {refusal}");
    }
}

/// Which node moves what, with the curve, duration and delay of each change.
fn motions(svg: &str, body: &str) -> Vec<(u16, Moving, u32, f32, f32)> {
    let plan = app(svg, body);
    let moves = lower(&plan).motions;
    assert_eq!(uikit_moves(&plan), !moves.is_empty());
    moves.iter().map(|m| (m.node, m.what, m.timing.curve, m.timing.duration, m.timing.delay)).collect()
}

const RED: &str = "(on ? \"red\" : \"blue\")";

#[test]
fn a_bound_value_moves_as_its_nearest_element_says() {
    use Moving::*;
    let every = format!(
        "circle cx=5 cy=5 r=n fill={RED} stroke={RED} transition=\"r 1s, fill 2s ease-in, stroke 3s linear 1s\""
    );
    assert_eq!(motions("", &every), [(0, Outline, 1, 1.0, 0.0), (0, Fill, 2, 2.0, 0.0), (0, Stroke, 0, 3.0, 1.0)]);
    let ring = format!("{RING} stroke-dashoffset=n transition=\"stroke-dashoffset -exact-spring()\"");
    assert_eq!(motions("", &ring).iter().map(|m| (m.0, m.1, m.2)).collect::<Vec<_>>(), [(0, DashOffset, 5)]);
    // Values that share a timing move as one outline, and a later entry replaces an earlier one.
    let rect = "rect x=n y=n width=9 height=n rx=n transition=\"r 9s, x 9s, x 1s, y 1s, height 1s, rx 1s\"";
    assert_eq!(motions("", rect), [(0, Outline, 1, 1.0, 0.0)]);
    let line = "path d=`M0 0H${n}` stroke=\"red\" transition=\"d 1s\"";
    assert_eq!(motions("", line), [(0, Outline, 1, 1.0, 0.0)]);
    // An inherited paint starts on the shape, then on each element up to the one that sets it.
    let leaf = |list: &str| format!("g{list}:\n        circle r=4\n        circle r=5 transition=\"fill 3s\"");
    let fills = |motions: Vec<(u16, Moving, u32, f32, f32)>| motions.iter().map(|m| (m.0, m.3)).collect::<Vec<_>>();
    let svg = format!("fill={RED} transition=\"fill 1s\"");
    assert_eq!(fills(motions(&svg, &leaf(""))), [(1, 1.0), (2, 3.0)]);
    assert_eq!(fills(motions(&svg, &leaf(" transition=\"fill 2s\""))), [(1, 2.0), (2, 3.0)]);
    assert_eq!(fills(motions(&svg, &leaf(&format!(" fill={RED}")))), [(2, 3.0)]);
    // Nothing moves without a bound value, a timing or a name.
    for shape in [
        "circle r=4 fill=\"red\" transition=\"r 1s, fill 1s\"".to_string(),
        format!("circle r=n fill={RED} transition=\"none\""),
        format!("circle r=n fill={RED} transition=\"r 0s, fill 0s, cx 1s, height 1s\""),
        format!("circle r=4 fill=\"currentColor\" color={RED} transition=\"fill 1s\""),
        "polygon points=(on ? \"0 0 9 9 0 9\" : \"\") transition=\"x 1s\"".into(),
    ] {
        assert!(lower(&app("", &shape)).motions.is_empty(), "{shape}");
    }
}

#[test]
fn a_transition_that_no_layer_plays_is_refused_by_its_name_and_element() {
    let circle = |list: &str| format!("circle cx=5 cy=n r=n fill={RED} transition={list}");
    for (shape, what) in [
        (circle("\"r 1s, all 2s\""), "a transition of all on <circle>"),
        (circle("\"opacity 1s, r 1s, cy 1s, scale 1s\""), "a transition of opacity, scale on <circle>"),
        (circle("\"color 1s\""), "a transition of color on <circle>"),
        (circle("\"box-shadow 1s, filter 1s\""), "a transition of box-shadow, filter on <circle>"),
        (circle("\"r 1s steps(3)\""), "the easing in the transition of r on <circle>"),
        (circle("\"r 1s\""), "bound geometry on <circle> that moves at different times"),
        (circle("(on ? \"r 1s\" : \"none\")"), "a computed transition on <circle>"),
        ("g transition=\"all 1s\":\n        circle r=n".into(), "a transition of all on <g>"),
        ("rect width=n height=n transition=\"height 1s\"".into(), "a bound width on <rect> beside geometry that moves"),
    ] {
        let (_, issues) = lower_plan(&app("", &shape), None);
        assert_eq!(issues.iter().map(|i| &i.what).collect::<Vec<_>>(), [what], "{shape}");
        assert!(issues[0].binding.is_some());
    }
    let mask = "clipPath id=\"c\":\n        circle r=5 transition=\"r 1s\"\n      circle r=4 clip-path=\"url(#c)\"";
    let (_, issues) = lower_plan(&app("", mask), None);
    assert_eq!(issues[0].fix, "Remove it. The shapes of a definition do not move");
    let stops = "linearGradient id=\"g\" transition=\"x 1s\":\n        stop stop-color=\"red\" transition=\"fill 1s\"\n      circle r=4 fill=\"url(#g)\"";
    let (_, issues) = lower_plan(&app("", stops), None);
    let refused: Vec<_> = issues.iter().map(|i| &*i.what).collect();
    assert_eq!(refused, ["a transition of x on <linearGradient>", "a transition of fill on <stop>"]);
    // The list of an `svg` also belongs to its box, which checks the rest of it.
    let root = |list: &str| {
        let plan = app(&format!("fill={RED} transition={list}"), "circle r=4");
        lower_plan(&plan, None).1.iter().map(|i| i.what.clone()).collect::<Vec<_>>()
    };
    assert!(root("\"opacity 1s steps(3), fill 1s\"").is_empty());
    assert!(root("(on ? \"opacity 1s\" : \"none\")").is_empty());
    assert_eq!(root("\"fill 1s steps(3)\""), ["the easing in the transition of fill on <svg>"]);
    for computed in ["(on ? \"fill 1s\" : \"none\")", "(on ? \"r 1s\" : \"none\")"] {
        assert_eq!(root(computed), ["a computed transition on <svg>"]);
    }
    assert_eq!(root("\"r 1s, stroke-dashoffset 1s\""), ["a transition of r, stroke-dashoffset on <svg>"]);
    let (_, issues) = lower_catalogue(&app("transition=\"d 1s, opacity 1s\"", "circle r=4"), None, Catalogue::Appkit);
    assert_eq!(issues.iter().map(|i| &*i.what).collect::<Vec<_>>(), ["a transition of d on <svg>"]);
    // The other hosts draw a drawing without motion.
    let moving = app("", &circle("\"r 1s\""));
    for catalogue in [Catalogue::Android, Catalogue::Appkit] {
        let (_, issues) = lower_catalogue(&moving, None, catalogue);
        let refusal = issues.iter().find(|i| i.what.contains("transition")).unwrap();
        assert_eq!((&*refusal.what, &*refusal.fix), ("a transition of r on <circle>", "Remove it, or target iOS"));
    }
}

#[test]
fn android_moves_the_offset_of_dashes_alone() {
    let ring = |list: &str| app("", &format!("{RING} stroke-dashoffset=n transition=\"{list}\""));
    let lowered = |plan: &exact_plan::Plan| lower_catalogue(plan, None, Catalogue::Android);
    for list in ["stroke-dashoffset 1s", "0.5s Stroke-DashOffset cubic-bezier(0.2, 0, 0, 1) 1s", "none"] {
        let plan = ring(list);
        let (drawings, issues) = lowered(&plan);
        assert!(issues.is_empty(), "{list}");
        assert_eq!(drawings[0].motions, lower(&plan).motions);
        assert_eq!(drawings[0].motions.len(), usize::from(list != "none"));
        assert_eq!(bake_android(&plan).unwrap(), bake_uikit(&plan).unwrap());
    }
    // The reader takes no other motion, so a colour of the `svg` changes at once.
    let moving =
        format!("{RING} stroke-dashoffset=n transition=\"stroke-dashoffset 1s\"").replace(" stroke=\"red\"", "");
    for shape in ["circle r=4", &moving] {
        let still = app(&format!("fill={RED} stroke={RED}"), shape);
        for list in ["fill 1s", "stroke 1s", "all 1s"] {
            let plan = app(&format!("fill={RED} stroke={RED} transition=\"{list}\""), shape);
            assert_eq!(bake_android(&plan).unwrap(), bake_android(&still).unwrap(), "{list}: {shape}");
        }
    }
    for (list, what, fix) in [
        ("stroke-dashoffset 1s, stroke 1s", "a transition of stroke on <circle>", "target iOS"),
        ("all 1s", "a transition of all on <circle>", "target iOS"),
        (
            "stroke-dashoffset -exact-spring()",
            "the easing in the transition of stroke-dashoffset on <circle>",
            "ease-out",
        ),
        ("stroke-dashoffset 1s steps(3)", "the easing in the transition of stroke-dashoffset on <circle>", "ease-out"),
    ] {
        let (_, issues) = lowered(&ring(list));
        assert_eq!(issues.iter().map(|i| &*i.what).collect::<Vec<_>>(), [what]);
        assert!(issues[0].fix.contains(fix), "{}", issues[0].fix);
    }
}

#[test]
fn a_shape_that_can_open_sends_its_closed_outline() {
    let wire = |shape: &str| {
        let plan = app("", shape);
        let is_shape = |n: exact_plan::NodesRow| {
            matches!(NodeType::from_wire(n.node_type), Some(NodeType::SvgRect | NodeType::SvgEllipse))
        };
        let site = plan.nodes.iter().position(is_shape).unwrap();
        let bytes = shape_wire(&plan, site as u32, |id| {
            (id == StyleId::Rx as u16 || id == StyleId::Height as u16).then_some(0.0)
        });
        (bytes.map(|b| b[24]), uikit_moves(&plan))
    };
    let still = "rect width=9 height=n";
    assert_eq!(wire(still), (None, false));
    // Dashes that move alone leave the outline to the next value.
    let twice = "stroke-dashoffset 1s cubic-bezier(0, 0, 1, 1), 2s stroke-dashoffset";
    for none in ["none", " NONE ", "", "stroke-dashoffset 1s cubic-bezier(0, 0, 1, 1)", twice] {
        assert_eq!(wire(&format!("{still} transition=\"{none}\"")), (None, false), "{none:?}");
    }
    assert_eq!(wire(&format!("{still} transition=\"height 1s\"")), (Some(4), true));
    assert_eq!(wire(&format!("{still} transition=\"stroke-dashoffset 1s, height 1s\"")), (Some(4), true));
    // The outline waits for the host even when only a colour moves.
    assert_eq!(wire(&format!("{still} transition=\"fill 1s\"")), (Some(4), true));
    assert_eq!(wire("ellipse rx=n ry=3 transition=\"rx 1s\""), (Some(2), true));
}

#[test]
fn the_timings_follow_the_rest_of_the_record() {
    let circle =
        |list: &str| bake_uikit(&app("", &format!("circle r=n transition=\"{list}\""))).unwrap()[12..].to_vec();
    let still = circle("none");
    let numbers = |n: &[f32]| n.iter().flat_map(|n| n.to_le_bytes()).collect::<Vec<_>>();
    for (list, curve, floats) in [
        ("r 200ms ease-out 1s", 3, vec![0.2, 1.0]),
        ("r 200ms cubic-bezier(0.1, 0.2, 0.3, 1.4)", 6, vec![0.2, 0.0, 0.1, 0.2, 0.3, 1.4]),
    ] {
        let moving = circle(list);
        assert_eq!((still[0] & 64, moving[0]), (0, still[0] | 64));
        assert_eq!(moving[1..still.len()], still[1..]);
        // One entry: node 0, its outline and the curve.
        let entry = [&[1, 0, 0, 0, 2, curve][..], &numbers(&floats)].concat();
        assert_eq!(moving[still.len()..], entry, "{list}");
        assert!(decode_runtime(&moving).is_err(), "a streamed scene has no timings");
    }
}
