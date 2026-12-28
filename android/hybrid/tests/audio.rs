//! What Android receives for the scene's `audio` elements (`EXAU`).

mod wire;

use exact_android::{FixedMeasure, Session};
use exact_engine_api::{SafeAreaInsets, Viewport};

fn boot(source: &str) -> Result<Session, String> {
    let viewport = Viewport {
        width: 390.0,
        height: 844.0,
        font: 16.0,
    };
    let plan = contract::compile(source).unwrap().encode();
    let insets = SafeAreaInsets::default();
    Session::boot(&plan, 1, viewport, insets, FixedMeasure).map_err(|error| error.to_string())
}

#[cfg(not(exact_audio))]
#[test]
fn a_library_without_the_player_refuses_audio() {
    let error = boot("component App\n  view\n    audio \"assets/song.mp3\"\n").err();
    let error = error.expect("a build without the player starts no app that needs it");
    assert!(error.contains("node.Audio"), "{error}");
}

#[cfg(all(exact_native, exact_audio))]
#[test]
fn the_player_takes_each_handler_and_a_time_with_its_reader() {
    let app = |rest: &str| {
        boot(&format!(
            "component App\n  state at = 0\n  action moved(t: number)\n    at = t\n  action failed(message: string)\n    at = 1\n  view\n    audio \"assets/song.mp3\" {rest}\n"
        ))
        .map(|_| ())
    };
    for rest in [
        "playbackRate=1.5",
        "preload=\"none\"",
        "timeupdate=moved",
        "error=failed",
    ] {
        assert_eq!(app(rest), Ok(()), "{rest}");
    }
    #[cfg(exact_media_seek)]
    assert_eq!(app("currentTime=at"), Ok(()));
    #[cfg(not(exact_media_seek))]
    {
        let error = app("currentTime=at").unwrap_err();
        assert!(error.contains("exact_media_seek"), "{error}");
    }
}

#[cfg(all(exact_native, exact_audio))]
#[test]
fn what_the_player_does_runs_the_handlers_of_its_source() {
    use exact_android::player::PLAYER_TICKS;
    use exact_scene::NativeEvent::{
        self, DurationChange, Ended, MediaError, Pause, Play, Playing, TimeUpdate,
    };

    let mut session = boot(
        r#"component App
  state said = ""
  state song = "assets/one.mp3"
  action plays
    said = "plays"
  action runs(at: number)
    said = `from ${at}`
  action stops
    said = "stops"
  action ends
    said = "ends"
  action fails(message: string)
    said = message
  action moves(at: number)
    said = `at ${at}`
  action loads(length: number)
    said = `of ${length}`
  action next
    song = "assets/two.mp3"
  view
    column width="100%" height="100%"
      audio song play=plays playing=runs pause=stops ended=ends error=fails timeupdate=moves durationchange=loads
      audio "assets/ping.mp3" playing=plays
      text said testId="said"
      button press=next testId="next"
        text "Next"
"#,
    )
    .unwrap();
    let mut scene = wire::Mirror::default();
    let list = scene
        .apply(&session.take_and_acknowledge_delta().unwrap())
        .audio
        .unwrap();
    let [song, ping] = &list[..] else {
        panic!("{list:?}")
    };
    assert_eq!(song.flags & PLAYER_TICKS, PLAYER_TICKS);
    assert_eq!(ping.flags & PLAYER_TICKS, 0, "no handler takes its times");

    let report = |session: &mut Session, revision, event: NativeEvent, seconds: f64, from: &str| {
        let target = exact_scene::Target::new(revision, song.node, song.generation);
        session.player_report(target, event as u32, seconds, from.into(), 10)
    };
    let one = "assets/one.mp3";
    for (event, seconds, expected) in [
        (DurationChange, 60.5, "of 60.5"),
        (Play, 0.0, "plays"),
        (Playing, 0.5, "from 0.5"),
        (TimeUpdate, 1.25, "at 1.25"),
        (Pause, 0.0, "stops"),
        (Ended, 0.0, "ends"),
        (MediaError, 0.0, "error"),
    ] {
        assert!(report(&mut session, scene.revision, event, seconds, one));
        scene.apply(&session.take_and_acknowledge_delta().unwrap());
        let said = scene.by_test_id("said").unwrap();
        assert_eq!(scene.nodes[&said].text, expected);
    }

    // An action can leave the position out.
    let target = exact_scene::Target::new(scene.revision, ping.node, ping.generation);
    assert!(session.player_report(target, Playing as u32, 0.5, "assets/ping.mp3".into(), 10));
    scene.apply(&session.take_and_acknowledge_delta().unwrap());
    let said = scene.by_test_id("said").unwrap();
    assert_eq!(scene.nodes[&said].text, "plays");

    // The player of the last source can still tell of it.
    let next = scene.by_test_id("next").unwrap();
    let generation = scene.nodes[&next].generation;
    assert!(session.press(scene.revision, next, generation, 20));
    scene.apply(&session.take_and_acknowledge_delta().unwrap());
    for (source, runs) in [(one, false), ("assets/two.mp3", true)] {
        assert_eq!(
            report(&mut session, scene.revision, Ended, 0.0, source),
            runs,
            "{source}"
        );
    }

    let kotlin = include_str!("../app/src/main/java/exact/android/media/PlayerReports.kt");
    for (name, event) in [
        ("PLAY", Play),
        ("PLAYING", Playing),
        ("PAUSE", Pause),
        ("ENDED", Ended),
        ("ERROR", MediaError),
        ("TIME", TimeUpdate),
        ("DURATION", DurationChange),
    ] {
        let line = format!("const val {name} = {}\n", event as u32);
        assert!(kotlin.contains(&line), "{line}");
    }
    let ticks = PLAYER_TICKS.trailing_zeros();
    assert!(kotlin.contains(&format!("const val TICKS = 1 shl {ticks}\n")));
}

#[cfg(all(exact_native, exact_audio))]
#[test]
fn the_list_follows_each_sound_and_its_page() {
    use exact_android::audio::AUDIO_COVERED;
    use wire::{Audio, Mirror};

    const PAUSED: u32 = 1;
    const LOOP: u32 = 1 << 1;
    const MUTED: u32 = 1 << 2;
    const BUNDLED: u32 = 1 << 4;
    const APP: &str = r##"
routes nav
  home "/" Home
    detail "/detail" Detail
    sheet "/sheet" modal Sheet
    full "/full" fullscreen Sheet
  notfound NotFound

component App
  view
    main width="100%" height="100%"
      outlet

component Home
  state stopped = true
  state quiet = 1
  state shown = true
  action play
    stopped = false
    quiet = 0.5
  action remove
    shown = false
  view
    column width="100%" height="100%"
      video "assets/clip.mp4" width=320 height=180
      if shown
        audio "assets/song.mp3" paused=stopped volume=quiet
      audio "https://example.com/wind.ogg" autoplay=true loop=true muted=true playbackRate=1.5
      button press=play testId="play"
        text "Play"
      button press=remove testId="remove"
        text "Remove"

component Detail
  view
    text "Detail"

component Sheet
  view
    text "Sheet"

component NotFound
  props
    url: string
  view
    text url
"##;
    let clip = "      video \"assets/clip.mp4\" width=320 height=180\n";
    assert!(APP.contains(clip));
    let app = if cfg!(exact_video) {
        APP.to_owned()
    } else {
        APP.replace(clip, "")
    };
    let mut session = boot(&app).unwrap();
    let mut mirror = Mirror::default();
    let mut next = |session: &mut Session| {
        let delta = session.take_and_acknowledge_delta().unwrap().to_vec();
        let applied = mirror.apply(&delta);
        #[cfg(exact_video)]
        if let Some(tail) = &applied.video {
            assert!(tail.upserts.iter().all(|row| row.src == "assets/clip.mp4"));
        }
        let button = |id: &str| {
            let node = mirror.by_test_id(id)?;
            Some((mirror.revision, node, mirror.nodes[&node].generation))
        };
        (applied.audio, button("play"), button("remove"))
    };

    let (first, play, _) = next(&mut session);
    let first = first.expect("a whole frame carries the list");
    let [song, wind] = &first[..] else {
        panic!("{first:?}")
    };
    assert_eq!(
        (song.flags, song.volume, song.rate),
        (PAUSED | BUNDLED, 1.0, 1.0)
    );
    assert_eq!(song.src, "assets/song.mp3");
    assert_eq!(
        (wind.flags, wind.volume, wind.rate),
        (LOOP | MUTED, 1.0, 1.5)
    );
    assert_eq!(wind.src, "https://example.com/wind.ogg");

    let (revision, node, generation) = play.unwrap();
    assert!(session.press(revision, node, generation, 10));
    let playing = Audio {
        flags: BUNDLED,
        volume: 0.5,
        ..song.clone()
    };
    assert_eq!(
        next(&mut session).0,
        Some(vec![playing.clone(), wind.clone()])
    );

    // A sheet leaves the page under it on screen.
    assert!(session.open_url_at("/sheet", 20));
    assert_eq!(next(&mut session).0, None, "nothing changed for the sounds");
    assert!(session.back(30));
    assert_eq!(next(&mut session).0, None, "nothing changed for the sounds");

    let covered = |row: &Audio| Audio {
        flags: row.flags | AUDIO_COVERED,
        ..row.clone()
    };
    let hidden = vec![covered(&playing), covered(wind)];
    let shown = vec![playing, wind.clone()];
    let mut remove = None;
    for page in ["/full", "/detail"] {
        assert!(session.open_url_at(page, 40));
        let list = next(&mut session).0;
        assert_eq!(list.as_ref(), Some(&hidden), "{page} hides both");
        assert!(session.back(50));
        let (list, _, button) = next(&mut session);
        assert_eq!(list.as_ref(), Some(&shown), "back from {page}");
        remove = button;
    }

    let (revision, node, generation) = remove.unwrap();
    assert!(session.press(revision, node, generation, 60));
    assert_eq!(next(&mut session).0, Some(vec![wind.clone()]));

    // A whole frame repeats the list although no sound changed.
    assert!(session.set_dark(true));
    assert_eq!(next(&mut session).0, Some(vec![wind.clone()]));
}

/// The system controls show the title, and the player opens only the source before it.
#[cfg(all(exact_native, exact_audio, exact_now_playing))]
#[test]
fn a_sound_sends_its_title_after_its_source() {
    let mut session = boot(
        r#"component App
  view
    audio "assets/song.mp3" autoplay=true
      metadata=MediaMetadata(title="Chapter one", artist="Reader", album="Stories", artwork="")
"#,
    )
    .unwrap();
    let frame = session.take_and_acknowledge_delta().unwrap();
    let list = wire::Mirror::default().apply(&frame).audio.unwrap();
    assert_eq!(
        list[0].src,
        "assets/song.mp3\0Chapter one\0Reader\0Stories\0"
    );
    assert_eq!(list[0].flags & exact_android::audio::AUDIO_COVERED, 0);
}

/// A frame that only moves nodes has a short form without the list.
#[cfg(all(exact_native, exact_audio))]
#[test]
fn a_move_never_hides_a_change_of_the_sound() {
    let mut session = boot(
        r#"component App
  state step = 0
  action go
    step = step + 1
  view
    column width="100%" height="100%"
      audio "assets/song.mp3" volume=(step / 10)
      view position="absolute" left=(step * 10) top=200 width=20 height=20
      button press=go testId="go"
        text "Go"
"#,
    )
    .unwrap();
    let mut mirror = wire::Mirror::default();
    mirror.apply(&session.take_and_acknowledge_delta().unwrap());
    let button = mirror.by_test_id("go").unwrap();
    let generation = mirror.nodes[&button].generation;
    for step in 1..=3 {
        assert!(session.press(mirror.revision, button, generation, step * 10));
        let list = mirror
            .apply(&session.take_and_acknowledge_delta().unwrap())
            .audio;
        let volume = list.expect("the list follows its sound")[0].volume;
        assert_eq!(volume, step as f32 / 10.0);
    }
}

#[cfg(all(exact_native, exact_audio))]
#[test]
fn a_sound_in_another_tab_is_covered() {
    use exact_android::audio::AUDIO_COVERED;

    let mut session = boot(
        r#"routes nav
  tab home "/"
  tab other "/other"
  tab compose "/compose" modal

component App
  view
    main width="100%" height="100%"
      for t in nav.tabs key=t.name
        column position="absolute" inset=0
          for e in t.stack key=e.id
            column navigationKey=`${e.id}` position="absolute" inset=0
              if e.name == "home"
                audio "assets/song.mp3" autoplay=true
              else
                text e.name
"#,
    )
    .unwrap();
    let mut mirror = wire::Mirror::default();
    let mut covered = |session: &mut Session| {
        let delta = session.take_and_acknowledge_delta().unwrap();
        let list = mirror
            .apply(&delta)
            .audio
            .expect("the tab changes the list");
        list[0].flags & AUDIO_COVERED != 0
    };
    assert!(!covered(&mut session), "the first tab");
    for (time, tab, hidden) in [
        (10, "/other", true),
        (20, "/", false),
        (30, "/compose", true),
        (40, "/", false),
    ] {
        assert!(session.open_url_at(tab, time));
        assert_eq!(covered(&mut session), hidden, "{tab}");
    }
}

#[cfg(all(exact_native, exact_audio))]
#[test]
fn an_inspector_leaves_the_sound_under_it_playing() {
    let mut session = boot(
        r#"routes nav
  home "/"
    detail "/detail"
      info "/detail/info"

component App
  action follow(url: string)
    nav = push(nav, url)
  view
    main navigationKey=`${top(nav).id}` navigationBack="back" navigate=follow width="100%" height="100%"
      for e in stack(nav) key=e.id
        if e.name == "home"
          column navigationKey=`${e.id}` navigationSplit="split" position="absolute" inset=0
            text "Library"
        if e.name == "detail"
          column navigationKey=`${e.id}` position="absolute" inset=0
            audio "assets/song.mp3" autoplay=true
        if e.name == "info"
          column navigationKey=`${e.id}` navigationPresentation="modal" navigationInspector=true position="absolute" inset=0
            text "Information"
"#,
    )
    .unwrap();
    let mut mirror = wire::Mirror::default();
    let mut list = |session: &mut Session| {
        let delta = session.take_and_acknowledge_delta().unwrap();
        mirror.apply(&delta).audio
    };
    list(&mut session);
    let wide = Viewport {
        width: 1024.0,
        height: 810.0,
        font: 16.0,
    };
    assert!(session.resize(wide, SafeAreaInsets::default(), 10));
    assert!(session.open_url_at("/detail", 20));
    assert_eq!(list(&mut session).expect("the sound mounts").len(), 1);
    assert!(session.open_url_at("/detail/info", 30));
    assert_eq!(list(&mut session), None, "nothing changed for the sound");
    let entries = session.snapshot().entries();
    let inspector = exact_scene::Presentation::Inspector as u32;
    assert!(
        entries.iter().any(|(e, _)| e.presentation == inspector),
        "{entries:?}"
    );
}

#[cfg(all(exact_native, exact_audio, exact_dialogs))]
#[test]
fn a_sound_in_a_dialog_plays_while_the_dialog_is_open() {
    use exact_android::audio::AUDIO_COVERED;

    let mut session = boot(
        r#"component App
  view
    column
      button commandfor="player" command="show-modal" testId="open"
        text "Open"
      dialog id="player"
        audio "assets/song.mp3" autoplay=true
        button commandfor="player" command="close" testId="close"
          text "Close"
"#,
    )
    .unwrap();
    let mut mirror = wire::Mirror::default();
    let first = mirror.apply(&session.take_and_acknowledge_delta().unwrap());
    let covered = |list: Option<Vec<wire::Audio>>| {
        list.expect("the list follows the dialog")[0].flags & AUDIO_COVERED != 0
    };
    assert!(covered(first.audio), "the dialog starts closed");
    for (time, id, hidden) in [
        (10, "open", false),
        (20, "close", true),
        (30, "open", false),
    ] {
        let button = mirror.any_by_test_id(id)[0];
        let generation = mirror.nodes[&button].generation;
        assert!(session.press(mirror.revision, button, generation, time));
        let delta = session.take_and_acknowledge_delta().unwrap();
        assert_eq!(
            covered(mirror.apply(&delta).audio),
            hidden,
            "after {id} at {time}"
        );
    }
}

#[cfg(all(exact_native, exact_audio, exact_media_seek))]
#[test]
fn each_run_of_fast_seek_sends_its_move() {
    let mut session = boot(
        r#"component App
  state step = 0
  state track = "song"
  action again
    fastSeek("song", 2.01)
  action both
    step = step + 1
    fastSeek(track, 5)
    fastSeek("ping", 0 - 3)
    fastSeek("song", 1.5)
    fastSeek("gone", 4)
  view
    column width="100%" height="100%"
      audio "assets/song.mp3" id="song" volume=0.5
      audio "assets/ping.mp3" id="ping"
      view position="absolute" left=(step * 10) top=200 width=20 height=20
      button press=again testId="again"
        text "Again"
      button press=both testId="both"
        text "Both"
"#,
    )
    .unwrap();
    let mut mirror = wire::Mirror::default();
    let first = mirror.apply(&session.take_and_acknowledge_delta().unwrap());
    let [song, ping] = first.audio.as_deref().unwrap() else {
        panic!("{first:?}")
    };
    let mut press = |id: &str, now| {
        let button = mirror.by_test_id(id).unwrap();
        let generation = mirror.nodes[&button].generation;
        assert!(session.press(mirror.revision, button, generation, now));
        let applied = mirror.apply(&session.take_and_acknowledge_delta().unwrap());
        assert!(session.take_and_acknowledge_delta().is_none(), "one frame");
        assert!(!applied.whole && applied.audio.is_none(), "{applied:?}");
        applied.seeks
    };
    for now in [10, 20] {
        assert_eq!(press("again", now), [(song.node, 2010)]);
    }
    // The node that moves with it would otherwise take the short form of a frame.
    let all = [(song.node, 5000), (ping.node, 0), (song.node, 1500)];
    assert_eq!(press("both", 30), all);
}

#[cfg(all(exact_native, exact_audio, exact_media_seek))]
#[test]
fn a_bound_time_reaches_the_sound() {
    let mut session = boot(
        r#"component App
  state at = 3
  action later
    at = 12.5
  view
    column width="100%" height="100%"
      audio "assets/song.mp3" paused=true currentTime=at
      audio "assets/ping.mp3"
      button press=later testId="later"
        text "Later"
"#,
    )
    .unwrap();
    let mut mirror = wire::Mirror::default();
    let times = |list: Option<Vec<wire::Audio>>| {
        let list = list.expect("the list carries the time");
        [list[0].position, list[1].position]
    };
    let first = mirror.apply(&session.take_and_acknowledge_delta().unwrap());
    assert_eq!(times(first.audio), [3.0, -1.0]);
    let button = mirror.by_test_id("later").unwrap();
    let generation = mirror.nodes[&button].generation;
    assert!(session.press(mirror.revision, button, generation, 10));
    let next = mirror.apply(&session.take_and_acknowledge_delta().unwrap());
    assert_eq!(times(next.audio), [12.5, -1.0]);
}

/// A build tool that leaves the reader out of an app gets an error, not a button that does nothing.
#[cfg(all(exact_native, exact_audio, not(exact_media_seek)))]
#[test]
fn a_library_without_the_moves_refuses_fast_seek() {
    let error = boot(
        r#"component App
  action again
    fastSeek("song", 2)
  view
    column
      audio "assets/song.mp3" id="song"
      button "Again" press=again
"#,
    )
    .err()
    .expect("the app needs --cfg exact_media_seek");
    assert!(error.contains("exact_media_seek"), "{error}");
}

#[cfg(all(exact_native, exact_audio, exact_audio_level))]
#[test]
fn a_sound_carries_the_id_that_a_reader_of_its_level_names() {
    let mut session = boot(
        r#"component App
  state note = "first"
  action other
    note = "second"
  view
    column width="100%" height="100%"
      audio "assets/song.mp3"
      audio "assets/note.mp3" id=note
      button press=other testId="other"
        text "Other"
"#,
    )
    .unwrap();
    let mut mirror = wire::Mirror::default();
    let ids = |applied: wire::Applied| {
        let rows = applied.audio.unwrap().into_iter();
        rows.map(|row| (row.src, row.id)).collect::<Vec<_>>()
    };
    let song = ("assets/song.mp3".to_string(), String::new());
    let note = |id: &str| ("assets/note.mp3".to_string(), id.to_string());
    let first = mirror.apply(&session.take_and_acknowledge_delta().unwrap());
    assert_eq!(ids(first), [song.clone(), note("first")]);
    let button = mirror.by_test_id("other").unwrap();
    let generation = mirror.nodes[&button].generation;
    assert!(session.press(mirror.revision, button, generation, 10));
    let changed = mirror.apply(&session.take_and_acknowledge_delta().unwrap());
    assert_eq!(ids(changed), [song, note("second")]);
}
