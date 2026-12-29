//! Hostless integration & contract tests for native `<video>` (`NodeType::Video`, `Table::VideoMedia`,
//! `EXVD` delta wire tail, conditional branch arms, dynamic `src`/`paused`/`muted`/`loop`/`object-fit`,
//! and P9 opt-in build isolation).

mod wire;

const BUILD: &str = concat!(
    include_str!("../build.sh"),
    include_str!("../host-sources.sh")
);

/// Runs the source selection of `build.sh` for an app with a video, with images, both or neither.
#[cfg(unix)]
#[test]
fn each_kind_of_media_links_only_its_own_player_and_reader() {
    let hybrid = env!("CARGO_MANIFEST_DIR");
    let recipe = BUILD;
    let block = |test: &str, first: &str| {
        let start = format!("if [ {test} ]; then\n    {first} ");
        assert_eq!(recipe.matches(&start).count(), 1, "{test}");
        let (_, rest) = recipe.split_once(&start).unwrap();
        format!("{start}{}\nfi\n", rest.split_once("\nfi\n").unwrap().0)
    };
    let script = format!(
        "root=$1 has_video=$2 has_audio=$3 has_images=$4 has_background_playback=$5\n\
         has_image_data=$6 has_media_artwork=$6 has_image_events=0 has_image_sizes=0 has_video_controls=0 host_dir=$1/android/hybrid/app/src/main/java/exact/android\n\
         set --\n{}{}{}{}printf '%s\\n' \"$@\"",
        block(r#""$has_video" = "1""#, "set --"),
        block(r#""$has_audio" = "1""#, "set --"),
        block(r#""$has_video$has_audio" != "00""#, "set --"),
        block(r#""$has_images" = "1""#, "for imf in")
    );
    for (video, audio, images, service, data, expected) in [
        (
            "1",
            "0",
            "0",
            "0",
            "0",
            &[
                "ExactVideoHost.kt",
                "MediaSource.kt",
                "AppFiles.kt",
                "PlaybackServiceStub.kt",
            ][..],
        ),
        (
            "0",
            "1",
            "0",
            "0",
            "0",
            &[
                "ExactAudioHost.kt",
                "MediaSource.kt",
                "AppFiles.kt",
                "PlaybackServiceStub.kt",
            ],
        ),
        (
            "1",
            "1",
            "1",
            "1",
            "1",
            &[
                "ExactVideoHost.kt",
                "ExactAudioHost.kt",
                "MediaSource.kt",
                "PlaybackService.kt",
                "MediaArtwork.kt",
                "AppFiles.kt",
                "AppImages.kt",
                "ImageData.kt",
                "ImageDiskCache.kt",
                "ImageResultsStub.kt",
                "ImageShrink.kt",
                "ImageStore.kt",
            ],
        ),
        (
            "0",
            "1",
            "0",
            "1",
            "0",
            &[
                "ExactAudioHost.kt",
                "MediaSource.kt",
                "AppFiles.kt",
                "PlaybackService.kt",
                "MediaArtworkStub.kt",
            ],
        ),
        (
            "0",
            "0",
            "1",
            "0",
            "0",
            &[
                "AppFiles.kt",
                "AppImages.kt",
                "ImageDataStub.kt",
                "ImageDiskCache.kt",
                "ImageResultsStub.kt",
                "ImageShrink.kt",
                "ImageStore.kt",
            ],
        ),
        ("0", "0", "0", "0", "0", &[]),
    ] {
        let run = std::process::Command::new("sh")
            .args(["-euc", &script, "sh"])
            .arg(format!("{hybrid}/../.."))
            .args([video, audio, images, service, data])
            .output()
            .unwrap();
        assert!(run.status.success(), "{run:?}");
        let sources = String::from_utf8(run.stdout).unwrap();
        let names: Vec<_> = sources
            .lines()
            .filter_map(|path| path.rsplit('/').next())
            .filter(|name| {
                ["App", "Image", "Media", "Playback", "SourcePictures"]
                    .iter()
                    .any(|start| name.starts_with(start))
                    || name.ends_with("Host.kt")
            })
            .collect();
        assert_eq!(
            names, expected,
            "video {video}, audio {audio}, images {images}, service {service}"
        );
    }
}

/// Runs the asset staging of `build.sh` on every kind of sound beside a video.
#[cfg(unix)]
#[test]
fn the_build_stages_every_kind_of_sound_for_an_app_with_an_audio() {
    let recipe = include_str!("../package-apk.sh");
    let (_, rest) = recipe
        .split_once("\"$has_pictures\" \"$has_video\" \"$has_fonts\" \"$has_audio\" \"$has_sounds\" <<'PYEOF'\n")
        .unwrap();
    let (script, _) = rest.split_once("\nPYEOF\n").unwrap();
    let stage = std::path::Path::new(env!("CARGO_TARGET_TMPDIR"))
        .join(format!("staged-sounds-{}", std::process::id()));
    let (assets, upper) = (stage.join("assets"), stage.join("upper"));
    for (folder, names) in [
        (
            &assets,
            &[
                "a.mp3", "b.m4a", "c.aac", "d.wav", "e.flac", "f.ogg", "g.mp4",
            ][..],
        ),
        (&upper, &["h.WAV"]),
    ] {
        std::fs::create_dir_all(folder).unwrap();
        for name in names {
            std::fs::write(folder.join(name), b"x").unwrap();
        }
    }
    let run = |from: &std::path::Path, to: &str, audio: &str, short: &str| {
        let to = stage.join(to);
        let run = std::process::Command::new("python3")
            .args(["-c", script])
            .args([from, &to])
            .args(["0", "0", "0", audio, short])
            .output()
            .unwrap();
        let mut names: Vec<_> = std::fs::read_dir(to)
            .into_iter()
            .flatten()
            .map(|entry| entry.unwrap().file_name().into_string().unwrap())
            .collect();
        names.sort();
        (run.status.success(), names.join(" "))
    };
    let sounds = "a.mp3 b.m4a c.aac d.wav e.flac f.ogg";
    for name in sounds.split(' ') {
        let stored = format!("    -0 {} \\\n", &name[1..]);
        assert!(recipe.contains(&stored), "aapt2 compresses {name}");
    }
    assert!(BUILD.contains("\"$has_audio:--cfg exact_audio\""));
    assert_eq!(run(&assets, "with", "1", "0"), (true, sounds.into()));
    assert_eq!(run(&assets, "without", "0", "0"), (true, String::new()));
    // A short sound is a WAV file.
    assert_eq!(run(&assets, "short", "0", "1"), (true, "d.wav".into()));
    assert_eq!(
        run(&upper, "short-refused", "0", "1"),
        (false, String::new())
    );
    assert_eq!(run(&upper, "refused", "1", "0"), (false, String::new()));
    std::fs::remove_dir_all(stage).unwrap();
}

#[cfg(all(exact_native, exact_video))]
mod video_tests {
    use exact_android::{FixedMeasure, Session};
    use exact_engine_api::{SafeAreaInsets, Viewport};

    fn viewport() -> Viewport {
        Viewport {
            width: 390.0,
            height: 844.0,
            font: 16.0,
        }
    }

    fn compile_plan(source: &str) -> Vec<u8> {
        contract::compile(source)
            .expect("compile video contract")
            .encode()
    }

    const VIDEO_APP: &str = r##"
component App
  state clip = "assets/videos/demo-a.mp4"
  state isPaused = false
  state isMuted = true
  state showHero = true
  state speed = 1
  state loudness = 1
  state time = 0
  action swapClip
    clip = "assets/videos/demo-b.m4v"
  action togglePause
    isPaused = !isPaused
  action toggleMute
    isMuted = !isMuted
  action toggleHero
    showHero = !showHero
  action skipAhead
    speed = 2
    loudness = 0.25
    time = 12.5
  view
    column width="100%" height="100%"
      if showHero
        video clip paused=isPaused loop=true muted=isMuted playbackRate=speed volume=loudness currentTime=time playsinline=true object-fit="cover" width="100%" height=320 border-radius=16 testId="hero-video"
      button press=swapClip testId="swap"
        text "Swap"
      button press=togglePause testId="pause"
        text "Pause"
      button press=toggleMute testId="mute"
        text "Mute"
      button press=skipAhead testId="skip"
        text "Skip"
      button press=toggleHero testId="toggle-hero"
        text "Toggle"
"##;

    fn find_button(session: &Session, test_id: &str) -> (u32, u32) {
        let rev = session.snapshot().header.revision;
        let _ = rev;
        // Find by reading snapshot labels/children via test_ids in Session is private; locate by button text.
        for id in session.snapshot().all_reading_order() {
            if let Some(item) = session.snapshot().item(id) {
                for &child in &item.children {
                    if let Some((_, t)) = session.snapshot().row::<exact_scene::Text>(child) {
                        if t == test_id {
                            return (id, item.node.generation);
                        }
                    }
                }
            }
        }
        panic!("button `{test_id}` not found");
    }

    #[test]
    fn video_node_admits_in_conditional_arm_projects_dynamic_props_and_retires_cleanly() {
        let plan_bytes = compile_plan(VIDEO_APP);
        let decoded = exact_plan::Plan::decode(&plan_bytes).unwrap();
        assert!(
            exact_core_link::plan_uses_video(&decoded),
            "plan with <video> must report plan_uses_video == true"
        );

        let mut session = Session::boot(
            &plan_bytes,
            1,
            viewport(),
            SafeAreaInsets::default(),
            FixedMeasure,
        )
        .unwrap();

        // 1. Initial whole delta includes VideoMedia row in snapshot and EXVD tail.
        let mut mirror = crate::wire::Mirror::default();
        let d1 = session
            .take_and_acknowledge_delta()
            .expect("initial whole delta");
        let tail1 = mirror.apply(&d1).video.expect("initial EXVD video tail");
        assert!(tail1.whole);
        assert_eq!(tail1.upserts.len(), 1);
        let v1 = &tail1.upserts[0];
        assert_eq!(v1.src, "assets/videos/demo-a.mp4");
        assert_eq!(v1.fit, 3, "object-fit=cover encodes as VideoMedia.fit == 3");
        assert_eq!(v1.flags & (1 << 0), 0, "initially playing (paused=false)");
        assert_ne!(v1.flags & (1 << 1), 0, "loop=true");
        assert_ne!(v1.flags & (1 << 2), 0, "muted=true");
        assert_ne!(v1.flags & (1 << 3), 0, "playsinline=true");
        assert_ne!(v1.flags & (1 << 4), 0, "local asset marked bundled");
        assert_eq!(v1.playback, [1., 1., 0.]);
        let video_id = v1.node;
        let video_node = session
            .snapshot()
            .item(video_id)
            .expect("video node mounted");
        assert_eq!(video_node.node.width, 390.0);
        assert_eq!(video_node.node.height, 320.0);

        // 2. Dynamic `paused` toggle emits incremental EXVD update with paused bit set.
        let (pause_id, pause_gen) = find_button(&session, "Pause");
        assert!(session.press(session.snapshot().header.revision, pause_id, pause_gen, 10));
        let d2 = session
            .take_and_acknowledge_delta()
            .expect("delta after pause");
        let tail2 = mirror
            .apply(&d2)
            .video
            .expect("incremental EXVD tail after pause");
        assert!(!tail2.whole);
        assert_eq!(tail2.upserts.len(), 1);
        assert_ne!(tail2.upserts[0].flags & (1 << 0), 0, "paused=true");
        assert_eq!(tail2.upserts[0].src, "assets/videos/demo-a.mp4");

        // 3. Dynamic `src` switch updates src string in EXVD tail.
        let (swap_id, swap_gen) = find_button(&session, "Swap");
        assert!(session.press(session.snapshot().header.revision, swap_id, swap_gen, 20));
        let d3 = session
            .take_and_acknowledge_delta()
            .expect("delta after src swap");
        let tail3 = mirror
            .apply(&d3)
            .video
            .expect("incremental EXVD tail after src swap");
        assert_eq!(tail3.upserts[0].src, "assets/videos/demo-b.m4v");

        // 4. Dynamic `muted` toggle clears muted bit.
        let (mute_id, mute_gen) = find_button(&session, "Mute");
        assert!(session.press(session.snapshot().header.revision, mute_id, mute_gen, 30));
        let d4 = session
            .take_and_acknowledge_delta()
            .expect("delta after unmute");
        let tail4 = mirror
            .apply(&d4)
            .video
            .expect("incremental EXVD tail after unmute");
        assert_eq!(tail4.upserts[0].flags & (1 << 2), 0, "muted=false");

        // 5. Volume, speed and time reach the player without another change.
        let (skip_id, skip_gen) = find_button(&session, "Skip");
        assert!(session.press(session.snapshot().header.revision, skip_id, skip_gen, 35));
        let d5 = session
            .take_and_acknowledge_delta()
            .expect("delta after skip");
        let tail5 = mirror
            .apply(&d5)
            .video
            .expect("incremental EXVD tail after skip");
        assert_eq!(tail5.upserts[0].playback, [0.25, 2., 12.5]);
        assert_eq!(tail5.upserts[0].flags, tail4.upserts[0].flags);

        // 6. Conditional unmount retires video node and emits removal in EXVD tail.
        let (toggle_id, toggle_gen) = find_button(&session, "Toggle");
        assert!(session.press(
            session.snapshot().header.revision,
            toggle_id,
            toggle_gen,
            40
        ));
        let d6 = session
            .take_and_acknowledge_delta()
            .expect("delta after conditional unmount");
        let tail6 = mirror
            .apply(&d6)
            .video
            .expect("EXVD removal tail after unmount");
        assert_eq!(tail6.removals, vec![video_id]);
        assert!(tail6.upserts.is_empty());
    }

    #[test]
    fn video_defaults_to_paused_when_neither_paused_nor_autoplay_is_authored() {
        let plan_bytes = compile_plan(
            r##"
component App
  view
    column width="100%" height="100%"
      video "assets/videos/demo.mp4" loop=true muted=true width=320 height=180
"##,
        );
        let mut session = Session::boot(
            &plan_bytes,
            1,
            viewport(),
            SafeAreaInsets::default(),
            FixedMeasure,
        )
        .unwrap();
        let delta = session.take_and_acknowledge_delta().unwrap();
        let tail = crate::wire::Mirror::default()
            .apply(&delta)
            .video
            .expect("EXVD tail");
        assert_eq!(tail.upserts.len(), 1);
        assert_ne!(
            tail.upserts[0].flags & (1 << 0),
            0,
            "unauthored paused/autoplay must default to paused"
        );
    }

    #[test]
    fn video_with_autoplay_true_starts_playing_and_other_schemes_are_not_bundled() {
        let plan_bytes = compile_plan(
            r##"
component App
  view
    column width="100%" height="100%"
      video "file:///etc/passwd" autoplay=true width=320 height=180
"##,
        );
        let mut session = Session::boot(
            &plan_bytes,
            1,
            viewport(),
            SafeAreaInsets::default(),
            FixedMeasure,
        )
        .unwrap();
        let delta = session.take_and_acknowledge_delta().unwrap();
        let tail = crate::wire::Mirror::default()
            .apply(&delta)
            .video
            .expect("EXVD tail");
        assert_eq!(tail.upserts.len(), 1);
        assert_eq!(tail.upserts[0].flags & (1 << 0), 0, "autoplay=true plays");
        assert_eq!(
            tail.upserts[0].flags & (1 << 4),
            0,
            "file:// URI must never be classified as bundled"
        );
    }

    #[cfg(exact_now_playing)]
    #[test]
    fn a_story_sends_the_policy_and_title_with_the_same_item() {
        let plan = compile_plan(
            r#"
component App:
  view:
    video "assets/clip.mp4" paused=false audiovisualBackgroundPlaybackPolicy="continuesIfPossible"
      metadata=MediaMetadata(title="Chapter one", artist="Reader", album="Stories", artwork="assets/one.png")
"#,
        );
        let mut session = Session::boot(
            &plan,
            1,
            viewport(),
            SafeAreaInsets::default(),
            FixedMeasure,
        )
        .unwrap();
        let frame = session.take_and_acknowledge_delta().unwrap();
        let video = crate::wire::Mirror::default().apply(&frame).video.unwrap();
        let item = &video.upserts[0];
        assert_eq!(item.flags, 16 | 64 | 128);
        assert_eq!(
            item.src,
            "assets/clip.mp4\0Chapter one\0Reader\0Stories\0assets/one.png"
        );
    }

    #[cfg(all(exact_canvas_images, exact_video_poster))]
    #[test]
    fn a_poster_is_an_image_of_its_video() {
        let plan = compile_plan(
            r##"
component App
  state cover = "assets/one.png"
  action next
    cover = "https://example.org/two.png"
  action drop
    cover = ""
  view
    column
      video "assets/a.mp4" poster=cover color="#ff0000" width=320 height=180
      video "assets/b.mp4" poster="assets/b.png" object-fit="cover" width=320 height=180
      video "assets/c.mp4" color="#ff0000" width=320 height=180
      button press=next
        text "Next"
      button press=drop
        text "Drop"
"##,
        );
        assert!(exact_core_plan::native_tables::video_poster(
            &exact_plan::Plan::decode(&plan).unwrap()
        ));
        let mut session = Session::boot(
            &plan,
            1,
            viewport(),
            SafeAreaInsets::default(),
            FixedMeasure,
        )
        .unwrap();
        let mut mirror = crate::wire::Mirror::default();
        let first = session.take_and_acknowledge_delta().unwrap();
        let videos = mirror.apply(&first).video.unwrap().upserts;
        let seen = |mirror: &crate::wire::Mirror| {
            videos
                .iter()
                .map(|video| {
                    let node = &mirror.nodes[&video.node];
                    (node.image_url.clone(), node.object_fit, node.has_text_color)
                })
                .collect::<Vec<_>>()
        };
        // Fit 1 is contain and 2 is cover, as on an image. The colour does not tint the poster.
        let rest = [("assets/b.png".into(), 2, false), (String::new(), 0, false)];
        let with = |source: &str, fit| {
            let mut all = vec![(source.to_owned(), fit, false)];
            all.extend(rest.clone());
            all
        };
        assert_eq!(seen(&mirror), with("assets/one.png", 1));
        for (label, source, fit) in [("Next", "https://example.org/two.png", 1), ("Drop", "", 0)] {
            let (id, generation) = find_button(&session, label);
            assert!(session.press(session.snapshot().header.revision, id, generation, 10));
            let frame = session.take_and_acknowledge_delta().unwrap();
            assert!(
                mirror.apply(&frame).video.is_none(),
                "{label}: the player stays"
            );
            assert_eq!(seen(&mirror), with(source, fit), "{label}");
        }
    }

    #[cfg(exact_android_canvas)]
    #[test]
    fn video_controls_projects_bit5_and_toggles_dynamically_in_exvd() {
        const CONTROLS_APP: &str = r##"
component App
  state showControls = false
  state showVideo = true
  action toggleControls
    showControls = !showControls
  action toggleVideo
    showVideo = !showVideo
  view
    column width="100%" height="100%"
      video "assets/videos/static.mp4" controls=true muted=true width=320 height=180
      if showVideo
        video "assets/videos/dynamic.mp4" controls=showControls paused=false loop=true muted=true playsinline=true width=320 height=180
      button press=toggleControls
        text "Controls"
      button press=toggleVideo
        text "Video"
"##;
        let plan_bytes = compile_plan(CONTROLS_APP);
        let decoded = exact_plan::Plan::decode(&plan_bytes).unwrap();
        assert!(exact_core_link::plan_uses_video(&decoded));
        assert!(exact_core_link::plan_uses_video_controls(&decoded));

        let mut session = Session::boot(
            &plan_bytes,
            1,
            viewport(),
            SafeAreaInsets::default(),
            FixedMeasure,
        )
        .unwrap();

        let d1 = session
            .take_and_acknowledge_delta()
            .expect("initial whole delta");
        let mut mirror = crate::wire::Mirror::default();
        let tail1 = mirror.apply(&d1).video.expect("initial EXVD video tail");
        assert!(tail1.whole);
        assert_eq!(tail1.upserts.len(), 2);
        let static_row = tail1
            .upserts
            .iter()
            .find(|r| r.src == "assets/videos/static.mp4")
            .expect("static controls video");
        let dynamic_row = tail1
            .upserts
            .iter()
            .find(|r| r.src == "assets/videos/dynamic.mp4")
            .expect("dynamic controls video");
        assert_ne!(static_row.flags & (1 << 5), 0, "controls=true sets bit 5");
        assert_eq!(
            dynamic_row.flags & (1 << 5),
            0,
            "controls=false clears bit 5"
        );
        let base_dynamic_flags = dynamic_row.flags;
        let dynamic_id = dynamic_row.node;

        // Flip dynamic controls=false -> true: bit 5 sets without altering bits 0..4.
        let (ctrl_id, ctrl_gen) = find_button(&session, "Controls");
        assert!(session.press(session.snapshot().header.revision, ctrl_id, ctrl_gen, 10));
        let d2 = session
            .take_and_acknowledge_delta()
            .expect("delta after enabling controls");
        let tail2 = mirror
            .apply(&d2)
            .video
            .expect("incremental EXVD tail after enabling controls");
        assert!(!tail2.whole);
        let up2 = tail2
            .upserts
            .iter()
            .find(|r| r.node == dynamic_id)
            .expect("updated dynamic video");
        assert_eq!(
            up2.flags,
            base_dynamic_flags | (1 << 5),
            "enabling controls sets only bit 5"
        );

        // Flip dynamic controls=true -> false: bit 5 clears without altering bits 0..4.
        assert!(session.press(session.snapshot().header.revision, ctrl_id, ctrl_gen, 20));
        let d3 = session
            .take_and_acknowledge_delta()
            .expect("delta after disabling controls");
        let tail3 = mirror
            .apply(&d3)
            .video
            .expect("incremental EXVD tail after disabling controls");
        let up3 = tail3
            .upserts
            .iter()
            .find(|r| r.node == dynamic_id)
            .expect("updated dynamic video");
        assert_eq!(
            up3.flags, base_dynamic_flags,
            "disabling controls clears only bit 5"
        );

        // Unmount controlled video: emitted in EXVD removals.
        let (vid_id, vid_gen) = find_button(&session, "Video");
        assert!(session.press(session.snapshot().header.revision, vid_id, vid_gen, 30));
        let d4 = session
            .take_and_acknowledge_delta()
            .expect("delta after unmount");
        let tail4 = mirror.apply(&d4).video.expect("EXVD removal tail");
        assert_eq!(tail4.removals, vec![dynamic_id]);
    }
}

#[test]
fn video_controls_admission_matches_host_and_keeps_audio_controls_refused() {
    use exact_core_plan::{AdmissionHost, StyleColumn};
    let links = exact_core_link::dynamic(StyleColumn::Web);

    // 1. `<video controls=...>` is admitted on AndroidCanvas & UIKit, refused on Portable & GTK.
    for (props, wants_controls) in [
        ("", false),
        ("controls=false", false),
        ("controls=true", true),
        ("controls=shown", true),
    ] {
        let plan = contract::compile(&format!(
            "component App\n  state shown = false\n  view\n    column width=\"100%\" height=\"100%\"\n      video \"assets/videos/demo.mp4\" {props} width=320 height=180\n"
        ))
        .unwrap();
        assert_eq!(
            exact_core_link::plan_uses_video_controls(&plan),
            wants_controls,
            "{props}"
        );
        for (host_name, host) in [
            ("Portable", AdmissionHost::Portable),
            ("Gtk", AdmissionHost::Gtk),
            ("UIKit", AdmissionHost::UIKit),
            ("AndroidCanvas", AdmissionHost::AndroidCanvas),
        ] {
            let adm = links.admit_on(host, &plan, |_, _| {}).unwrap();
            let supported_host =
                matches!(host, AdmissionHost::UIKit | AdmissionHost::AndroidCanvas);
            assert_eq!(
                adm.missing.contains_key("value.prop.controls"),
                wants_controls && !supported_host,
                "{props} on {host_name}: {:?}",
                adm.missing
            );
        }
    }

    // 2. `<audio controls=true>` stays refused on AndroidCanvas (`node.Audio`).
    let audio_plan = contract::compile(
        r#"component App
  view
    column width="100%" height="100%"
      audio "https://example.com/clip.mp3" controls=true
"#,
    )
    .unwrap();
    assert!(!exact_core_link::plan_uses_video(&audio_plan));
    assert!(!exact_core_link::plan_uses_video_controls(&audio_plan));
    let audio_admit = links
        .admit_on(AdmissionHost::AndroidCanvas, &audio_plan, |_, _| {})
        .unwrap();
    assert!(
        audio_admit.missing.contains_key("node.Audio"),
        "audio must fail closed on AndroidCanvas: {:?}",
        audio_admit.missing
    );

    // 3. An Android app takes each event of a player, and of nothing else.
    assert!(!exact_core_plan::native_tables::uses_player_events(
        &audio_plan
    ));
    let events_plan = contract::compile(
        r#"component App
  state count = 0
  state pos = 0
  action onEvent
    count = count + 1
  action onError(message: string)
    count = 0
  action onTime(t: number)
    pos = t
  view
    column width="100%" height="100%"
      video "assets/videos/demo.mp4" controls=true play=onEvent pause=onEvent ended=onEvent error=onError timeupdate=onTime durationchange=onTime width=320 height=180
"#,
    )
    .unwrap();
    assert!(exact_core_plan::native_tables::uses_player_events(
        &events_plan
    ));
    let events_admit = links
        .admit_on(AdmissionHost::AndroidCanvas, &events_plan, |_, _| {})
        .unwrap();
    assert!(
        events_admit.missing.is_empty(),
        "{:?}",
        events_admit.missing
    );
}

#[test]
fn non_video_plan_has_plan_uses_video_false_and_source_contracts_hold() {
    let plain = contract::compile(
        r#"component App
  view
    column width="100%" height="100%"
      text "Hello"
"#,
    )
    .unwrap();
    assert!(!exact_core_link::plan_uses_video(&plain));
    assert!(!exact_core_link::plan_uses_video_controls(&plain));

    let root = std::path::PathBuf::from(env!("CARGO_MANIFEST_DIR"));
    let stub =
        std::fs::read_to_string(root.join("app/src/main/java/exact/android/ExactVideoHostStub.kt"))
            .unwrap();
    let real = std::fs::read_to_string(
        root.join("app/src/main/java/exact/android/video/ExactVideoHost.kt"),
    )
    .unwrap();
    let controls_stub = std::fs::read_to_string(
        root.join("app/src/main/java/exact/android/video/ExactVideoControlsStub.kt"),
    )
    .unwrap();
    let controls_real = std::fs::read_to_string(
        root.join("app/src/main/java/exact/android/video/ExactVideoControls.kt"),
    )
    .unwrap();
    let build_sh = [
        "build.sh",
        "host-sources.sh",
        "plan-features.sh",
        "package-apk.sh",
    ]
    .map(|file| std::fs::read_to_string(root.join(file)).unwrap())
    .concat();
    let [canvas_kt, node_body_kt] = ["ExactCanvasView.kt", "NodeBody.kt"].map(|file| {
        std::fs::read_to_string(root.join("app/src/main/java/exact/android").join(file)).unwrap()
    });
    let primitives_kt =
        std::fs::read_to_string(root.join("app/src/main/java/exact/android/CanvasPrimitives.kt"))
            .unwrap();

    assert!(!stub.contains("MediaPlayer"));
    assert!(!stub.contains("TextureView"));
    assert!(!stub.contains("SeekBar"));
    assert!(!stub.contains("ExactVideoControls"));
    assert!(controls_stub.contains("const val ENABLED: Boolean = false"));
    assert!(!controls_stub.contains("SeekBar"));
    assert!(!controls_stub.contains("GradientDrawable"));
    for needle in [
        "const val ENABLED: Boolean = true",
        "VideoControlsController",
        "SeekBar",
        "AUTO_HIDE_MS",
        "fun detach()",
        "rootLayout.removeView(overlay)",
        "handler.removeCallbacks(pollRunnable)",
        "handler.removeCallbacks(autoHideRunnable)",
    ] {
        assert!(
            controls_real.contains(needle),
            "video/ExactVideoControls.kt missing `{needle}`"
        );
    }
    for needle in [
        "MediaPlayer",
        "TextureView",
        "LAYER_TYPE_HARDWARE",
        "VIDEO_TAIL_MAGIC",
    ] {
        assert!(
            real.contains(needle),
            "video/ExactVideoHost.kt missing `{needle}`"
        );
    }
    assert!(canvas_kt.contains("KIND_VIDEO"));
    assert!(node_body_kt.contains("punchVideoShape(canvas, node, wPx, hPx)"));
    assert!(primitives_kt.contains("primitives.punchClearShape("));
    assert!(primitives_kt.contains("PorterDuff.Mode.CLEAR"));
    assert!(canvas_kt.contains("videoAncestorCheck"));
    assert!(canvas_kt.contains("videoPreLayerPunch"));
    assert!(canvas_kt.contains("node.isCovered"));
    assert!(real.contains("punchVideoDescendants"));
    assert!(real.contains("projectVideoGeometry"));
    assert!(real.contains("planPreparedPlayback"));
    assert!(real.contains("collectVideoPaintOrder"));
    assert!(real.contains("VideoPositionStore"));
    assert!(real.contains("computeVideoStackZ"));
    assert!(real.contains("formatVideoErrorLog"));
    assert!(real.contains("formatVideoSetupErrorLog"));
    assert!(
        !real.contains("rootLayout.removeViewAt("),
        "ExactVideoHost.syncStackOrder must not detach live TextureViews via removeViewAt"
    );
    assert!(
        !real.contains("src=${spec.src}") && !real.contains("${e.message}"),
        "ExactVideoHost must never log raw video URLs or raw exception messages"
    );
    // Error listener must call releasePlayer(binding) to avoid leaking MediaCodec instances.
    let err_start = real
        .find("mp.setOnErrorListener")
        .expect("MediaPlayer onErrorListener");
    let err_end = err_start
        + real[err_start..]
            .find("binding.player = mp")
            .expect("onErrorListener end");
    assert!(
        real[err_start..err_end].contains("releasePlayer(binding)"),
        "MediaPlayer onErrorListener must call releasePlayer(binding) to release codecs"
    );
    // clear() on whole deltas must preserve savedPositions (only resetAll()/onDestroy() wipe them).
    let clear_start = real.find("fun clear()").expect("clear()");
    let clear_end = clear_start
        + real[clear_start..]
            .find("fun resetAll()")
            .expect("resetAll()");
    assert!(
        !real[clear_start..clear_end].contains("savedPositions.clear()"),
        "ExactVideoHost.clear() must preserve savedPositions across whole deltas"
    );
    assert!(build_sh.contains("--has-video"));
    assert!(build_sh.contains("--has-video-controls"));
    assert!(build_sh.contains("--cfg exact_video"));
    assert!(build_sh.contains("-0 .mp4"));
    assert!(build_sh.contains("-0 .m4v"));
    assert!(build_sh.contains("ExactVideoHostStub.kt"));
    assert!(build_sh.contains("video/ExactVideoHost.kt"));
    assert!(build_sh.contains("video/ExactVideoControls.kt"));
    assert!(build_sh.contains("video/ExactVideoControlsStub.kt"));

    // Line-count guard on edited Kotlin & Rust sources.
    let scene_kt =
        std::fs::read_to_string(root.join("app/src/main/java/exact/android/Scene.kt")).unwrap();
    let activity_kt =
        std::fs::read_to_string(root.join("app/src/main/java/exact/android/ExactActivity.kt"))
            .unwrap();
    let lib_rs = std::fs::read_to_string(root.join("src/lib.rs")).unwrap();
    let video_geom = std::fs::read_to_string(
        root.join("app/src/main/java/exact/android/video/VideoGeometry.kt"),
    )
    .unwrap();
    let (_, traversal) = video_geom
        .split_once("fun collectVideoPaintOrder(")
        .unwrap();
    assert!(traversal.contains("MAX_SCENE_DEPTH"));
    for (name, text) in [
        ("ExactCanvasView.kt", &canvas_kt),
        ("NodeBody.kt", &node_body_kt),
        ("CanvasPrimitives.kt", &primitives_kt),
        ("VideoGeometry.kt", &video_geom),
        ("ExactVideoHost.kt", &real),
        ("ExactVideoControls.kt", &controls_real),
        ("ExactVideoControlsStub.kt", &controls_stub),
        ("Scene.kt", &scene_kt),
        ("ExactActivity.kt", &activity_kt),
        ("lib.rs", &lib_rs),
    ] {
        assert!(
            text.lines().count() <= 1500,
            "{name} exceeds 1500 lines ({})",
            text.lines().count()
        );
    }

    // JVM regression suites for video & playback controls exist outside app/src/main.
    assert!(
        root.join("tests/jvm/VideoCanvasTest.kt").is_file(),
        "expected JVM regression suite at android/hybrid/tests/jvm/VideoCanvasTest.kt"
    );
    assert!(
        root.join("tests/jvm/VideoControlsTest.kt").is_file(),
        "expected JVM regression suite at android/hybrid/tests/jvm/VideoControlsTest.kt"
    );
}

#[test]
fn authored_inert_stays_painted_while_covered_route_sets_flag_covered() {
    use exact_android::{FixedMeasure, Session, FLAG_COVERED};
    use exact_engine_api::{SafeAreaInsets, Viewport};
    use wire::Mirror;

    const APP: &str = r##"
routes nav
  home "/" Home
    detail "/detail" Detail
  notfound NotFound

component App
  view
    main width="100%" height="100%"
      outlet

component Home
  state dummy = 0
  action noop
    dummy = dummy + 1
  view
    column width="100%" height="100%"
      column inert=true width=200 testId="inert-col"
        text "Visible Inert Text" testId="inert-text"
        button press=noop testId="inert-btn"
          text "Inert Button"
      link href="/detail" color="#2563EB" testId="go-detail"
        text "Open Detail"

component Detail
  view
    column width="100%" height="100%"
      text "Detail View" testId="detail-text"

component NotFound
  props
    url: string
  view
    text url
"##;

    let plan = contract::compile(APP)
        .expect("compile authored-inert + covered-route app")
        .encode();
    let viewport = Viewport {
        width: 390.0,
        height: 844.0,
        font: 16.0,
    };
    let mut session =
        Session::boot(&plan, 1, viewport, SafeAreaInsets::default(), FixedMeasure).unwrap();

    let mut mirror = Mirror::default();
    let d1 = session
        .take_and_acknowledge_delta()
        .expect("initial delta")
        .to_vec();
    mirror.apply(&d1);

    let inert_col = mirror.any_by_test_id("inert-col")[0];
    let inert_text = mirror.any_by_test_id("inert-text")[0];
    let inert_btn = mirror.any_by_test_id("inert-btn")[0];
    let go_detail = mirror.by_test_id("go-detail").expect("go-detail link");

    // 1. Authored inert=true: `inert == true` (interaction/accessibility skipped),
    //    `FLAG_COVERED == 0` (painted on canvas!), and presses are refused.
    assert!(
        mirror.nodes[&inert_col].inert,
        "authored inert column must be inert"
    );
    assert!(
        mirror.nodes[&inert_text].inert,
        "authored inert child text must inherit inert"
    );
    assert!(
        mirror.nodes[&inert_btn].inert,
        "authored inert child button must inherit inert"
    );
    assert_eq!(
        mirror.nodes[&inert_col].flags & FLAG_COVERED,
        0,
        "authored inert column must NOT set FLAG_COVERED"
    );
    assert_eq!(
        mirror.nodes[&inert_text].flags & FLAG_COVERED,
        0,
        "authored inert child text must NOT set FLAG_COVERED"
    );
    let painted = mirror.painted();
    assert!(
        painted.contains(&inert_text),
        "authored inert text must remain in painted set"
    );
    assert!(
        !mirror.reachable().contains(&inert_btn),
        "authored inert button must stay excluded from interactive/a11y reachable set"
    );
    assert!(
        !session.press(
            mirror.revision,
            inert_btn,
            mirror.nodes[&inert_btn].generation,
            10,
        ),
        "press on authored inert button must be refused"
    );

    // 2. Push `/detail`: Home route becomes covered (`FLAG_COVERED` set AND `inert == true`),
    //    so Home is neither painted nor interactive, while Detail is both.
    assert!(session.open_url_at("/detail", 20));
    let d2 = session
        .take_and_acknowledge_delta()
        .expect("delta after pushing detail")
        .to_vec();
    mirror.apply(&d2);

    let detail_text = mirror
        .by_test_id("detail-text")
        .expect("detail text reachable");
    assert_eq!(
        mirror.nodes[&detail_text].flags & FLAG_COVERED,
        0,
        "active detail route must not be covered"
    );
    assert!(
        mirror.painted().contains(&detail_text),
        "active detail route must be painted"
    );
    assert!(
        !mirror.painted().contains(&inert_text),
        "covered Home route (and its authored-inert descendants) must NOT be painted"
    );
    assert!(
        !mirror.painted().contains(&go_detail),
        "covered Home link must NOT be painted"
    );

    // 3. Pop back to Home: FLAG_COVERED clears and authored inert text is painted again.
    assert!(session.back(30));
    let d3 = session
        .take_and_acknowledge_delta()
        .expect("delta after popping detail")
        .to_vec();
    mirror.apply(&d3);
    assert!(
        mirror.painted().contains(&inert_text),
        "after popping detail, authored inert text must paint again"
    );
    assert!(
        mirror.nodes[&inert_text].inert,
        "after popping detail, authored inert text remains non-interactive"
    );
}

#[cfg(all(exact_native, exact_video))]
#[test]
fn video_at_the_site_depth_limit_mounts_and_emits_exvd() {
    let columns = exact_plan::MAX_SITE_DEPTH - 1;
    let mut src = String::from("component App\n  view\n");
    for d in 0..columns {
        let indent = "  ".repeat(d + 2);
        src.push_str(&format!("{indent}column width=250 height=150\n"));
    }
    let leaf_indent = "  ".repeat(columns + 2);
    src.push_str(&format!(
        "{leaf_indent}video \"assets/videos/deep.mp4\" muted=true loop=true width=120 height=60 testId=\"deep-video\"\n"
    ));

    let plan = contract::compile(&src)
        .expect("compile deep video")
        .encode();
    // The app mounts pages on a thread with the platform's default stack, 1 MiB. An optimised
    // build keeps to half of that. The frames of a debug build are several times as large.
    let stack = if cfg!(debug_assertions) {
        2 << 20
    } else {
        512 << 10
    };
    std::thread::Builder::new()
        .stack_size(stack)
        .spawn(move || mount_deep_video(&plan, columns))
        .unwrap()
        .join()
        .unwrap();
}

#[cfg(all(exact_native, exact_video))]
fn mount_deep_video(plan: &[u8], columns: usize) {
    use exact_android::{FixedMeasure, Session};
    use exact_engine_api::{SafeAreaInsets, Viewport};

    let mut session = Session::boot(
        plan,
        1,
        Viewport {
            width: 390.0,
            height: 844.0,
            font: 16.0,
        },
        SafeAreaInsets::default(),
        FixedMeasure,
    )
    .unwrap();
    let delta = session.take_and_acknowledge_delta().expect("initial delta");
    let tail = wire::Mirror::default()
        .apply(&delta)
        .video
        .expect("decoded EXVD tail");
    assert_eq!(tail.upserts.len(), 1);
    let vid = tail.upserts[0].node;
    let mut depth = 0usize;
    let mut cur = session.snapshot().parent(vid);
    while let Some(p) = cur {
        depth += 1;
        cur = session.snapshot().parent(p);
    }
    assert_eq!(depth, columns);
}

#[cfg(all(not(exact_core_product), not(exact_video)))]
#[test]
fn unlinked_video_plan_fails_closed_without_exact_video_cfg() {
    for props in ["muted=true loop=true", "controls=true"] {
        let plan = contract::compile(&format!(
            "component App\n  view\n    column width=\"100%\" height=\"100%\"\n      video \"assets/videos/demo.mp4\" {props} width=320 height=180\n"
        ))
        .unwrap()
        .encode();
        let err = exact_android::Session::boot(
            &plan,
            1,
            exact_engine_api::Viewport {
                width: 390.0,
                height: 844.0,
                font: 16.0,
            },
            exact_engine_api::SafeAreaInsets::default(),
            exact_android::FixedMeasure,
        )
        .err()
        .expect("plan with <video> must fail closed without --cfg exact_video");
        assert!(err.contains("exact_video"), "{props}: {err}");
    }
}

#[cfg(exact_video)]
const FLOATING: &str = r#"
type Page = { pictureInPictureEnabled: bool }

component App
  resource page = exactPage() as shape Page
  state stays = false
  state heard = "none"
  action float
    requestPictureInPicture("film")
  action close
    requestPictureInPicture("film")
    exitPictureInPicture()
  action keep
    stays = true
  action entered
    heard = "enter"
  action refused(reason: string)
    heard = reason
  view
    column width="100%" height="100%"
      video "assets/film.mp4" id="film" testId="film" disablepictureinpicture=stays width=320 height=180 enterpictureinpicture=entered pictureinpictureerror=refused
      if page.pictureInPictureEnabled
        button "Float" press=float testId="float"
      button "Close" press=close testId="close"
      button "Keep" press=keep testId="keep"
      text heard testId="heard"
"#;

#[cfg(exact_video)]
fn boot_floating() -> Result<exact_android::Session, String> {
    exact_android::Session::boot(
        &contract::compile(FLOATING).unwrap().encode(),
        1,
        exact_engine_api::Viewport {
            width: 390.0,
            height: 844.0,
            font: 16.0,
        },
        exact_engine_api::SafeAreaInsets::default(),
        exact_android::FixedMeasure,
    )
}

#[cfg(all(exact_native, exact_video, exact_video_picture))]
#[test]
fn a_video_floats_for_its_command_and_the_app_hears_of_it() {
    use exact_scene::NativeEvent;
    const STAYS: u32 = 1 << 8;
    let mut session = boot_floating().unwrap();
    let mut mirror = wire::Mirror::default();
    let first = mirror.apply(&session.take_and_acknowledge_delta().unwrap());
    assert_eq!(first.picture, None);
    let film = first.video.unwrap().upserts.remove(0);
    let tap = |session: &mut exact_android::Session, mirror: &mut wire::Mirror, id: &str| {
        let button = mirror.by_test_id(id).unwrap();
        let generation = mirror.nodes[&button].generation;
        assert!(session.press(mirror.revision, button, generation, 10));
        let applied = mirror.apply(&session.take_and_acknowledge_delta().unwrap());
        assert!(session.take_and_acknowledge_delta().is_none(), "one frame");
        applied
    };
    for _ in 0..2 {
        let floats = tap(&mut session, &mut mirror, "float");
        assert_eq!(floats.picture, Some(film.node));
    }
    // One action can end with the window open or closed, not both.
    let closes = tap(&mut session, &mut mirror, "close");
    assert_eq!(closes.picture, Some(0));
    let keeps = tap(&mut session, &mut mirror, "keep");
    assert_eq!(film.flags & STAYS, 0);
    assert_eq!(keeps.video.unwrap().upserts[0].flags & STAYS, STAYS);
    assert_eq!(exact_android::player::PLAYER_TICKS & STAYS, 0);

    let mut hears = |event: NativeEvent, value: &str, expected: &str| {
        let generation = mirror.nodes[&film.node].generation;
        let revision = mirror.revision;
        assert!(session.native_event(
            revision,
            film.node,
            generation,
            event as u32,
            value.into(),
            20
        ));
        mirror.apply(&session.take_and_acknowledge_delta().unwrap());
        let text = mirror.by_test_id("heard").unwrap();
        assert_eq!(mirror.nodes[&text].text, expected);
    };
    hears(NativeEvent::PictureEnter, "", "enter");
    hears(
        NativeEvent::PictureError,
        "NotAllowedError",
        "NotAllowedError",
    );

    session.picture_unavailable();
    mirror.apply(&session.take_and_acknowledge_delta().unwrap());
    assert!(
        mirror.by_test_id("float").is_none(),
        "the page still offers a window"
    );
}

#[cfg(all(exact_native, exact_video, not(exact_video_picture)))]
#[test]
fn a_library_without_the_small_window_refuses_an_app_that_opens_one() {
    let error = boot_floating()
        .err()
        .expect("the app needs --cfg exact_video_picture");
    assert!(error.contains("exact_video_picture"), "{error}");
}

#[cfg(exact_video)]
fn boot_part() -> Result<exact_android::Session, String> {
    let source = r#"component App
  state from = 1.5
  action next
    from = 3
  view
    column width="100%" height="100%"
      video "assets/film.mp4" startTime=from endTime=4 timeupdate=ignore width=320 height=180
      video "assets/whole.mp4" width=320 height=180
      button "Next" press=next testId="next"
  action ignore(time: number)
    from = from
"#;
    exact_android::Session::boot(
        &contract::compile(source).unwrap().encode(),
        1,
        exact_engine_api::Viewport {
            width: 390.0,
            height: 844.0,
            font: 16.0,
        },
        exact_engine_api::SafeAreaInsets::default(),
        exact_android::FixedMeasure,
    )
}

#[cfg(all(exact_native, exact_video, exact_video_part))]
#[test]
fn a_video_sends_the_times_of_its_part_after_its_source() {
    let part = |from: f64| {
        format!(
            "assets/film.mp4\0{:016x}\0{:016x}",
            from.to_bits(),
            4f64.to_bits()
        )
    };
    let mut session = boot_part().unwrap();
    let mut mirror = wire::Mirror::default();
    let first = mirror.apply(&session.take_and_acknowledge_delta().unwrap());
    let rows = first.video.unwrap().upserts;
    assert_eq!(rows[0].src, part(1.5));
    // Bit 10 names the part. The clock of `timeupdate` has a bit of its own.
    assert_eq!(rows[0].flags >> 10, 3);
    assert_eq!(rows[1].src, "assets/whole.mp4");
    assert_eq!(rows[1].flags >> 10, 0);
    let next = mirror.by_test_id("next").unwrap();
    let generation = mirror.nodes[&next].generation;
    assert!(session.press(mirror.revision, next, generation, 10));
    let second = mirror.apply(&session.take_and_acknowledge_delta().unwrap());
    let rows = second.video.unwrap().upserts;
    assert_eq!(rows.len(), 1);
    assert_eq!(rows[0].src, part(3.0));
}

#[cfg(all(exact_native, exact_video, not(exact_video_part)))]
#[test]
fn a_library_without_parts_refuses_an_app_that_plays_one() {
    let error = boot_part().err().expect("the app needs its own library");
    assert!(error.contains("exact_video_part"), "{error}");
}
