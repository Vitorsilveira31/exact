//! Which players and ranges an Android app links, and what it refuses.
use super::*;

#[test]
fn android_moves_a_video_or_an_audio_and_refuses_fast_seek_without_one() {
    // A computed id keeps the compiler from naming the player.
    let plan = |player: &str| {
        contract::compile(&format!(
            r#"component App
  state track = "one"
  action go
    fastSeek(track, 2)
  action pick
    track = "two"
  view
    column
      button "Go" press=go
      button "Pick" press=pick
{player}"#
        ))
        .unwrap()
    };
    for target in android_targets() {
        for player in [
            "audio \"song.mp3\"",
            "audio \"song.mp3\" currentTime=3",
            "video \"clip.mp4\"",
        ] {
            let plan = plan(&format!("      {player} id=track\n"));
            require_presenters(&plan, Some(target)).unwrap();
            let checked = crate::DYNAMIC
                .admit_on(AdmissionHost::AndroidCanvas, &plan, |_, _| {})
                .unwrap();
            assert!(checked.missing.is_empty(), "{:?}", checked.missing);
        }
        let error = require_presenters(&plan(""), Some(target)).unwrap_err();
        assert!(error.contains("`fastSeek` needs a `video`"), "{error}");
    }
    for (player, moves) in [
        ("audio \"song.mp3\"", false),
        ("audio \"song.mp3\" currentTime=3", true),
        ("video \"clip.mp4\" currentTime=3", false),
    ] {
        let source = format!("component App\n  view\n    {player}\n");
        let plan = contract::compile(&source).unwrap();
        assert_eq!(exact_core_plan::uses_media_seek(&plan), moves, "{player}");
    }
}

#[test]
fn android_floats_a_video_and_refuses_what_its_small_window_cannot_show() {
    let plan = |target: &str, command: &str| {
        contract::compile(&format!(
            r#"component App
  state heard = ""
  action go
    {command}
  action entered
    heard = "in"
  action refused(reason: string)
    heard = reason
  view
    column
      button "Go" press=go
      {target}
      text heard
"#
        ))
        .unwrap()
    };
    let float = r#"requestPictureInPicture("film")"#;
    let film = r#"video "film.mp4" id="film" disablepictureinpicture=true enterpictureinpicture=entered pictureinpictureerror=refused"#;
    let window = r#"requestPictureInPicture("film", presentation="window")"#;
    for target in android_targets() {
        for command in [float, "exitPictureInPicture()"] {
            require_presenters(&plan(film, command), Some(target)).unwrap();
        }
        for (node, command, repair) in [
            (
                "text \"No film\"",
                "exitPictureInPicture()",
                "the `id` of a video, or remove",
            ),
            (film, window, "Remove the image window options"),
        ] {
            let error = require_presenters(&plan(node, command), Some(target)).unwrap_err();
            assert!(error.contains(repair), "{error}");
        }
    }
    let checked = crate::DYNAMIC
        .admit_on(AdmissionHost::AndroidCanvas, &plan(film, float), |_, _| {})
        .unwrap();
    assert!(checked.missing.is_empty(), "{:?}", checked.missing);
}

#[test]
fn android_links_a_range_and_refuses_the_inputs_it_cannot_draw() {
    for (kind, repair) in [
        ("range", None),
        ("radio", Some("button")),
        ("time", None),
        ("datetime-local", None),
        ("color", Some("text field")),
        ("month", Some("text field")),
        ("week", Some("text field")),
    ] {
        let source =
            format!("component App:\n  view:\n    input type=\"{kind}\" aria-label=\"Level\"\n");
        let plan = contract::compile(&source).unwrap();
        for target in android_targets() {
            let linked = emit_for(&plan, false, false, false, Some(target), false, false);
            let Some(repair) = repair else {
                linked.unwrap();
                continue;
            };
            let error = linked.expect_err("Android has no presenter for this control");
            assert!(error.contains(kind) && error.contains(repair), "{error}");
        }
    }
}

#[test]
fn android_admits_sounds_and_app_json_names_their_session() {
    let app = |command: &str| {
        contract::compile(&format!(
            "component App:\n  action go:\n    {command}\n  view:\n    button \"Go\" press=go\n"
        ))
        .unwrap()
    };
    let plan = app("stopSounds()");
    let links = crate::dynamic(StyleColumn::Ios);
    for (name, host, missing) in [
        ("Android", AdmissionHost::AndroidCanvas, None),
        ("hybrid", AdmissionHost::AndroidHybrid, None),
        ("Linux", AdmissionHost::Gtk, Some(1)),
    ] {
        let report = links.admit_on(host, &plan, |_, _| {}).unwrap();
        let found = report.missing.get("command.stopSounds").copied();
        assert_eq!(found, missing, "{name}");
    }

    let manifest = std::env::temp_dir().join(format!("exact-sounds-{}.json", std::process::id()));
    let session = |plan: &Plan, fields: &str| {
        let text = format!(r#"{{"id":"org.exact.pad","name":"Pad"{fields}}}"#);
        std::fs::write(&manifest, text).unwrap();
        let session = crate::app_sound_session(plan, &manifest);
        std::fs::remove_file(&manifest).unwrap();
        session
    };
    let playback = r#","audio_session":"playback""#;
    assert_eq!(session(&plan, ""), Ok(Some("ambient".into())));
    assert_eq!(session(&plan, playback), Ok(Some("playback".into())));
    assert!(session(&plan, r#","audio_session":"loud""#).is_err());
    assert_eq!(session(&app("haptic(\"success\")"), playback), Ok(None));
}
