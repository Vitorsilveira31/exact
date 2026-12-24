use super::{copies, PlaylistNames};

#[test]
fn seeded_playlist_export_needs_the_complete_selection_and_a_fresh_press() {
    let dir = tempfile::tempdir().unwrap();
    let output = dir.path().join("Mix.M3U8");
    let name = "Queue.m3u8";
    let list = "夜 空.MP4\nIntro.wav\n";
    let mut saves = copies::Pending::default();
    let press = Some(saves.interval());
    assert!(!saves.offer(press, name, list, || true));
    saves.playlist = PlaylistNames::new(&["Intro.wav".as_ref(), "夜 空.MP4".as_ref()]);
    for bad in [
        "Intro.wav",
        "Intro.wav\nIntro.wav",
        "Intro.wav\n../夜 空.MP4",
        "Other.wav\n夜 空.MP4",
    ] {
        assert!(!saves.offer(press, name, bad, || true));
    }
    assert!(saves.offer(press, name, list, || true));
    saves.cancel();
    assert!(saves.begin().is_none());
    assert!(!saves.offer(press, name, list, || true));
    assert!(saves.offer(Some(saves.interval()), name, list, || true));
    let (_, text) = saves.begin().unwrap();
    copies::write_new(&output, "m3u8", &text).unwrap();
    assert!(copies::write_new(&output, "m3u8", "replace").is_err());
    assert_eq!(std::fs::read_to_string(output).unwrap(), list);
}
