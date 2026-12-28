//! `IconLabels` and `GroupBox` of the dashboard pattern, laid out for the platforms' columns.

use super::{host, present, Snapshot, VIEWPORT};
use exact_core_engine::CoreEngine;
use exact_engine_api::{Answered, Engine, Question, Viewport};
use exact_kernel_style::style::metrics::{named, value, Column, MetricValue};
use std::path::Path;

const APP: &str = r#"use IconLabel, IconLabels, GroupBox from "./parts.contract"

component App:
  derive stats = [IconLabel(symbol="symbol:chart", title="Due"), IconLabel(symbol="symbol:ellipsis", title="Learned"), IconLabel(symbol="symbol:book", title="Time spent on each lesson since the first day of the month")]
  view:
    column width=240 direction="DIRECTION":
      column testId="labels":
        IconLabels(items=stats)
      column testId="spaced":
        IconLabels(items=stats, iconWidth=28, gap=0)
      column testId="group":
        GroupBox(title="Activity"):
          link "Details" href="https://example.com/"
"#;

/// The app for `target`, beside the pattern's own `parts.contract`.
fn plan(target: &str, direction: &str) -> exact_plan::Plan {
    let path = Path::new(env!("CARGO_MANIFEST_DIR"))
        .join("../../contract/reference/docs/patterns/dashboard/label_parts.contract");
    let mut session = contract::CompileSession::new();
    session.set_contract_overlay(&path, APP.replace("DIRECTION", direction));
    match session.check_target(&path, Some(target), &mut Default::default()) {
        Ok(contract::PortCompiled::Ordinary(plan, _)) => plan,
        Ok(_) => panic!("no collection"),
        Err(errors) => panic!("{target}: {errors:?}"),
    }
}

#[test]
fn labels_share_one_slot_and_a_group_keeps_its_link() {
    for (target, column) in [
        ("ios", Column::Ios),
        ("macos", Column::Mac),
        ("linux", Column::Neutral),
    ] {
        for (direction, font) in [("ltr", 17.), ("rtl", 17.), ("ltr", 40.)] {
            let case = format!("{target} {direction} {font}");
            let view = Viewport { font, ..VIEWPORT };
            let mut inputs = host(view);
            inputs.column = column;
            let plan = plan(target, direction);
            let links = exact_core_link::dynamic_images(column);
            let mut engine = CoreEngine::selected(&plan, 1, inputs, links).unwrap();
            engine.open("/").unwrap();
            let mut scene = Snapshot::default();
            present(&mut engine, &mut scene);
            let mut children = |id: &str| {
                let question = Question::Find { test_id: id.into() };
                let Answered::Node(Some(node)) = engine.sync(question).unwrap() else {
                    panic!("{case}: {id}")
                };
                scene.item(scene.item(node).unwrap().children[0]).unwrap()
            };
            // The table that a grouped list reads gives the slot: a number or a ramp.
            let slots = ["width", "height", "gap"].map(|name| {
                let metric = named(&format!("-exact-grouped-symbol-{name}")).unwrap();
                let points = match value(metric, column) {
                    MetricValue::Number(n) => n as f32,
                    MetricValue::Text(name) => {
                        let ramps = exact_schema::LENGTH_RAMPS;
                        let ramp = ramps.iter().find(|r| name == format!("-exact-{}", r.0));
                        exact_schema::metrics::ramp(ramp.unwrap().1, font)
                    }
                    other => panic!("{name}: {other:?}"),
                };
                (points * 64.).trunc() / 64.
            });
            for (id, [width, height, gap]) in [("labels", slots), ("spaced", [28., slots[1], 0.])] {
                let rows = &children(id).children;
                assert_eq!(rows.len(), 3, "{case}");
                for &row in rows {
                    let row = scene.item(row).unwrap();
                    let [icon, title] = [0, 1].map(|i| scene.item(row.children[i]).unwrap().node);
                    assert_eq!((icon.width, icon.height), (width, height), "{case} {id}");
                    let (lead, start) = if direction == "rtl" {
                        (240. - icon.x - icon.width, 240. - title.x - title.width)
                    } else {
                        (icon.x, title.x)
                    };
                    assert_eq!((lead, start), (0., width + gap), "{case} {id}");
                    assert_eq!((icon.y, title.y), (0., 0.), "{case} {id}");
                }
                let title = |row: usize| {
                    let row = scene.item(rows[row]).unwrap();
                    scene.item(row.children[1]).unwrap().node.height
                };
                assert!(title(2) >= 2. * title(0), "{case} {id}: the title wraps");
            }
            let group = children("group");
            assert_eq!(group.children.len(), 2, "{case}");
            assert_eq!(scene.name(group.node.node).as_deref(), Some("Activity"));
            assert_eq!(scene.name(group.children[1]).as_deref(), Some("Details"));
        }
    }
}
