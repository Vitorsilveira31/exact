use super::{check_simulator_probe, check_simulator_sources};

#[test]
fn a_count_update_preserves_a_swipe_and_each_requested_axis_moves_independently() {
    let presenter = concat!(
        include_str!("../../../swift/ScrollPositionAxes.swift"),
        include_str!("../../../swift/ScrollPosition.swift"),
        include_str!("../../../swift/NoLeftwardScrolls.swift"),
        include_str!("../../../scroll/IndicatorFlash.swift"),
        include_str!("../ScrollPositionScene.swift")
    );
    let probe = include_str!("../ScrollPosition.swift");
    check_simulator_probe(&format!("{presenter}\n{probe}"), "scroll positions passed");
}

#[test]
fn repeated_end_reveals_move_continuously_until_the_reader_takes_over() {
    check_reveals("", include_str!("GrowingEnd.swift"), "growing end passed");
}

#[test]
fn a_smooth_reveal_follows_a_row_that_moves() {
    check_reveals(
        include_str!("../../../reveal/RowReveal.swift"),
        include_str!("FollowedRow.swift"),
        "followed row passed",
    );
}

fn check_reveals(row: &str, probe: &str, passed: &str) {
    let viewport = include_str!("../../../swift/Viewport.swift");
    let movement = &viewport[viewport.find("  private func endRevealActive(").unwrap()
        ..viewport.find("  class ViewportScroll:").unwrap()];
    let base = if row.is_empty() { "End" } else { "Row" };
    let links = format!(
        "typealias ResizeScrollBase = UIScrollView\n{}\n\
         typealias EndRevealScrollBase = ResizeScroll\n\
         typealias ReportingScrollBase = {base}RevealScroll\n{}",
        include_str!("../../../reveal/ResizeScroll.swift"),
        include_str!("../../../reveal/EndReveal.swift"),
    );
    check_simulator_sources(
        &[
            &links,
            include_str!("../../../swift/Reveal.swift"),
            include_str!("../../../keyboard/FieldResize.swift"),
            include_str!("../../../reveal/RevealOffset.swift"),
            include_str!("../../../swift/Reports.swift"),
            include_str!("RevealScene.swift"),
            row,
            include_str!("../navigation/FoldClock.swift"),
            &format!("{movement}\n{probe}"),
        ],
        passed,
    );
}

#[test]
fn plain_scroll_interrupts_end_reveals_without_listeners() {
    let probe = concat!(
        "typealias EndRevealScrollBase = UIScrollView\n",
        include_str!("../../../reveal/EndReveal.swift"),
        include_str!("../../../swift/ScrollInterruption.swift"),
        include_str!("PlainEnd.swift"),
    );
    check_simulator_probe(probe, "plain end passed");
}

#[test]
fn a_cancelled_scroll_drag_releases_once_without_momentum() {
    check_simulator_sources(
        &[
            "import UIKit\ntypealias DragScrollBase = UIScrollView\ntypealias ReportingScrollBase = DragScroll",
            include_str!("../../../scroll/DragStart.swift"),
            include_str!("../../../scroll/DragScroll.swift"),
            include_str!("../../../swift/Reports.swift"),
            include_str!("RevealScene.swift"),
            include_str!("DragRelease.swift"),
        ],
        "drag releases passed",
    );
}
