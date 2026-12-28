use super::*;

#[test]
fn duo_reading_body_tracks_the_strip_without_centering_the_opposite_margin() {
    // Compile the actual app styles without its native hatches or data sources.
    let app = include_str!("../../../../apps/duo-lab/app.contract");
    let start = app.find("style ReadingBody:").unwrap();
    let end = start + app[start..].find("\nstyle ").unwrap();
    let offsets = &app[app.find("  derive gutter =").unwrap()..];
    let offsets = &offsets[..offsets.find("  action ").unwrap()];
    let plan = compile(&format!(
        r#"{}
component App:
  derive twoAcross = false
{offsets}
  view:
    column width="100%":
      column class=ReadingBody:
        view testId="line" width="100%" height=20
      column margin-left=paneLeft margin-right=paneRight padding-left=panePadLeft padding-right=panePadRight:
        row testId="header" padding-left=16 padding-right=16:
          view testId="note" width="100%" height=20
"#,
        &app[start..end]
    ));
    let mut sample = sample_at(466., 678.);
    let mut engine = CoreEngine::new(&plan, 1, host(sample.viewport())).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    sync_snapshot(&mut engine, &mut scene);
    for (strip_left, strip_right, margin_left, margin_right, x) in
        [(0., 84., 20., 84., 20.), (84., 0., 84., 20., 100.)]
    {
        let mut edges = [[0.; 4]; 5];
        edges[0] = [0., strip_right, 0., strip_left];
        edges[2] = [0., margin_right, 0., margin_left];
        // Readable content centers the remaining width, losing the asymmetry.
        edges[4] = [0., 52., 0., 52.];
        sample.regions = LayoutRegions::some(edges);
        assert_eq!(engine.resize_with_sample(sample), Verdict::Accepted);
        sync_snapshot(&mut engine, &mut scene);
        assert_eq!(node_frame(&mut engine, &scene, "line"), (x, 16., 346., 20.));
        let header = node_frame(&mut engine, &scene, "header");
        let note = node_frame(&mut engine, &scene, "note");
        assert_eq!((header.0 + note.0, note.2), (x, 346.));
    }
}

// Measured on the two orientations of the inner panel, iOS 27.1.
pub(super) fn duo_poses() -> (ViewportSample, ViewportSample) {
    let mut book = sample_at(951., 669.);
    book.fold = duo_fold();
    let mut laptop = sample_at(669., 951.);
    laptop.fold = ViewportFold {
        posture: 1,
        cols: 1,
        rows: 2,
        separating: true,
        hinge_y: 455.5,
        hinge_h: 40.,
        segment_count: 2,
        segments: [
            SegmentRect::new(0., 0., 669., 455.5),
            SegmentRect::new(0., 495.5, 669., 455.5),
            SegmentRect::default(),
            SegmentRect::default(),
        ],
        ..ViewportFold::continuous()
    };
    book.safe_area = SafeAreaInsets {
        top: 0.,
        right: 84.,
        bottom: 34.,
        left: 0.,
    };
    laptop.safe_area = SafeAreaInsets {
        top: 82.,
        right: 0.,
        bottom: 34.,
        left: 0.,
    };
    let mut corners = [[0.; 4]; 5];
    corners[0] = [16., 84., 34., 16.];
    book.regions = LayoutRegions::some(corners);
    corners[0] = [82., 16., 34., 16.];
    laptop.regions = LayoutRegions::some(corners);
    (book, laptop)
}

#[test]
fn duo_panes_stay_in_their_segments_when_the_document_is_taller_than_the_screen() {
    let arrangement = include_str!("../../../../apps/duo-lab/arrangement.contract");
    let pane = &arrangement[arrangement.find("component Pane:").unwrap()..];
    let plan = compile(&format!(
        r#"type Pose = {{
  horizontalViewportSegments: number,
  verticalViewportSegments: number,
}}

component App:
  resource viewport = exactViewport() as shape Pose
  derive across = viewport.horizontalViewportSegments == 2
  derive down = viewport.verticalViewportSegments == 2
  view:
    column width="100%" height="100%" position="relative":
      Pane(name="Workspace", prefix="first", anchored=true, leading=true, across=across, down=down)
      Pane(name="Activity", prefix="second", anchored=true, leading=false, across=across, down=down)

{pane}
"#
    ));
    let (book, laptop) = duo_poses();
    let mut engine = CoreEngine::new(&plan, 1, host(book.viewport())).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    sync_snapshot(&mut engine, &mut scene);
    let draft = node_id(&mut engine, "first-draft");
    let add = node_id(&mut engine, "second-increment");
    for event in [
        exact_engine_api::Event::Text {
            node: draft,
            text: "keep this".into(),
        },
        exact_engine_api::Event::Press { node: add },
    ] {
        assert_eq!(engine.post(event), Verdict::Queued);
        assert_eq!(engine.run(), Verdict::Accepted);
        sync_snapshot(&mut engine, &mut scene);
    }
    for sample in [book, laptop, book] {
        assert_eq!(engine.resize_with_sample(sample), Verdict::Accepted);
        sync_snapshot(&mut engine, &mut scene);
        assert_eq!(node_id(&mut engine, "first-draft"), draft);
        assert_eq!(node_text(&mut engine, &scene, "first-echo"), "keep this");
        assert_eq!(node_text(&mut engine, &scene, "second-count"), "1");
        assert_eq!(node_text(&mut engine, &scene, "first-count"), "0");
        assert_eq!(
            node_text(&mut engine, &scene, "second-row-40"),
            "Activity 40"
        );
        // The top edge of the lower pane meets the hinge, clear of the 82pt top bar.
        let first = node_frame(&mut engine, &scene, "first-draft");
        let second = node_frame(&mut engine, &scene, "second-draft");
        let top = if sample.fold.rows == 2 { 82. } else { 0. };
        assert_eq!(first.1 - second.1, top);
        for (id, rect) in ["first-pane", "second-pane"]
            .into_iter()
            .zip(sample.fold.segments)
        {
            assert_eq!(
                node_frame(&mut engine, &scene, id),
                (rect.x, rect.y, rect.width, rect.height),
                "{id}"
            );
        }
    }
}
