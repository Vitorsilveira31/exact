use super::*;

#[test]
fn grid_column_choices_reflow_each_grid_on_a_press() {
    let source = include_str!("../../../core-plan/tests/fixtures/grid-columns.contract");
    let plan = contract::compile(source).unwrap();
    #[cfg(feature = "development")]
    let replacement = reindexed_grid(&plan).encode();
    let mut engine = exact_core_engine::CoreEngine::new(&plan, 1, host(VIEWPORT)).unwrap();
    engine.open("/").unwrap();
    let mut scene = Snapshot::default();
    let initial = [40., 100., 40.];
    for (turn, widths) in [initial, [100., 40., 40.], initial].into_iter().enumerate() {
        if turn > 0 {
            let root = scene.item(scene.tables().roots[0]).unwrap();
            let node = root.children[3];
            assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
            assert_eq!(engine.run(), Verdict::Accepted);
        }
        present(&mut engine, &mut scene);
        #[cfg(feature = "development")]
        replace_layout(&mut engine, &mut scene, &replacement);
        let root = scene.item(scene.tables().roots[0]).unwrap();
        for (i, width) in widths.into_iter().enumerate() {
            let grid = scene.item(root.children[i]).unwrap();
            let left = &scene.item(grid.children[0]).unwrap().node;
            let right = &scene.item(grid.children[1]).unwrap().node;
            assert_eq!(
                (left.width, right.x, right.width),
                (width, width, 160. - width)
            );
        }
    }
}

#[test]
fn grid_lines_keep_the_solver_track_limit() {
    let limit = exact_core::layout_seam::GRID_TRACK_LIMIT;
    let grid = |line: &str, row: &str, value: &str| {
        let near = if line.starts_with('"') { "\"1\"" } else { "1" };
        format!("component App\n  state far = true\n  derive line = far ? {line} : {near}\n  view\n    view display=\"grid\"\n      view {row}={value} height=1\n")
    };
    let open = |source: &str| {
        let plan = contract::compile(source).unwrap();
        let mut engine = exact_core_engine::CoreEngine::new(&plan, 1, host(VIEWPORT)).unwrap();
        engine.open("/").map_err(|refusal| refusal.detail)
    };
    let [last, next, end, past] = [0, 1, 1, 2].map(|n| limit + n);
    for row in ["grid-column", "grid-row"] {
        for (kept, refused) in [
            (format!("{last}"), format!("{next}")),
            (format!("\"{last}\""), format!("\"{next}\"")),
            (format!("\"1 / {end}\""), format!("\"1 / {past}\"")),
            (format!("\"auto / {end}\""), format!("\"auto / {past}\"")),
            (format!("-{end}"), format!("-{past}")),
            (format!("\"auto / -{last}\""), format!("\"auto / -{next}\"")),
            (format!("\"span {last}\""), format!("\"span {next}\"")),
            (
                format!("\"2 / span {}\"", last - 1),
                format!("\"2 / span {last}\""),
            ),
            (
                format!("\"span {last} / 2\""),
                format!("\"span {next} / 2\""),
            ),
        ] {
            open(&grid("1", row, &kept)).unwrap_or_else(|e| panic!("{row}={kept}: {e}"));
            let error = contract::compile(&grid("1", row, &refused)).unwrap_err();
            assert_eq!(error.id, "lower-attr-value", "{row}={refused}");
            assert_eq!(
                (error.span.line, error.span.col),
                (6, 12),
                "{row}={refused}"
            );
            assert!(error.message.contains("4,096"), "{}", error.message);
            assert!(!error.message.contains("10,000"), "{}", error.message);
            // The solver refuses the same line when a `derive` hides it from the compiler.
            let error = open(&grid(&refused, row, "line")).unwrap_err();
            assert_eq!(error, "layout.grid-track-limit", "{row}={refused}");
        }
    }
    // The compiler keeps a line that fits only beside the container's own tracks.
    let past = grid("1", "grid-column", &format!("\"-{end} / 2\""));
    assert_eq!(open(&past).unwrap_err(), "layout.grid-track-limit");
    let columns = r#"display="grid" grid-template-columns="1fr""#;
    open(&past.replace(r#"display="grid""#, columns)).unwrap();
}

#[test]
fn numeric_grid_lines_move_a_tile_across_both_axes() {
    let source = include_str!("../../../core-plan/tests/fixtures/grid-lines.contract");
    let quoted = source
        .replace("grid-column=-2", r#"grid-column="-2""#)
        .replace("grid-row=1", r#"grid-row="1""#)
        .replace("grid-row=2", r#"grid-row="2""#)
        .replace("right ? 2 : 1", r#"right ? "2" : "1""#);
    for input in [quoted.as_str(), source] {
        let plan = contract::compile(input).unwrap();
        let mut engine = exact_core_engine::CoreEngine::new(&plan, 1, host(VIEWPORT)).unwrap();
        engine.open("/").unwrap();
        let mut scene = Snapshot::default();
        for (turn, position) in [(0., 0.), (100., 30.), (0., 0.)].into_iter().enumerate() {
            if turn > 0 {
                let root = scene.item(scene.tables().roots[0]).unwrap();
                let node = root.children[1];
                assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
                assert_eq!(engine.run(), Verdict::Accepted);
            }
            present(&mut engine, &mut scene);
            let root = scene.item(scene.tables().roots[0]).unwrap();
            let grid = scene.item(root.children[0]).unwrap();
            for (id, y) in grid.children.iter().zip([0., 30.]) {
                let anchor = scene.item(*id).unwrap();
                assert_eq!((anchor.node.x, anchor.node.y), (200., y));
            }
            let tile = scene.item(grid.children[2]).unwrap();
            assert_eq!((tile.node.x, tile.node.y), position);
            assert_eq!((tile.node.width, tile.node.height), (60., 20.));
        }
    }
}
