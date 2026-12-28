//! A video that plays one part of its file, seen in the number that each frame shows.
use super::check_simulator_sources;

#[test]
fn a_video_plays_one_part_of_its_file_and_then_the_next() {
    let (view, _) = include_str!("../../../video/VideoView.swift")
        .split_once("extension SessionView {")
        .unwrap();
    let policy = exact_apple_tool::admit::Playback {
        part: true,
        video_reports: true,
        video_ticks: true,
        ..Default::default()
    }
    .swift();
    let numbers = include_bytes!("../../../../web/tests/fixtures/video-part/assets/numbers.mp4");
    let fast = include_bytes!("../../../../web/tests/fixtures/video-part/assets/fast.mp4");
    let probe = include_str!("../VideoPart.swift")
        .replace("NUMBERS_BYTES", &format!("{numbers:?}"))
        .replace("FAST_BYTES", &format!("{fast:?}"));
    check_simulator_sources(
        &[
            &format!("{policy}{view}"),
            include_str!("../../../video/VideoPart.swift"),
            include_str!("../../../video/VideoReports.swift"),
            include_str!("../../../image-pipeline/ExactAppFiles.swift"),
            &probe,
        ],
        "video part passed",
    );
}
