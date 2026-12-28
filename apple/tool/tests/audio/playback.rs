use super::{check_simulator_probe, fs, repo_root};

/// The player and its view, without the scene that configures them.
fn player(choice: Option<&str>) -> String {
    let choice = exact_apple_tool::build::sounds::session(choice);
    let session = include_str!("../../../sound/AudioSession.swift");
    let (view, _) = include_str!("../../../video/Audio.swift")
        .split_once("extension SessionView {")
        .unwrap();
    let silence = include_str!("Silence.swift");
    let player = include_str!("../../../video/AudioPlayer.swift");
    format!("{choice}{session}\nenum SceneNativeEvent {{ case play, waiting, playing, pause, ended, mediaerror, timeupdate, durationchange }}\n{player}\n{silence}\n{view}")
}

#[test]
fn a_short_sound_cannot_take_the_route_from_a_chapter() {
    let choice = exact_apple_tool::build::sounds::session(Some("playback"));
    let session = include_str!("../../../sound/AudioSession.swift");
    let (imports, body) = session.split_once("func activateSoundSession").unwrap();
    let (check, write) = body.split_once("try session.setCategory").unwrap();
    let order = include_str!("SessionOrder.swift");
    let probe = format!(
        "{imports}\n{choice}\n{order}\nextension SessionOrder {{\nfunc activateSoundSession{check}beforeWrite(longForm)\n    try session.setCategory{write}\n}}"
    );
    check_simulator_probe(&probe, "both orders passed");
}

#[test]
fn the_first_play_selects_the_session_for_a_chapter() {
    let policy = exact_apple_tool::admit::Playback::default().swift();
    let files = include_str!("../../../image-pipeline/ExactAppFiles.swift");
    let probe = r#"@main struct SessionTest {
  @MainActor static func main() throws {
    let shared = AVAudioSession.sharedInstance()
    try shared.setCategory(.soloAmbient)
    let view = SceneAudioView()
    view.resume()
    let root = FileManager.default.temporaryDirectory
    let file = root.appendingPathComponent("assets/tone.wav")
    try FileManager.default.createDirectory(at: file.deletingLastPathComponent(), withIntermediateDirectories: true)
    defer { try? FileManager.default.removeItem(at: file) }
    try silence(seconds: 2, at: file)
    func set(_ flags: UInt32) {
      view.audio.configure(source: "assets/tone.wav", flags: flags, volume: 1, rate: 1.25, bundle: root)
    }
    set(1)
    precondition(shared.category == .soloAmbient)
    set(0)
    precondition(shared.category == expected && shared.routeSharingPolicy == route)
    set(1)
    try shared.setCategory(.soloAmbient)
    set(4)
    precondition(shared.category == .soloAmbient, "muted playback changed the session")
    set(0)
    precondition(shared.category == expected, "unmuting did not select the category")
    precondition(shared.categoryOptions.contains(.mixWithOthers) == mixes)
    precondition(shared.routeSharingPolicy == route)
    set(1)
    set(0)
    precondition(shared.category == expected && shared.routeSharingPolicy == route)
    view.stop()
    print("audio session passed")
  }
}
"#;
    for (choice, category, mixes, route) in [
        ("ambient", "ambient", false, "default"),
        ("playback", "playback", false, "longFormAudio"),
        ("playback-mix", "playback", true, "default"),
    ] {
        // Only the two transitions out of soloAmbient need a category write.
        let view = player(Some(choice));
        let (start, end) = view.split_once("try session.setCategory").unwrap();
        let view = format!(
            "{start}precondition(session.category == .soloAmbient, \"Play rewrote the session category\")\n    try session.setCategory{end}"
        );
        let expected = format!(
            "let expected = AVAudioSession.Category.{category}\nlet mixes = {mixes}\nlet route = AVAudioSession.RouteSharingPolicy.{route}"
        );
        check_simulator_probe(
            &format!("{policy}{files}\n{view}\n{expected}\n{probe}"),
            "audio session passed",
        );
    }
}

#[test]
fn foreground_audio_loops_pauses_and_releases_on_retirement() {
    let view = player(None);
    let files = include_str!("../../../image-pipeline/ExactAppFiles.swift");
    let probe = include_str!("../AudioPlayback.swift");
    let policy = exact_apple_tool::admit::Playback {
        audio_reports: true,
        audio_buffering: true,
        audio_ticks: true,
        ..Default::default()
    }
    .swift();
    check_simulator_probe(
        &format!("{policy}{view}\n{files}\n{probe}"),
        "audio playback passed",
    );
}

#[test]
fn the_level_of_a_sound_follows_its_file() {
    let level = include_str!("../../../video/AudioLevel.swift")
        .replace("@_spi(Playback) import ExactAppModules\n", "")
        .replace("import enum ExactModules.ModuleCallError\n", "");
    let policy = exact_apple_tool::admit::Playback {
        audio_level: true,
        ..Default::default()
    }
    .swift();
    check_simulator_probe(
        &format!(
            "{level}\n{policy}{}\n{}\n{}",
            player(None),
            include_str!("../../../image-pipeline/ExactAppFiles.swift"),
            include_str!("../AudioLevel.swift").replace(
                "clip.mp4",
                concat!(
                    env!("CARGO_MANIFEST_DIR"),
                    "/../../host/macos/tests/mail/clip.mp4"
                )
            )
        ),
        "audio level passed",
    );
}

#[test]
#[ignore = "links three release products with the iOS Simulator SDK"]
fn foreground_audio_symbols_are_absent_from_hello() {
    use exact_apple_tool::build::{build_app_core_from, Options};
    let dir = tempfile::tempdir().unwrap();
    let source = dir.path().join("app.contract");
    fs::write(
        &source,
        "component App\n  view\n    audio \"app:/assets/quiet.wav\" paused=true\n",
    )
    .unwrap();
    let restored = dir.path().join("restored.contract");
    fs::write(
        &restored,
        "component App:\n  state top = 0\n  action rolled(x: number, y: number):\n    top = y\n  view:\n    scroll height=200 scroll=rolled:\n      audio \"app:/assets/quiet.wav\" currentTime=15\n      text `${top}`\n",
    )
    .unwrap();
    let hello = repo_root().join("apps/hello/app.contract");
    for (app, entry, selected) in [
        ("audio-control", hello, false),
        ("audio-player", source, true),
        ("audio-restored", restored, true),
    ] {
        let options = Options {
            simulator: true,
            development: false,
            reference: false,
        };
        let product = build_app_core_from(options, app, &entry).unwrap();
        let symbols =
            fs::read_to_string(product.bundle.parent().unwrap().join("symbols.txt")).unwrap();
        for token in ["SceneAudioView", "OBJC_CLASS_$_AVPlayer", "ExactAppFiles"] {
            assert_eq!(symbols.contains(token), selected, "{app}: {token}");
        }
        let reports = app == "audio-restored";
        for token in ["reportAudio", "AudioPlayerC4seek"] {
            assert_eq!(symbols.contains(token), reports, "{app}: {token}");
        }
        assert!(!symbols.contains("SceneVideoView"));
    }
}

#[test]
fn only_audible_players_continue_and_a_system_pause_survives_foregrounding() {
    let policy = exact_apple_tool::admit::Playback {
        audio: true,
        remote_seek: true,
        audio_reports: true,
        audio_buffering: true,
        audio_ticks: true,
        audio_level: false,
        video_seek: false,
        video_reports: false,
        video_ticks: false,
        video_seeked: false,
        video_policy: true,
        part: false,
        audio_part: true,
        picture: false,
        background: true,
        exclusive: true,
        artwork: true,
    }
    .swift();
    let files = include_str!("../../../image-pipeline/ExactAppFiles.swift");
    let audio = player(Some("playback"));
    let video = include_str!("../../../video/VideoView.swift")
        .split_once("extension SessionView {")
        .unwrap()
        .0;
    let controls = include_str!("../../../video/PlaybackControls.swift");
    let clip = include_bytes!("../../../../host/macos/tests/mail/clip.mp4");
    let probe =
        include_str!("../BackgroundPlayback.swift").replace("CLIP_BYTES", &format!("{clip:?}"));
    let host = format!("{policy}{files}\n{audio}\n{video}\n{controls}")
        .replace(".setActive(true)", ".recordActivation()")
        .replace("MPNowPlayingInfoCenter.default()", "checkedCenter()")
        .replace(".removeTarget(self)", ".unregister(self)");
    check_simulator_probe(&format!("{host}\n{probe}"), "background playback passed");
}
