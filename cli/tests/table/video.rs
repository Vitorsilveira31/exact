use super::{run, Envelope};

const BROWSER: &[&str] = &[
    r#"poster="https://example.com/cover.jpg""#,
    r#"preload="metadata""#,
    r#"crossorigin="anonymous""#,
    r#"controlslist="nodownload""#,
    "disableremoteplayback=true",
    "disablepictureinpicture=off",
    "preservesPitch=false",
    "playbackVisibilityThreshold=0.5",
    "startTime=1",
    "endTime=2",
];

const PLAYER: &[&str] = &[
    "preferredPeakBitRate=2000",
    "preferredForwardBufferDuration=2",
    "automaticallyWaitsToMinimizeStalling=false",
    "requiresLinearPlayback=true",
    "showsTimecodes=off",
    "allowsVideoFrameAnalysis=false",
    "exitsFullScreenWhenPlaybackEnds=true",
    "canStartPictureInPictureAutomaticallyFromInline=true",
    "preventsDisplaySleepDuringVideoPlayback=false",
];

fn check(host: &str, options: &[&str]) -> Envelope {
    let mut source = String::from("component App:\n  state off = false\n  view:\n    column:\n");
    for option in options {
        // A part of the file has no controls.
        let controls = !option.contains("Time=") || option.contains("currentTime");
        source.push_str(&format!(
            "      video src=\"https://example.com/movie.mp4\" controls={controls} width=320 height=180 {option}\n"
        ));
    }
    run(
        &format!("exact check {host} --strict"),
        &[
            ("app.contract", source.as_bytes()),
            (
                "app.json",
                br#"{"app":{"id":"org.example.player","name":"Player"}}"#,
            ),
        ],
    )
    .0
}

fn refused(host: &str, options: &[&str]) {
    let out = check(host, options);
    assert_eq!(out.exit_code, 1, "{host}: {:?}", out.findings);
    assert_eq!(
        out.findings.len(),
        options.len(),
        "{host}: {:?}",
        out.findings
    );
    for (index, option) in options.iter().enumerate() {
        let name = option.split_once('=').unwrap().0;
        let finding = out
            .findings
            .iter()
            .find(|f| f.message.contains(name))
            .unwrap_or_else(|| panic!("{host}: {name}: {:?}", out.findings));
        assert_eq!(
            finding.range.as_ref().unwrap().line,
            index + 5,
            "{finding:?}"
        );
        assert!(
            finding.message.contains("Remove")
                || finding.fixes.iter().any(|fix| fix.title.contains("Remove")),
            "{finding:?}"
        );
    }
}

#[test]
fn native_video_checks_every_unsupported_binding() {
    let options = [BROWSER, PLAYER].concat();
    for host in ["ios", "macos", "android"] {
        let mut options = options.clone();
        options.retain(|option| {
            let part = option.starts_with("startTime") || option.starts_with("endTime");
            let poster = host == "android" && option.starts_with("poster");
            !part && !poster && !option.starts_with("disablepicture")
        });
        refused(host, &options);
        let playback = "muted=true loop=true playsinline=true autoplay=true paused=off volume=0.5 playbackRate=1.25 currentTime=2";
        let out = check(host, &[playback]);
        assert_eq!(out.exit_code, 0, "{host}: {:?}", out.findings);
    }
}

#[test]
fn a_video_can_keep_the_system_from_floating_it() {
    for host in ["ios", "macos", "android"] {
        for value in ["true", "false", "off"] {
            let out = check(host, &[&format!("disablepictureinpicture={value}")]);
            assert_eq!(out.exit_code, 0, "{host}: {:?}", out.findings);
        }
    }
}

#[test]
fn an_app_hears_the_speed_that_a_person_chose() {
    let run = |host: &str, player: &str, action: &str| {
        let source = format!(
            "component App:\n  state speed = 1\n  {action}\n  view:\n    column:\n      {player} playbackRate=speed ratechange=changed\n      text `${{speed}}`\n"
        );
        run(
            &format!("exact check {host} --strict"),
            &[("app.contract", source.as_bytes()), POSTER[1]],
        )
        .0
    };
    let video = r#"video "https://example.com/lesson.mp4" controls=true width=320 height=180"#;
    let audio = r#"audio "https://example.com/lesson.mp3""#;
    let takes = "action changed(rate: number):\n    speed = rate";
    let leaves = "action changed:\n    speed = 2";
    for action in [takes, leaves] {
        for (host, player) in [
            ("web", video),
            ("web", audio),
            ("ios", video),
            ("macos", video),
        ] {
            let out = run(host, player, action);
            assert_eq!(out.exit_code, 0, "{host} {player}: {:?}", out.findings);
        }
        for (host, player, repair) in [
            ("android", video, "has no speed menu"),
            ("ios", audio, "Put `ratechange` on a `video`"),
            ("macos", audio, "Put `ratechange` on a `video`"),
        ] {
            let out = run(host, player, action);
            assert_eq!(out.exit_code, 1, "{host} {player}");
            let mut found = out.findings.iter();
            assert!(
                found.any(|f| f.range.is_some() && f.message.contains(repair)),
                "{:?}",
                out.findings
            );
        }
    }
    let wrong = run(
        "ios",
        video,
        "action changed(a: number, b: number):\n    speed = a",
    );
    assert!(
        wrong.findings[0].message.ends_with("calls `changed` with the media's `playbackRate` (number) when the action takes it; declare `action changed` or `action changed(playbackRate: number)`"),
        "{:?}",
        wrong.findings
    );
}

#[test]
fn a_host_without_posters_names_what_works_there() {
    let taken = check("android", &BROWSER[..1]);
    assert_eq!(taken.exit_code, 0, "{:?}", taken.findings);
    let instead = r#"component App:
  state waits = true
  action ran:
    waits = false
  view:
    box width=320 height=180 position="relative":
      video src="https://example.com/movie.mp4" controls=true width=320 height=180 play=ran
      if waits:
        image "https://example.com/cover.jpg" alt="" position="absolute" top=0 left=0 width=320 height=180 pointer-events="none"
"#;
    for host in ["ios", "macos"] {
        let refused = check(host, &BROWSER[..1]);
        assert!(
            refused.findings[0].message.ends_with("Remove `poster` from the video. Lay an `image` over it, and hide the image when `play` arrives."),
            "{:?}",
            refused.findings
        );
        let files = [("app.contract", instead.as_bytes()), POSTER[1]];
        let (out, _) = run(&format!("exact check {host} --strict"), &files);
        assert_eq!(out.exit_code, 0, "{host}: {:?}", out.findings);
    }
}

#[test]
fn a_video_plays_a_part_of_its_file_on_apple_and_android() {
    for host in ["ios", "macos", "android"] {
        for options in [
            "startTime=1",
            "endTime=2.5",
            "startTime=1 endTime=2 loop=true",
        ] {
            let out = check(host, &[options]);
            assert_eq!(out.exit_code, 0, "{host}: {:?}", out.findings);
        }
    }
}

#[test]
fn desktop_video_refusals_name_the_part_and_its_remedy() {
    for host in ["linux", "windows"] {
        let out = check(host, &["startTime=1", "endTime=2"]);
        assert_eq!(out.exit_code, 1, "{host}: {:?}", out.findings);
        for (name, line) in [("startTime", 5), ("endTime", 6)] {
            let found = out.findings.iter().any(|f| {
                f.message.contains(name)
                    && f.message.contains("Remove")
                    && f.range.as_ref().is_some_and(|r| r.line == line)
            });
            assert!(found, "{host}: {name}: {:?}", out.findings);
        }
    }
}

#[test]
fn web_video_checks_player_options_and_keeps_browser_attributes() {
    refused("web", PLAYER);
    let out = check("web", BROWSER);
    assert_eq!(out.exit_code, 0, "{:?}", out.findings);
}

const POSTER: super::Files = &[
    (
        "app.contract",
        br#"component App:
  view:
    video src="https://example.com/movie.mp4" poster="https://example.com/cover.jpg" controls=true width=320 height=180
"#,
    ),
    ("app.json", br#"{"app":{"id":"org.example.player","name":"Player"}}"#),
];

#[test]
fn ios_video_stamp_separates_player_settings_from_host_support() {
    let source = std::str::from_utf8(POSTER[0].1).unwrap();
    for sdk in ["simulator", "device"] {
        let command = format!("exact build ios --sdk {sdk} --plan");
        for (option, repair) in [
            ("", None),
            ("disablepictureinpicture=true", None),
            ("disablepictureinpicture=false", None),
            (BROWSER[0], Some("Remove `poster`")),
        ] {
            let video = source.replace(BROWSER[0], option);
            let (plan, _) = run(&command, &[("app.contract", video.as_bytes()), POSTER[1]]);
            assert_eq!(plan.exit_code, 0, "{:?}", plan.findings);
            assert_eq!(
                plan.result["stampable"],
                sdk == "simulator" && repair.is_none()
            );
            let reasons = plan.result["native_reasons"].as_array().unwrap();
            let missing_player = reasons.iter().filter(|r| r["kind"] == "video_unsupported");
            assert_eq!(
                missing_player.count(),
                usize::from(sdk == "device"),
                "{reasons:?}"
            );
            assert!(!plan.text.contains("does not yet link"), "{}", plan.text);
            if let Some(repair) = repair {
                let setting = reasons
                    .iter()
                    .find(|r| r["kind"] == "video_setting_unsupported")
                    .unwrap_or_else(|| panic!("{reasons:?}"));
                let detail = setting["detail"].as_str().unwrap();
                assert!(detail.starts_with("app.contract:3:47: "), "{detail}");
                assert!(
                    detail.contains(repair) && plan.text.contains(detail),
                    "{detail}"
                );
            } else {
                assert!(!plan.text.contains("Remove"), "{}", plan.text);
            }
        }
    }
}

#[cfg(target_os = "macos")]
#[test]
fn macos_video_build_keeps_the_binding_and_product_refusals() {
    let pruned = br#"component App:
  view:
    column:
      Episode(show=false)
component Episode:
  props:
    show: bool
  view:
    if show:
      video src="https://example.com/movie.mp4" poster="https://example.com/cover.jpg"
    else:
      text "Episode"
"#;
    for source in [pruned.as_slice(), POSTER[0].1] {
        let files = &[("app.contract", source), POSTER[1]];
        let (check, _) = run("exact check macos", files);
        let (build, _) = run("exact build macos --unsigned", files);
        assert_eq!(build.exit_code, 1, "{:?}", build.findings);
        let refused = super::finding(&build, "video.poster")
            .unwrap_or_else(|| panic!("{:?}", build.findings));
        let expected = super::finding(&check, "video.poster").unwrap();
        assert!(refused.range.is_some());
        assert_eq!(refused.range, expected.range);
        assert_eq!(refused.message, expected.message);
        for f in &build.findings {
            assert!(f.fixes.iter().any(|fix| matches!(&fix.action,
                exact_diag::Action::Command { argv } if argv == &["exact", "check", "macos", "--json"]
            )), "{f:?}");
        }
    }
}

#[test]
fn an_audio_preloads_everywhere_and_android_names_what_it_refuses() {
    let check = |host: &str, options: &str| {
        let source = format!(
            "component App:\n  state n = 0\n  action f:\n    n = 1\n  view:\n    column:\n      audio \"assets/a.mp3\" {options}\n"
        );
        let manifest = br#"{"app":{"id":"org.example.player","name":"Player"}}"#;
        let files: &[(&str, &[u8])] = &[
            ("app.contract", source.as_bytes()),
            ("app.json", manifest),
            ("assets/a.mp3", b"sound"),
        ];
        run(&format!("exact check {host}"), files).0
    };
    for preload in ["none", "metadata", "auto"] {
        for host in ["ios", "macos", "android"] {
            let out = check(host, &format!("paused=true preload={preload:?}"));
            assert_eq!(out.exit_code, 0, "{host} {preload}: {:?}", out.findings);
        }
    }
    let out = check("android", "preload=\"none\" currentTime=3 controls=true");
    assert_eq!(out.findings.len(), 1, "{:?}", out.findings);
    let finding = &out.findings[0];
    let repair = "Remove `controls` from the audio.";
    assert!(finding.message.contains(repair), "{}", finding.message);
    assert!(finding.range.is_some());
    let out = check("android", "volumechange=f");
    let mut repairs = out.findings.iter().filter_map(|f| f.expected.as_deref());
    let handlers = "On Android, omit the event handlers that this check refuses.";
    assert!(repairs.any(|repair| repair.ends_with(handlers)));
}

#[test]
fn standalone_apple_apps_admit_an_audio_range() {
    let source = r#"component App:
  view:
    audio "https://example.com/lesson.mp3" startTime=12.4 endTime=13.05 playbackRate=0.5
"#;
    for host in ["ios", "web", "android", "macos", "linux", "windows"] {
        let (out, _) = run(
            &format!("exact check {host} --strict"),
            &[
                ("app.contract", source.as_bytes()),
                (
                    "app.json",
                    br#"{"app":{"id":"org.example.player","name":"Player"}}"#,
                ),
            ],
        );
        if matches!(host, "ios" | "macos") {
            assert_eq!(out.exit_code, 0, "{:?}", out.findings);
        } else {
            assert_eq!(out.exit_code, 1, "{host}");
            for name in ["startTime", "endTime"] {
                assert!(
                    out.findings.iter().any(|f| f.message.contains(name)
                        && (f.message.contains("Remove")
                            || f.fixes.iter().any(|fix| fix.title.contains("Remove")))),
                    "{host}: {:?}",
                    out.findings
                );
            }
        }
    }
}
