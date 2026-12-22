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
    sheet "/sheet" Sheet present=sheet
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
    let mut session = boot(APP).unwrap();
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

    assert!(session.open_url_at("/detail", 40));
    let covered = |row: &Audio| Audio {
        flags: row.flags | AUDIO_COVERED,
        ..row.clone()
    };
    let hidden = vec![covered(&playing), covered(wind)];
    assert_eq!(next(&mut session).0, Some(hidden), "a page hides both");
    assert!(session.back(50));
    let (shown, _, remove) = next(&mut session);
    assert_eq!(shown, Some(vec![playing, wind.clone()]));

    let (revision, node, generation) = remove.unwrap();
    assert!(session.press(revision, node, generation, 60));
    assert_eq!(next(&mut session).0, Some(vec![wind.clone()]));
}
