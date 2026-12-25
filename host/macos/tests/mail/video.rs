//! Saved and bundled video playback, controls and row retirement on AppKit.
use super::exercise_list_fixture;

#[test]
#[ignore = "plays and retires saved and bundled video in a worker list"]
fn list_video_on_appkit() {
    exercise_list_video(true);
}

#[test]
#[ignore = "plays and retires saved and bundled video with the worker disabled"]
fn list_video_on_main() {
    exercise_list_video(false);
}

fn exercise_list_video(worker: bool) {
    exercise_list_fixture(
        worker,
        "Video",
        include_str!("video.contract"),
        include_str!("VideoWindow.swift"),
    );
}

#[test]
#[ignore = "shows, toggles and retires AVKit playback controls on bundled video"]
fn video_controls_on_appkit() {
    exercise_list_fixture(
        true,
        "VideoControls",
        include_str!("video_controls.contract"),
        include_str!("VideoControlsWindow.swift"),
    );
}

#[test]
#[ignore = "opens the system's floating video window on an unlocked screen"]
fn a_video_floats_above_other_apps() {
    for worker in [true, false] {
        exercise_list_fixture(
            worker,
            "VideoPicture",
            include_str!("video_picture.contract"),
            include_str!("VideoPictureWindow.swift"),
        );
    }
}
