#[test]
fn video_controls_predicate_and_cli_query_gate_opt_in_linking() {
    let cases = [
        ("component App\n  view\n    text \"hello\"\n", false, false),
        (
            "component App\n  view\n    video \"demo.mp4\" width=160 height=90\n",
            true,
            false,
        ),
        (
            "component App\n  view\n    video \"demo.mp4\" controls=false width=160 height=90\n",
            true,
            false,
        ),
        (
            "component App\n  view\n    video \"demo.mp4\" controls=true width=160 height=90\n",
            true,
            true,
        ),
        (
            "component App\n  state shown = false\n  view\n    video \"demo.mp4\" controls=shown width=160 height=90\n",
            true,
            true,
        ),
        (
            "component App\n  view\n    audio \"demo.mp3\" controls=true\n",
            false,
            false,
        ),
        (
            "component App\n  view\n    column\n      audio \"demo.mp3\" controls=true\n      video \"demo.mp4\" controls=false width=160 height=90\n",
            true,
            false,
        ),
    ];
    let dir =
        std::env::temp_dir().join(format!("exact-core-video-controls-{}", std::process::id()));
    std::fs::create_dir_all(&dir).unwrap();
    for (idx, (src, want_video, want_controls)) in cases.iter().enumerate() {
        let plan = contract::compile(src).unwrap();
        assert_eq!(
            exact_core_link::plan_uses_video(&plan),
            *want_video,
            "{src}"
        );
        assert_eq!(
            exact_core_link::plan_uses_video_controls(&plan),
            *want_controls,
            "{src}"
        );
        let path = dir.join(format!("case-{idx}.plan"));
        std::fs::write(&path, plan.encode()).unwrap();
        let out = std::process::Command::new(env!("CARGO_BIN_EXE_exact-core-link"))
            .args(["--has-video", "--has-video-controls", "--has-audio"])
            .arg(&path)
            .output()
            .unwrap();
        assert!(out.status.success(), "{out:?}");
        let sound = src.contains(" audio ");
        let expected = [*want_video, *want_controls, sound].map(|on| if on { "1" } else { "0" });
        let expected = expected.join(" ") + "\n";
        assert_eq!(String::from_utf8(out.stdout).unwrap(), expected, "{src}");
    }
    std::fs::remove_dir_all(&dir).unwrap();
}

#[test]
fn only_a_continuing_video_selects_the_android_playback_service() {
    use exact_core_link::android_background_playback;
    let source = r#"
component App:
  state background = true
  view:
    video "assets/clip.mp4" audiovisualBackgroundPlaybackPolicy=(background ? "continuesIfPossible" : "pauses")
"#;
    let plan = contract::compile(source).unwrap();
    assert_eq!(
        android_background_playback(&plan, Some("playback")),
        Ok(true)
    );
    for session in [None, Some("ambient"), Some("playback-mix")] {
        let error = android_background_playback(&plan, session).unwrap_err();
        assert!(
            error.contains("audio_session")
                && error.contains("audiovisualBackgroundPlaybackPolicy")
        );
    }
    let foreground =
        contract::compile(&source.replace("continuesIfPossible", "automatic")).unwrap();
    assert_eq!(android_background_playback(&foreground, None), Ok(false));
    assert_eq!(
        android_background_playback(&foreground, Some("playback")),
        Ok(false)
    );
}

#[test]
fn only_a_named_picture_links_the_artwork_of_the_system_controls() {
    for (artwork, linked) in [("\"\"", false), ("\"assets/a.png\"", true), ("cover", true)] {
        let plan = contract::compile(&format!(
            "component App:\n  state cover = \"\"\n  view:\n    audio \"assets/a.mp3\" metadata=MediaMetadata(title=\"One\", artist=\"\", album=\"\", artwork={artwork})\n"
        ))
        .unwrap();
        let uses = exact_core_link::plan_uses_media_artwork(&plan);
        assert_eq!(uses, linked, "{artwork}");
    }
}

#[test]
fn an_audio_takes_the_android_playback_service_from_the_playback_session() {
    use exact_core_link::android_background_playback;
    let audio = "component App:\n  view:\n    audio \"assets/chapter.mp3\"\n";
    let plan = contract::compile(audio).unwrap();
    for (session, linked) in [
        (Some("playback"), true),
        (Some("playback-mix"), false),
        (Some("ambient"), false),
        (None, false),
    ] {
        assert_eq!(android_background_playback(&plan, session), Ok(linked));
    }
}
