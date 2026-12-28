#[test]
fn video_controls_do_not_change_playback_or_source_flags() {
    use exact_core::scene_delta::columns::{link, Value};
    use exact_core_plan::vocab::PropId;
    let mut held = None;
    let write = link(|_, _| unreachable!()).write;
    for id in [PropId::Muted, PropId::Playsinline] {
        write(&mut held, id as u16, Some(&Value::Bool(true))).unwrap();
    }
    // Paused by default, muted, inline, bundled source.
    let base = 1 | 4 | 8 | 16;
    for (value, expected) in [(None, base), (Some(true), base | 32), (Some(false), base)] {
        write(
            &mut held,
            PropId::Controls as u16,
            value.map(Value::Bool).as_ref(),
        )
        .unwrap();
        assert_eq!(
            super::video_flags(held.as_deref().unwrap(), "demo.mp4"),
            expected
        );
    }
}

#[test]
fn video_flags_keep_source_and_playback_independent() {
    use exact_core::scene_delta::columns::{link, Value};
    use exact_core_plan::vocab::PropId;
    let mut held = None;
    let write = link(|_, _| unreachable!()).write;
    for (key, value, paused) in [
        (PropId::Autoplay, false, 1),
        (PropId::Autoplay, true, 0),
        (PropId::Paused, true, 1),
        (PropId::Paused, false, 0),
        (PropId::Autoplay, false, 0),
    ] {
        write(&mut held, key as u16, Some(&Value::Bool(value))).unwrap();
        for (src, source) in [
            ("", 0),
            ("assets/clip.wav", 16),
            ("assets/a:b.mp4", 16),
            ("app:/assets/song.mp3", 0),
            ("HTTP://example.org/clip.wav", 0),
            ("https://example.org/movie.mp4", 0),
        ] {
            assert_eq!(
                super::video_flags(held.as_deref().unwrap(), src),
                paused | source,
                "{key:?}={value} {src}"
            );
        }
    }
}

#[test]
fn playback_values_keep_htmls_defaults_and_the_players_limits() {
    use exact_core::scene_delta::columns::{link, Value};
    use exact_core_plan::vocab::PropId::{self, CurrentTime, PlaybackRate, Volume};
    let write = link(|_, _| unreachable!()).write;
    let number = |n: f64| Value::Float(n.to_bits());
    let media = |values: &[(PropId, Value)], audio| {
        let mut held = None;
        write(&mut held, PropId::Muted as u16, Some(&Value::Bool(true))).unwrap();
        for (id, value) in values {
            write(&mut held, *id as u16, Some(value)).unwrap();
        }
        super::video_playback(held.as_deref().unwrap(), audio)
    };
    let read = |values: &[(PropId, Value)]| media(values, false);
    assert_eq!(read(&[]), [1., 1., -1.]);
    let authored = [
        (Volume, number(0.2)),
        (PlaybackRate, Value::Int(2)),
        (CurrentTime, number(30.5)),
    ];
    assert_eq!(read(&authored), [0.2, 2., 30.5]);
    assert_eq!(media(&authored, true), [1., 1., 30.5], "an audio's levels");
    let high = [Volume, PlaybackRate, CurrentTime].map(|id| (id, number(1e300)));
    assert_eq!(read(&high), [1., 4., f32::MAX]);
    let low = [Volume, PlaybackRate, CurrentTime].map(|id| (id, number(-0.5)));
    assert_eq!(read(&low), [0., 0.25, -1.]);
    let unusable = [Volume, PlaybackRate, CurrentTime].map(|id| (id, number(f64::NAN)));
    assert_eq!(read(&unusable), [1., 1., -1.]);
}

#[test]
fn switching_background_playback_changes_only_the_policy_bit() {
    use exact_core::scene_delta::{columns::Kind, Operand};
    use exact_core_plan::vocab::PropId::AudiovisualBackgroundPlaybackPolicy;
    let mut core = exact_core::CoreSession::new(1);
    core.set_layout_factory(Some(exact_core_layout::driver_all_without_inline));
    let node = core.turn(|turn| turn.create_text("")).unwrap();
    for (word, bit) in [
        ("automatic", 0),
        ("continuesIfPossible", 64),
        ("pauses", 0),
        ("unknown", 0),
    ] {
        core.turn(|turn| {
            turn.set_column(
                exact_core_plan::COLUMNS.store,
                node,
                AudiovisualBackgroundPlaybackPolicy as u16,
                Kind::Str,
                Some(Operand::Text(word)),
            )
        })
        .unwrap();
        let properties = core.reader().get(node).unwrap().properties;
        assert_eq!(
            super::video_flags(properties.carried().as_deref().unwrap(), "clip.mp4"),
            17 | bit
        );
    }
}

#[test]
fn a_video_that_may_not_float_sets_its_own_bit() {
    use exact_core::scene_delta::{columns::Kind, Operand};
    let mut core = exact_core::CoreSession::new(1);
    core.set_layout_factory(Some(exact_core_layout::driver_all_without_inline));
    let node = core.turn(|turn| turn.create_text("")).unwrap();
    for (stays, bit) in [(true, 256), (false, 0)] {
        core.turn(|turn| {
            turn.set_column(
                exact_core_plan::COLUMNS.store,
                node,
                exact_core_plan::vocab::PropId::Disablepictureinpicture as u16,
                Kind::Bool,
                Some(Operand::Bool(stays)),
            )
        })
        .unwrap();
        let properties = core.reader().get(node).unwrap().properties;
        assert_eq!(
            super::video_flags(properties.carried().as_deref().unwrap(), "clip.mp4"),
            17 | bit
        );
    }
}

#[test]
fn a_stacked_video_sets_its_own_bit() {
    use exact_core::scene_delta::{columns::Kind, Operand};
    let mut core = exact_core::CoreSession::new(1);
    core.set_layout_factory(Some(exact_core_layout::driver_all_without_inline));
    let node = core.turn(|turn| turn.create_text("")).unwrap();
    core.turn(|turn| {
        turn.set_column(
            exact_core_plan::COLUMNS.store,
            node,
            exact_core_plan::vocab::PropId::Alpha as u16,
            Kind::Str,
            Some(Operand::Text("stacked")),
        )
    })
    .unwrap();
    let properties = core.reader().get(node).unwrap().properties;
    assert_eq!(
        super::video_flags(properties.carried().as_deref().unwrap(), "clip.mp4"),
        17 | 512
    );
}

#[test]
fn story_metadata_keeps_the_source_and_empty_fields_distinct() {
    use exact_core::scene_delta::{columns::Kind, Operand};
    use exact_core_plan::vocab::PropId::*;
    let mut core = exact_core::CoreSession::new(1);
    core.set_layout_factory(Some(exact_core_layout::driver_all_without_inline));
    let node = core.turn(|turn| turn.create_text("")).unwrap();
    for (id, text) in [
        (MediaTitle, "One\0Two"),
        (MediaAlbum, "夜"),
        (MediaArtwork, "assets/a.png"),
    ] {
        core.turn(|turn| {
            turn.set_column(
                exact_core_plan::COLUMNS.store,
                node,
                id as u16,
                Kind::Str,
                Some(Operand::Text(text)),
            )
        })
        .unwrap();
    }
    let properties = core.reader().get(node).unwrap().properties;
    let set = properties.carried().unwrap();
    let mut src = String::from("a.mp4");
    assert_eq!(super::append_metadata(&mut src, set.as_ref()).unwrap(), 128);
    assert_eq!(src, "a.mp4\0One�Two\0\0夜\0assets/a.png");
}

#[test]
fn a_part_of_a_file_follows_the_source() {
    use exact_core::scene_delta::columns::{link, Value};
    use exact_core_plan::vocab::PropId::{EndTime, StartTime};
    let mut held = None;
    let write = link(|_, _| unreachable!()).write;
    let mut part = |start: Option<Value>, end: Option<Value>| {
        write(&mut held, StartTime as u16, start.as_ref()).unwrap();
        write(&mut held, EndTime as u16, end.as_ref()).unwrap();
        let mut src = String::from("a.mp4");
        let set = held.as_deref();
        (set.map_or(0, |set| super::append_part(&mut src, set)), src)
    };
    let float = |n: f64| Some(Value::Float(n.to_bits()));
    assert_eq!(part(None, None), (0, "a.mp4".into()));
    assert_eq!(
        part(float(2.5), Some(Value::Int(5))),
        (1024, "a.mp4\04004000000000000\04014000000000000".into())
    );
    assert_eq!(
        part(None, float(47. / 30.)),
        (1024, "a.mp4\0\03ff9111111111111".into())
    );
    assert_eq!(
        part(Some(Value::Int(0)), float(f64::NAN)),
        (1024, "a.mp4\00000000000000000\0".into())
    );
}
