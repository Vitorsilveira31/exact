use exact_vector::{
    lower::{lower_plan, Lowered},
    record::{decode_runtime, Dynamic, Paint},
};

/// Two groups of a chart around static shapes, one with a loop in its loop.
const CHART: &str = r##"type Point = { id: string, x: number, y: number }
type Series = { id: string, d: string, ink: string, width: number, points: Point[] }
component App:
  state series = [Series(id="a", d="M0 0L9 9", ink="#ff0000", width=2, points=[Point(id="p", x=1, y=2)])]
  view:
    svg width=80 height=60 viewBox="0 0 80 60" fill="none":
      path d="M0 59H80" stroke="#888888"
      g opacity=0.5:
        rect width=9 height=9 fill="#eeeeee"
        for s in series key=s.id:
          path d=s.d stroke=s.ink stroke-width=s.width
          g fill=s.ink transform="translate(1 1)":
            circle cx=0 cy=0 r=3 stroke="#ffffff"
            for p in s.points key=p.id:
              circle cx=p.x cy=p.y r=1
        rect x=70 width=9 height=9 fill="#dddddd"
      for s in series key=s.id:
        line x1=0 y1=0 x2=80 y2=60 stroke="#000000"
      circle cx=40 cy=30 r=2 fill="#000000"
"##;

fn lower(source: &str) -> Lowered {
    let plan = contract::compile(source).unwrap();
    let (mut records, issues) = lower_plan(&plan, None);
    assert!(issues.is_empty(), "{issues:?}");
    records.remove(0)
}

fn refusals(source: &str) -> Vec<String> {
    let plan = contract::compile(source).unwrap();
    lower_plan(&plan, None).1.into_iter().map(|r| format!("{}: {}", r.what, r.fix)).collect()
}

#[test]
fn a_loop_keeps_its_place_and_gives_one_part_to_each_element() {
    let drawing = lower(CHART);
    let nodes = &drawing.record.nodes;
    let parents: Vec<_> = nodes.iter().map(|n| n.parent).collect();
    let shapes: Vec<_> = nodes.iter().map(|n| n.shape.is_some()).collect();
    // axis | group: box, loop (path, group: dot, point), box | loop (line) | centre
    let expected = [None, None, Some(1), Some(1), Some(3), Some(3), Some(5), Some(5), Some(1), None, Some(9), None];
    assert_eq!(parents, expected);
    let drawn = [true, false, true, false, true, false, true, true, true, false, true, true];
    assert_eq!(shapes, drawn);
    let parts: Vec<_> = drawing.parts.iter().map(|p| (p.node, p.nodes)).collect();
    assert_eq!(parts, [(4, 1), (5, 1), (6, 1), (7, 1), (10, 1)]);
    // The point has the colour of its group, whose row belongs to the group's part.
    let row = |i: u16| (drawing.record.rows[usize::from(i)].site, drawing.record.rows[usize::from(i)].what);
    let Paint::Row(ink) = nodes[7].shape.as_ref().unwrap().fill else { panic!("a bound fill") };
    assert_eq!(row(ink), (drawing.parts[1].site, Dynamic::Fill));
    let rows = drawing.record.rows.iter().filter(|r| r.site == drawing.parts[0].site);
    let rows: Vec<_> = rows.map(|r| r.what).collect();
    assert_eq!(rows, [Dynamic::Stroke, Dynamic::Path(4), Dynamic::StrokeWidth(4)]);
}

#[test]
fn a_shape_with_a_layer_for_each_paint_is_one_part() {
    let chart = r##"component App:
  view:
    svg width=80 height=60 fill="#eeeeee" stroke="#000000":
      for k in range(2) key=k:
        circle cx=9 cy=9 r=8 stroke-dasharray="4 2"
"##;
    let drawing = lower(chart);
    let parts: Vec<_> = drawing.parts.iter().map(|p| (p.node, p.nodes)).collect();
    assert_eq!((drawing.record.nodes.len(), parts), (4, vec![(1, 3)]));
}

#[test]
fn a_shape_without_an_area_leaves_nothing_of_a_loop() {
    for shape in ["rect width=0 height=9", "circle r=0", "path d=\"\""] {
        let source = CHART.replace("path d=s.d stroke=s.ink stroke-width=s.width", &format!("{shape} fill=s.ink"));
        assert_ne!(source, CHART);
        let drawing = lower(&source);
        let owned = |site| drawing.parts.iter().any(|p| p.site == site);
        assert_eq!(drawing.parts.len(), 4, "{shape}");
        assert!(drawing.record.rows.iter().all(|r| owned(r.site)), "{shape}: {:?}", drawing.record.rows);
    }
}

#[test]
fn only_a_drawing_with_a_loop_has_parts_in_its_bytes() {
    let plan = contract::compile(CHART).unwrap();
    let placement = |bytes: &[u8]| bytes[13];
    for bake in [exact_vector::bake_uikit, exact_vector::bake_appkit, exact_vector::bake, exact_vector::bake_android] {
        let bytes = bake(&plan).unwrap();
        assert_eq!(placement(&bytes) & 128, 128);
        assert!(decode_runtime(&bytes[12..]).is_err());
        // The table of the five parts ends the record. A site counts from the `svg`.
        let table = &bytes[bytes.len() - 5 * 7..];
        assert_eq!(bytes[bytes.len() - 5 * 7 - 2..][..2], [5, 0]);
        let drawing = lower(CHART);
        let sites: Vec<_> = drawing.parts.iter().map(|p| p.site - drawing.site).collect();
        let written: Vec<_> = table.chunks(7).map(|p| u32::from_le_bytes(p[3..].try_into().unwrap())).collect();
        assert_eq!(written, sites);
    }
    assert!(exact_vector::has_loops(&plan, exact_vector::Catalogue::Uikit));
    let still = CHART.replace("for s in series key=s.id:\n        line", "g:\n        line");
    let still = still.split("        for s").next().unwrap().to_owned();
    let plan = contract::compile(&still).unwrap();
    assert!(!exact_vector::has_loops(&plan, exact_vector::Catalogue::Uikit));
    assert_eq!(placement(&exact_vector::bake_uikit(&plan).unwrap()), 5);
}

#[test]
fn a_loop_refuses_what_the_host_cannot_copy() {
    let chart = r##"component App:
  state on = true
  view:
    svg width=80 height=60:
      defs:
        clipPath id="box":
          rect width=9 height=9
      for k in range(2) key=k:
        circle r=k clip-path="url(#box)"
"##;
    assert_eq!(refusals(chart), Vec::<String>::new());
    for (from, to, refusal) in [
        (
            "        circle r=k",
            "        clipPath id=\"own\":\n          rect width=9 height=9\n        circle r=k",
            r#"unused <clipPath> "own""#,
        ),
        (
            "          rect width=9 height=9",
            "          for n in range(2) key=n:\n            rect width=n height=9",
            "`for` loop inside an SVG",
        ),
    ] {
        let source = chart.replace(from, to);
        assert_ne!(source, chart);
        let refused = refusals(&source);
        assert!(refused.iter().any(|r| r.contains(refusal)), "{to}: {refused:?}");
    }
}

#[test]
fn groups_and_items_supply_only_the_mounted_arm() {
    let source = r#"component App:
  state on = false
  view:
    svg width=20 height=20:
      g:
        if on:
          circle r=4
        else:
          rect width=2 height=2
      for k in range(2) key=k:
        if k > 0:
          circle r=k
"#;
    let plan = contract::compile(source).unwrap();
    assert_eq!(lower(source).parts.len(), 3);
    for host in [exact_vector::Catalogue::Uikit, exact_vector::Catalogue::Appkit] {
        assert!(exact_vector::has_loops(&plan, host));
    }
    for bake in [exact_vector::bake, exact_vector::bake_android] {
        assert!(bake(&plan).unwrap_err().contains("inside an SVG"));
    }
}

#[test]
fn each_arm_resolves_its_own_definitions() {
    let source = r##"component App:
  view:
    svg width=20 height=20:
      for k in range(2) key=k:
        if k > 0:
          clipPath id="edge":
            circle r=4
          rect width=10 height=10 clip-path="url(#edge)" fill="url(#ink)"
          linearGradient id="ink":
            stop stop-color="red"
            stop offset=1 stop-color="blue"
        else:
          mask id="edge":
            rect fill="white" width=6 height=6
          circle r=8 mask="url(#edge)" fill="url(#ink)"
          linearGradient id="ink":
            stop stop-color="blue"
            stop offset=1 stop-color="red"
"##;
    let drawing = lower(source);
    assert_eq!(drawing.clips.len(), 2);
    assert_eq!(drawing.gradients.len(), 2);
    assert_ne!(drawing.gradients[0].stops[0].paint, drawing.gradients[1].stops[0].paint);
    let missing = source.replacen("id=\"ink\"", "id=\"other\"", 1);
    assert!(refusals(&missing).iter().any(|r| r.contains("missing gradient")));
}

#[test]
fn a_conditional_gradient_cannot_leave_a_stop_row_without_a_supplier() {
    let source = r##"component App:
  state on = true
  view:
    column:
      svg width=20 height=20:
        g:
          if on:
            linearGradient id="ink" color="AccentColor":
              stop stop-color="currentColor"
              stop offset=1 stop-color="white"
            rect width=10 height=10 fill="url(#ink)"
"##;
    let issues = refusals(source);
    assert!(issues.iter().any(|r| r.contains("set color on")), "{issues:?}");
    let fixed =
        source.replace("g:", "g color=\"AccentColor\":").replace("id=\"ink\" color=\"AccentColor\"", "id=\"ink\"");
    lower(&fixed);
}

#[test]
fn a_repeated_gradient_needs_its_colour_on_a_common_ancestor() {
    let source = r##"component App:
  view:
    svg width=20 height=20:
      for k in range(2) key=k:
        g color=(k == 0 ? "red" : "blue"):
          linearGradient id="ink":
            stop stop-color="currentColor"
            stop offset=1 stop-color="white"
        rect width=10 height=10 fill="url(#ink)"
"##;
    let issues = refusals(source);
    assert!(issues.iter().any(|r| r.contains("common ancestor")), "{issues:?}");
    lower(&source.replace("        rect", "          if k > 0:\n            rect"));
}

const OUTER_GRADIENT: &str = r##"component App:
  view:
    svg width=20 height=20:
      for k in range(2) key=k:
        linearGradient id="ink":
          stop stop-color="red"
          stop offset=1 stop-color="white"
        circle r=4 fill="url(#ink)"
        if k > 0:
          rect width=10 height=10 fill="url(#ink)"
"##;

fn first_stops(source: &str) -> [Paint; 2] {
    let drawing = lower(source);
    assert_eq!(drawing.gradients.len(), 2);
    [0, 1].map(|i| drawing.gradients[i].stops[0].paint)
}

#[test]
fn an_inner_arm_inherits_an_outer_gradient() {
    let [outer, inner] = first_stops(OUTER_GRADIENT);
    assert_eq!(outer, inner);
}

#[test]
fn an_inner_definition_shadows_an_outer_gradient() {
    let shadow = OUTER_GRADIENT.replace(
        "          rect",
        r#"          linearGradient id="ink":
            stop stop-color="blue"
            stop offset=1 stop-color="white"
          rect"#,
    );
    let [outer, inner] = first_stops(&shadow);
    assert_eq!(outer, first_stops(OUTER_GRADIENT)[0]);
    assert_ne!(outer, inner);
}
