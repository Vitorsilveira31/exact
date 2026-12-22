//! Check the applied tables and the retained projection after each edit.
use super::*;
use crate::failure_tests::{Host, Op};
use crate::kept_tests::{booted, settle};

fn compare(delta: &mut Host, whole: &mut Host, step: &'static str) {
    let press = |host: &mut Host| {
        let revision = host.scene.header.revision;
        let before = host.engine.table_work().unwrap().sites_projected;
        assert_eq!(host.apply(&Op::Press(step)), "(Queued, Accepted)", "{step}");
        settle(host).unwrap();
        assert!(host.scene.header.revision > revision, "{step}");
        host.engine.table_work().unwrap().sites_projected - before
    };
    let projected = press(delta);
    let full = press(whole);
    assert_eq!(delta.scene.tables(), whole.scene.tables(), "{step}");
    if cfg!(debug_assertions) {
        assert!(
            projected < full,
            "{step} projected {projected} of {full} nodes"
        );
    }
    #[cfg(debug_assertions)]
    crate::work_tests::in_place_equals_rebuild(&mut delta.engine);
}

// Moving just the wrapper changes every snap target inside it.
// In the keyed pair, a positioned descendant can isolate its wrapper’s next sibling.
const PAGER: &str = r#"component App
  state pages = 5
  state wide = false
  state snapping = true
  state pad = 0
  state shown = 0
  state items = ["a", "b", "c", "d"]
  state label = "day"
  state pair = ["plain", "wrap"]
  action more
    pages = pages + 1
  action fewer
    pages = pages - 1
  action toggle
    snapping = !snapping
  action widen
    wide = !wide
  action shift
    pad = pad + 12
  action next
    shown = shown + 1
  action rotate
    items = items.slice(1).concat(items.slice(0, 1))
  action grow
    items = items.concat([`n${items.length}`])
  action swap
    pair = pair.slice(1).concat(pair.slice(0, 1))
  action add
    pair = pair.concat([`p${pair.length}`])
  action relabel
    label = `${label}!`
  action moved(x: number, y: number)
    shown = shown
  action settled
    shown = shown
  view
    column
      button press=more testId="more"
        text "more"
      button press=fewer testId="fewer"
        text "fewer"
      button press=toggle testId="toggle"
        text "Toggle snap"
      button press=widen testId="widen"
        text "widen"
      button press=shift testId="shift"
        text "shift"
      button press=next testId="next"
        text "next"
      button press=rotate testId="rotate"
        text "rotate"
      button press=grow testId="grow"
        text "grow"
      button press=relabel testId="relabel"
        text "relabel"
      button press=swap testId="swap"
        text "swap"
      button press=add testId="add"
        text "add"
      column
        for part in pair key=part
          column width=10 height=10
            if part == "wrap"
              box position="relative" width=10 height=10
      scroll id="pager" testId="pager" overflow-x="auto" overflow-y="hidden" scroll-snap-type=(snapping ? "x mandatory" : "none") width=(wide ? 300 : 200) height=120 scroll=moved scrollend=settled
        row width=(pages * (wide ? 300 : 200) + pad) height=120
          column margin-left=pad height=120
            row height=120
              for i in range(pages) key=i
                column width=(wide ? 300 : 200) height=120 scroll-snap-align="start" opacity=(i == shown ? 1 : 0.6) testId=`page-${i}`
                  text (i == shown ? `${label} ${i} shown` : `${label} ${i}`)
      list id="todo" testId="todo" virtualized=true estimated-item-height=40 height=200
        for row in items key=row
          column height=40
            box reorderFor="todo" width=24 height=24 position="relative" z-index=(row == "a" ? 2 : 1)
            text `${label} ${row}`
"#;

#[test]
fn a_delta_publishes_the_snap_reorder_and_paint_order_rows_of_a_whole_projection() {
    let plan = contract::compile(PAGER).unwrap();
    let mut delta = booted(&plan);
    let mut whole = booted(&plan);
    whole.engine.tests.seed = Seed::FullProjection;
    assert!(delta.engine.view.sites.snap && delta.engine.view.sites.reorder);
    assert_eq!(delta.scene.tables(), whole.scene.tables());
    let steps = [
        "relabel", "swap", "next", "toggle", "shift", "toggle", "widen", "more", "rotate", "add",
        "next", "fewer", "swap", "grow", "shift", "widen", "relabel", "rotate", "fewer", "more",
    ];
    let mut snapping = true;
    for step in steps {
        compare(&mut delta, &mut whole, step);
        if step == "toggle" {
            snapping = !snapping;
        }
        let sides = &delta.scene.tables().sides;
        assert_eq!(!sides.snapports.is_empty(), snapping, "{step}");
        assert_eq!(!sides.snapareas.is_empty(), snapping, "{step}");
        assert!(!sides.reorders.is_empty(), "{step}");
        assert!(!sides.stacking.is_empty(), "{step}");
    }
}
