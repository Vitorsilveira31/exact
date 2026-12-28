//! Native playback controls enter only a standalone AppKit product whose plan can show them
//! (`LLP 1042`, `P9`).

use exact_core_plan::{AdmissionHost, StyleColumn};
use exact_macos::{
    admit_plan,
    build::{emit_links, select_for_plan},
    MacosAppConfig,
};

const REFUSAL: &str = "host.macos.video-controls";

fn app(body: &str) -> exact_plan::Plan {
    contract::compile(&format!(
        "component App:\n  state shown = false\n  action stop:\n    shown = false\n  view:\n{body}"
    ))
    .unwrap()
}

fn video(props: &str) -> exact_plan::Plan {
    app(&format!(
        "    video src=\"https://media.example/clip.mp4\" {props} width=320 height=180\n"
    ))
}

/// The keys `exact check` reports as missing on `host`.
fn missing(host: AdmissionHost, plan: &exact_plan::Plan) -> Vec<String> {
    exact_core_link::dynamic_images(StyleColumn::Web)
        .admit_on(host, plan, |_, _| {})
        .unwrap()
        .missing
        .into_keys()
        .collect()
}

#[test]
fn seeded_appkit_admits_video_controls_and_nothing_else_with_them() {
    let dir = tempfile::tempdir().unwrap();
    for (props, requested) in [
        ("", false),
        ("controls=false", false),
        ("controls=true", true),
        ("controls=shown", true),
    ] {
        let plan = video(props);
        let refuses = |host| missing(host, &plan).contains(&"value.prop.controls".to_owned());
        assert!(!refuses(AdmissionHost::AppKit), "{props}");
        assert_eq!(refuses(AdmissionHost::Portable), requested, "{props}");
        assert_eq!(refuses(AdmissionHost::Gtk), requested, "{props}");
        // The build admits through the same AppKit rules as the check.
        admit_plan(&plan, dir.path(), false)
            .unwrap_or_else(|refusals| panic!("{props}: {refusals:?}"));
    }

    // An app hears its video with and without the controls.
    for props in ["controls=true ended=stop", "controls=false ended=stop"] {
        let plan = video(props);
        assert_eq!(missing(AdmissionHost::AppKit, &plan), [""; 0], "{props}");
        admit_plan(&plan, dir.path(), false)
            .unwrap_or_else(|refusals| panic!("{props}: {refusals:?}"));
    }

    let audio = app("    audio \"https://media.example/clip.mp3\" controls=true\n");
    assert!(!exact_core_link::plan_uses_video_controls(&audio));
    let keys = missing(AdmissionHost::AppKit, &audio);
    assert!(keys.contains(&"node.Audio".to_owned()), "{keys:?}");
}

#[test]
fn seeded_avkit_is_linked_only_for_a_plan_that_can_show_controls() {
    let config = MacosAppConfig::defaults_for("Clips");
    let stub = "func presentMacVideoControls(_ view: SceneVideoView, _ shown: Bool) {}";
    for (plan, has_video, controls) in [
        (app("    text \"Hello\"\n"), false, false),
        (video(""), true, false),
        (video("controls=false"), true, false),
        (video("controls=true"), true, true),
        (video("controls=shown"), true, true),
    ] {
        for release in [false, true] {
            let selected = select_for_plan(&plan, &config, release);
            let linked = (selected.video, selected.video_controls);
            assert_eq!(linked, (has_video, controls));
            let (header, links) = emit_links(&selected);
            assert_eq!(links.contains("presentPlaybackControls"), controls);
            assert_eq!(links.contains(stub), has_video && !controls);
            // Hello and every other plan without a video name none of the player.
            assert_eq!(links.contains("SceneVideoView"), has_video);
            assert!(!header.contains("AVKit") && !links.contains("AVKit"));
        }
    }

    // A video without controls compiles no reference to AVKit.
    let player = include_str!("../../swift/VideoView.swift");
    assert!(!player.contains("import AVKit") && !player.contains("AVPlayerView"));
    assert!(include_str!("../../swift/VideoControls.swift").contains("import AVKit"));
}

#[test]
fn seeded_origin_products_refuse_video_controls_at_their_bindings() {
    let dir = tempfile::tempdir().unwrap();
    for (props, requested) in [
        ("", false),
        ("controls=false", false),
        ("controls=true", true),
        ("controls=shown", true),
    ] {
        let mixed = app(&format!(
            r#"    column:
      audio "https://media.example/clip.mp3" controls=true
      video "https://media.example/clip.mp4" {props} width=320 height=180
"#
        ));
        for (plan, has_audio) in [(video(props), false), (mixed, true)] {
            assert_eq!(
                exact_core_link::plan_uses_video_controls(&plan),
                requested,
                "{props}"
            );
            let refusals = admit_plan(&plan, dir.path(), true)
                .err()
                .unwrap_or_default();
            assert_eq!(
                refusals
                    .iter()
                    .any(|r| r.key.as_deref() == Some("node.Audio")),
                has_audio,
                "{props}: {refusals:?}"
            );
            let refusal = refusals.iter().find(|r| r.key.as_deref() == Some(REFUSAL));
            assert_eq!(refusal.is_some(), requested, "{props}: {refusals:?}");
            if let Some(refusal) = refusal {
                assert_eq!(refusal.sites.len(), 1, "{props}");
                assert!(refusal
                    .guidance
                    .as_deref()
                    .unwrap()
                    .contains("controls=false"));
            }
            // Standalone products have no Origin restriction, even when audio is refused.
            let standalone = admit_plan(&plan, dir.path(), false)
                .err()
                .unwrap_or_default();
            assert!(standalone.iter().all(|r| r.key.as_deref() != Some(REFUSAL)));
        }
    }
}

#[test]
fn only_a_standalone_app_with_a_video_moves_it_with_fast_seek() {
    let dir = tempfile::tempdir().unwrap();
    let video = r#"video "https://media.example/clip.mp4" id="clip" width=320 height=180"#;
    for (leaf, command, moves) in [
        (video, r#"fastSeek("clip", 60)"#, true),
        (video, "n = 1", false),
        (r#"text "Silent""#, r#"fastSeek("clip", 60)"#, false),
    ] {
        let plan = contract::compile(&format!(
            "component App:\n  state n = 0\n  action read:\n    {command}\n  view:\n    column:\n      {leaf}\n      button `${{n}}` press=read\n"
        ))
        .unwrap();
        let refused = |is_origin| {
            let refusals = admit_plan(&plan, dir.path(), is_origin).err();
            let mut keys = refusals.iter().flatten().map(|r| r.key.as_deref());
            keys.any(|key| key == Some("command.fastSeek"))
        };
        let seeks = command.starts_with("fastSeek");
        assert_eq!([refused(false), refused(true)], [seeks && !moves, seeks]);
        let selected = select_for_plan(&plan, &MacosAppConfig::defaults_for("Clips"), true);
        let (_, links) = emit_links(&selected);
        assert_eq!(
            links.contains("?.seek(to: second)"),
            moves,
            "{leaf} {command}"
        );
        let playback = selected.archive_plan.playback;
        assert_eq!(
            (playback.video_seek, selected.host_commands),
            (moves, moves)
        );
    }
}

#[test]
fn a_video_floats_for_its_words_and_only_then_links_its_window() {
    let dir = tempfile::tempdir().unwrap();
    let app = |leaf: &str, command: &str| {
        contract::compile(&format!(
            "component App:\n  state n = 0\n  action go:\n    {command}\n  view:\n    column:\n      {leaf}\n      button `${{n}}` press=go\n"
        ))
        .unwrap()
    };
    let video = r#"video "https://media.example/clip.mp4" id="clip" width=320 height=180"#;
    let request = r#"requestPictureInPicture("clip")"#;
    for (attributes, command, floats) in [
        ("", request, true),
        ("", "exitPictureInPicture()", true),
        ("leavepictureinpicture=go", "n = 1", true),
        ("controls=true disablepictureinpicture=false", "n = 1", true),
        (
            "controls=true disablepictureinpicture=(n > 1)",
            "n = 1",
            true,
        ),
        ("controls=true disablepictureinpicture=true", "n = 1", false),
        ("disablepictureinpicture=false", "n = 1", false),
        ("controls=true", "n = 1", false),
    ] {
        let plan = app(&format!("{video} {attributes}"), command);
        admit_plan(&plan, dir.path(), false).unwrap_or_else(|r| panic!("{attributes}: {r:?}"));
        let selected = select_for_plan(&plan, &MacosAppConfig::defaults_for("Clips"), true);
        let (header, links) = emit_links(&selected);
        assert_eq!(selected.video_picture, floats, "{attributes} {command}");
        assert_eq!(selected.archive_plan.playback.picture, floats);
        assert_eq!(header.contains("traverse"), floats, "{attributes}");
        assert_eq!(links.contains("func floatMacVideo"), !floats);
        assert_eq!(
            links.contains("{ floatMacVideo(host, kind, word) }"),
            floats
        );
        assert!(!links.contains("AVKit"));
        let shared = admit_plan(&plan, dir.path(), true).err();
        let mut keys = shared.iter().flatten().map(|r| r.key.as_deref());
        let named = floats && !attributes.contains("controls");
        assert_eq!(
            keys.any(|key| key == Some("command.requestPictureInPicture")),
            named,
            "{attributes}"
        );
    }
    let window = r#"requestPictureInPicture("clip", presentation="window")"#;
    for (leaf, command, repair) in [
        (r#"text "Film""#, request, "the id of a video"),
        (video, window, "Remove the image window options"),
    ] {
        let refusals = admit_plan(&app(leaf, command), dir.path(), false).unwrap_err();
        assert!(
            refusals.iter().any(|r| r.message.contains(repair)),
            "{refusals:?}"
        );
    }
}

#[test]
fn only_a_standalone_app_that_hears_its_video_links_the_reports() {
    let dir = tempfile::tempdir().unwrap();
    for (event, ticks) in [
        ("", false),
        ("play=stop", false),
        ("pause=stop", false),
        ("ended=stop", false),
        ("seeked=stop", false),
        ("error=told", false),
        ("durationchange=sized", false),
        ("ratechange=sized", false),
        ("ratechange=stop", false),
        ("timeupdate=sized", true),
    ] {
        let plan = contract::compile(&format!(
            "component App:\n  state n = 0\n  action stop:\n    n = 1\n  action told(message: string):\n    n = message == \"\" ? 0 : 1\n  action sized(seconds: number):\n    n = seconds\n  view:\n    column:\n      video \"https://media.example/clip.mp4\" {event}\n      text `${{n}}`\n"
        ))
        .unwrap();
        admit_plan(&plan, dir.path(), false).unwrap_or_else(|r| panic!("{event}: {r:?}"));
        let shared = admit_plan(&plan, dir.path(), true).err();
        let named =
            (shared.iter().flatten()).any(|r| r.key.as_deref() == Some("handlers.player-unlinked"));
        let selected = select_for_plan(&plan, &MacosAppConfig::defaults_for("Clips"), true);
        let (_, links) = emit_links(&selected);
        let hears = !event.is_empty();
        assert_eq!(
            [
                named,
                selected.video_reports,
                links.contains("reportMacVideo(vid, host, id)")
            ],
            [hears; 3],
            "{event}"
        );
        let playback = selected.archive_plan.playback;
        assert_eq!(
            (playback.video_reports, playback.video_ticks),
            (hears, ticks)
        );
        assert_eq!(links.contains("videoSeeked = true"), event == "seeked=stop");
        assert_eq!(links.contains("videoTicks = true"), ticks, "{event}");
    }
    let mixed = app(
        "    column seeked=stop:\n      video src=\"https://media.example/clip.mp4\" pause=stop\n",
    );
    let selected = select_for_plan(&mixed, &MacosAppConfig::defaults_for("Clips"), true);
    assert!(selected.video_reports && !selected.archive_plan.playback.video_seeked);
    assert!(admit_plan(&mixed, dir.path(), false).is_err());
    let stray = app("    column pause=stop:\n      video src=\"https://media.example/clip.mp4\"\n");
    let refusals = admit_plan(&stray, dir.path(), false).unwrap_err();
    assert_eq!(refusals[0].key.as_deref(), Some("handlers.player-target"));
    let repair = refusals[0].guidance.as_deref();
    assert_eq!(repair, Some("Put this handler on a `video` or an `audio`."));
}

#[test]
fn only_an_app_that_plays_a_part_of_a_video_links_it() {
    let dir = tempfile::tempdir().unwrap();
    for (attributes, part) in [
        ("", false),
        ("currentTime=2", false),
        ("startTime=2", true),
        ("endTime=(shown ? 2 : 3)", true),
    ] {
        let plan = app(&format!(
            "    video \"https://media.example/clip.mp4\" {attributes}\n"
        ));
        admit_plan(&plan, dir.path(), false).unwrap_or_else(|r| panic!("{attributes}: {r:?}"));
        let selected = select_for_plan(&plan, &MacosAppConfig::defaults_for("Clips"), true);
        assert_eq!(
            [selected.video_part, selected.archive_plan.playback.part],
            [part; 2],
            "{attributes}"
        );
        let shared = admit_plan(&plan, dir.path(), true).err();
        let refusal = shared
            .iter()
            .flatten()
            .find(|r| r.message.contains("`startTime`"));
        let expected = part.then(|| format!("prop.{}", attributes.split_once('=').unwrap().0));
        assert_eq!(
            refusal.and_then(|r| r.key.as_ref()),
            expected.as_ref(),
            "{attributes}: {shared:?}"
        );
    }
}
