//! The order of the queue: saving, moving, shuffling and playing next.
use super::*;

#[test]
fn seeded_save_playlist_exports_only_the_selected_filenames_in_live_order() {
    let root = tempfile::tempdir().unwrap();
    let [a, b, c] = ["夜 空.MP4", "Second.wav", "Third.mp3"].map(|name| {
        let file = root.path().join(name);
        std::fs::write(&file, [0; 8]).unwrap();
        file
    });
    let open = |paths: &[PathBuf]| {
        let mut app = Display::with_calls(
            plan().unwrap(),
            Playlist::open(paths).unwrap(),
            (640, 600),
            96,
            || {},
        )
        .unwrap();
        app.dispatch(Input::Expose, |f, _| Ok(f)).unwrap();
        app
    };
    let mut app = open(&[a.clone(), b.clone(), c.clone()]);
    let (tx, rx) = std::sync::mpsc::channel();
    app.host.on_text_export(move |name, text| {
        assert_eq!(name, "Playlist.m3u8");
        tx.send(text.to_owned()).unwrap();
    });
    click(&mut app, "queue-2");
    assert!(rx.try_recv().is_err());
    click(&mut app, "save-playlist");
    let text = rx.try_recv().unwrap();
    assert_eq!(text, "夜 空.MP4\nThird.mp3\nSecond.wav\n");
    assert!(rx.try_recv().is_err());
    assert!(app.host.find("video").is_some());
    let path = root.path().join("Saved.m3u8");
    std::fs::write(&path, text).unwrap();
    let mut again = open(&[b.clone(), path, c, a]);
    click(&mut again, "next");
    assert_eq!(again.host.title(), Some("Third — Player"));
    let mut repeated = open(&[b.clone(), b.clone(), b]);
    click(&mut repeated, "shuffle");
    assert!(repeated.host.find("save-playlist").is_none());
    assert!(repeated.host.find("save-limit").is_some());
    assert_eq!(center(&repeated, "repeat").0, center(&app, "repeat").0);
    click(&mut repeated, "next");
    assert_eq!(repeated.host.title(), Some("Second — Player"));
}

#[test]
fn seeded_repeat_retires_the_finished_load_even_with_one_track() {
    let root = tempfile::tempdir().unwrap();
    let paths = ["Intro.wav", "Harbor.mp4"].map(|name| {
        let file = root.path().join(name);
        std::fs::write(&file, [0; 8]).unwrap();
        file
    });
    for count in [1, 2] {
        let queue = Playlist::open(&paths[..count]).unwrap();
        let mut app = Display::with_calls(plan().unwrap(), queue, (640, 480), 96, || {}).unwrap();
        let show = |frame, _| Ok(frame);
        let track =
            |app: &Display<Playlist>| app.host.companion().audio.values().next().unwrap().clone();
        let send = |app: &mut Display<Playlist>, event| {
            app.host.audio_event(&track(app), event).unwrap();
            app.dispatch(Input::Tick, show).unwrap();
        };
        app.dispatch(Input::Expose, show).unwrap();
        click(&mut app, "repeat");
        assert!(track(&app).paused);
        click(&mut app, "toggle");
        let first = track(&app);
        if count == 2 {
            send(&mut app, AudioEvent::Ended);
            assert_ne!(track(&app).source, first.source);
        }
        send(&mut app, AudioEvent::Ended);
        let wrapped = track(&app);
        assert_eq!(wrapped.source, first.source);
        assert!(!wrapped.paused);
        assert_ne!(wrapped, first);
        click(&mut app, "next");
        if count == 2 {
            click(&mut app, "expand");
        }
        let before = track(&app);
        send(&mut app, AudioEvent::TimeUpdate(5.));
        let ctrl = Held {
            control: true,
            ..Held::default()
        };
        for repeat in [false, true] {
            app.dispatch(Input::Stroke("r", ctrl, repeat), show)
                .unwrap();
        }
        assert_eq!(track(&app), before);
        assert_eq!(app.host.text("time").as_deref(), Some("0:05 / –:––"));
        send(&mut app, AudioEvent::Ended);
        let after = track(&app);
        assert_eq!(app.host.find("play-0").is_none(), count == 2);
        assert_eq!(after.source, before.source);
        assert_ne!(after, before);
        assert!(!after.paused);
        assert_eq!(app.host.text("time").as_deref(), Some("0:00 / –:––"));
        app.host.audio_event(&before, AudioEvent::Error).unwrap();
        app.dispatch(Input::Tick, show).unwrap();
        assert_eq!(track(&app), after);
        send(&mut app, AudioEvent::Error);
        assert!(track(&app).paused);
        click(&mut app, "repeat");
        click(&mut app, "toggle");
        send(&mut app, AudioEvent::Ended);
        assert_eq!(app.host.text("status").as_deref(), Some("Finished"));
        assert!(track(&app).paused);
    }
}

#[test]
fn seeded_move_changes_the_saved_queue_without_restarting_the_track() {
    let root = tempfile::tempdir().unwrap();
    let paths = ["Tide.wav", "Tide.mp3", "Rain.wav"].map(|name| {
        let path = root.path().join(name);
        std::fs::write(&path, [0; 8]).unwrap();
        path
    });
    let queue = Playlist::open(&paths).unwrap();
    let mut app = Display::with_calls(plan().unwrap(), queue, (640, 600), 96, || {}).unwrap();
    let show = |frame, _| Ok(frame);
    app.dispatch(Input::Expose, show).unwrap();
    click(&mut app, "toggle");
    let playing = app.host.companion().audio.values().next().unwrap().clone();
    app.host
        .audio_event(&playing, AudioEvent::TimeUpdate(19.))
        .unwrap();
    app.dispatch(Input::Tick, show).unwrap();
    let (tx, rx) = std::sync::mpsc::channel();
    app.host
        .on_text_export(move |_, text| tx.send(text.to_owned()).unwrap());
    let ctrl = Held {
        control: true,
        ..Held::default()
    };
    let step = |key| Input::Stroke(key, ctrl, false);
    click(&mut app, "play-0");
    app.dispatch(step("ArrowDown"), show).unwrap();
    app.dispatch(Input::Stroke("Tab", Held::default(), false), show)
        .unwrap();
    for ignored in [
        step("ArrowUp"),
        Input::Stroke("ArrowDown", ctrl, true),
        Input::Stroke(
            "ArrowDown",
            Held {
                shift: true,
                ..ctrl
            },
            false,
        ),
    ] {
        app.dispatch(ignored, show).unwrap();
        assert_eq!(app.host.focus(), Some(app.host.find("move-0").unwrap()));
    }
    let old = app.targets().capture(step("ArrowDown"));
    app.dispatch(step("ArrowDown"), show).unwrap();
    assert_eq!(app.host.focus(), app.host.find("move-1"));
    app.deliver(old, show).unwrap();
    click(&mut app, "save-playlist");
    assert_eq!(rx.try_recv().unwrap(), "Tide.mp3\nTide.wav\nRain.wav\n");
    click(&mut app, "move-1");
    app.dispatch(step("ArrowDown"), show).unwrap();
    app.dispatch(step("ArrowDown"), show).unwrap();
    assert_eq!(app.host.focus(), app.host.find("move-2"));
    app.dispatch(step("ArrowUp"), show).unwrap();
    assert_eq!(app.host.focus(), app.host.find("move-1"));
    assert_eq!(app.host.text("time").as_deref(), Some("0:19 / –:––"));
    app.host.audio_event(&playing, AudioEvent::Ended).unwrap();
    app.dispatch(Input::Tick, show).unwrap();
    assert_eq!(app.host.title(), Some("Rain — Player"));
}

#[test]
fn seeded_shuffle_uses_the_seed_and_step_on_the_full_queue() {
    let root = tempfile::tempdir().unwrap();
    let paths: Vec<_> = (0..MAX_TRACKS)
        .map(|i| {
            let path = root.path().join(format!("Scene {i:02}.wav"));
            std::fs::write(&path, [0; 8]).unwrap();
            path
        })
        .collect();
    let orders = |seed| {
        let mut queue = Playlist::open(&paths).unwrap();
        queue.seed = seed;
        let mut app = Display::with_calls(plan().unwrap(), queue, (640, 480), 96, || {}).unwrap();
        let (tx, rx) = std::sync::mpsc::channel();
        app.host
            .on_text_export(move |_, text| tx.send(text.to_owned()).unwrap());
        app.dispatch(Input::Expose, |frame, _| Ok(frame)).unwrap();
        let mut result = Vec::new();
        for _ in 0..3 {
            click(&mut app, "shuffle");
            click(&mut app, "save-playlist");
            let text = rx.try_recv().unwrap();
            let mut names: Vec<_> = text.lines().collect();
            assert_eq!(names[0], "Scene 00.wav");
            names.sort_unstable();
            assert_eq!(
                names,
                paths
                    .iter()
                    .map(|path| path.file_name().unwrap().to_str().unwrap())
                    .collect::<Vec<_>>()
            );
            assert!(!result.contains(&text));
            result.push(text);
            click(&mut app, "restore-order");
        }
        result
    };
    let first = orders(0);
    assert_eq!(first, orders(0));
    assert_ne!(first[0], orders(u32::MAX)[0]);
}

#[test]
fn seeded_undo_a_shuffle_keeps_the_live_track_and_retires_a_held_save() {
    let root = tempfile::tempdir().unwrap();
    let paths = ["Ferry.wav", "Rain.wav", "Ferry.mp3"].map(|name| {
        let path = root.path().join(name);
        std::fs::write(&path, [0; 8]).unwrap();
        path
    });
    let queue = Playlist::open(&paths).unwrap();
    let mut app = Display::with_calls(plan().unwrap(), queue, (640, 480), 96, || {}).unwrap();
    let show = |frame, _| Ok(frame);
    let (tx, rx) = std::sync::mpsc::channel();
    app.host
        .on_text_export(move |_, text| tx.send(text.to_owned()).unwrap());
    let export = |app: &mut Display<Playlist>| {
        click(app, "save-playlist");
        rx.try_recv().unwrap()
    };
    let key = |app: &mut Display<Playlist>, key| {
        let ctrl = Held {
            control: true,
            ..Held::default()
        };
        app.dispatch(Input::Stroke(key, ctrl, false), show).unwrap();
    };
    app.dispatch(Input::Expose, show).unwrap();
    let original = export(&mut app);
    let shuffle = center(&app, "shuffle");
    click(&mut app, "queue-2");
    assert_eq!(center(&app, "shuffle"), shuffle);
    let edited = export(&mut app);
    assert_ne!(edited, original);
    let (x, y) = center(&app, "save-playlist");
    app.dispatch(Input::Down(x, y), show).unwrap();
    key(&mut app, "h");
    app.dispatch(Input::Up(x, y), show).unwrap();
    assert!(rx.try_recv().is_err(), "held Save survived shuffle");
    let shuffled = export(&mut app);
    assert_ne!(shuffled, edited);
    click(&mut app, "next");
    click(&mut app, "toggle");
    let audio =
        |app: &Display<Playlist>| app.host.companion().audio.values().next().unwrap().clone();
    let playing = audio(&app);
    app.host
        .audio_event(&playing, AudioEvent::TimeUpdate(45.))
        .unwrap();
    app.dispatch(Input::Tick, show).unwrap();

    let (x, y) = center(&app, "save-playlist");
    app.dispatch(Input::Down(x, y), show).unwrap();
    key(&mut app, "z");
    app.dispatch(Input::Up(x, y), show).unwrap();
    assert!(rx.try_recv().is_err(), "held Save survived undo");
    assert_eq!(export(&mut app), edited);
    click(&mut app, "undo-order");
    assert_eq!(export(&mut app), original);
    key(&mut app, "y");
    assert_eq!(export(&mut app), edited);
    click(&mut app, "redo-order");
    assert_eq!(export(&mut app), shuffled);
    assert_eq!(audio(&app).source, playing.source);
    assert!(!audio(&app).paused);
    assert_eq!(app.host.text("time").as_deref(), Some("0:45 / –:––"));
    key(&mut app, "z");
    click(&mut app, "restore-order");
    key(&mut app, "y");
    assert_eq!(export(&mut app), original);
    key(&mut app, "z");
    assert_eq!(export(&mut app), edited);
    key(&mut app, "h");
    let oldest = export(&mut app);
    for _ in 0..32 {
        key(&mut app, "h");
    }
    for _ in 0..32 {
        key(&mut app, "z");
    }
    assert_eq!(export(&mut app), oldest);
    key(&mut app, "z");
    assert_eq!(export(&mut app), oldest);
}

#[test]
fn seeded_shuffle_advances_the_same_load_and_restores_the_opening_order_by_id() {
    let root = tempfile::tempdir().unwrap();
    let names = ["Harbor.wav", "Rain.wav", "Harbor.mp3"];
    let paths = names.map(|name| {
        let path = root.path().join(name);
        std::fs::write(&path, [0; 8]).unwrap();
        path
    });
    let queue = Playlist::open(&paths).unwrap();
    let next = queue.rows[2].0.clone();
    let mut app = Display::with_calls(plan().unwrap(), queue, (640, 480), 96, || {}).unwrap();
    let show = |frame, _| Ok(frame);
    let current =
        |app: &Display<Playlist>| app.host.companion().audio.values().next().unwrap().clone();
    let (tx, rx) = std::sync::mpsc::channel();
    app.host
        .on_text_export(move |_, text| tx.send(text.to_owned()).unwrap());
    app.dispatch(Input::Expose, show).unwrap();
    click(&mut app, "toggle");
    let playing = current(&app);
    app.host
        .audio_event(&playing, AudioEvent::TimeUpdate(18.))
        .unwrap();
    app.dispatch(Input::Tick, show).unwrap();
    let ctrl = Held {
        control: true,
        ..Held::default()
    };
    app.dispatch(Input::Stroke("h", ctrl, false), show).unwrap();
    app.dispatch(Input::Stroke("h", ctrl, true), show).unwrap();
    assert_eq!(app.host.text("time").as_deref(), Some("0:18 / –:––"));
    assert_eq!(current(&app).source, playing.source);
    assert!(!current(&app).paused);
    click(&mut app, "save-playlist");
    assert_eq!(rx.try_recv().unwrap(), "Harbor.wav\nHarbor.mp3\nRain.wav\n");
    app.host.audio_event(&playing, AudioEvent::Ended).unwrap();
    app.dispatch(Input::Tick, show).unwrap();
    assert_eq!(current(&app).source, next);
    click(&mut app, "toggle");
    click(&mut app, "shuffle");
    assert!(current(&app).paused);
    assert_eq!(current(&app).source, next);
    click(&mut app, "restore-order");
    assert_eq!(current(&app).source, next);
    assert!(current(&app).paused);
    click(&mut app, "save-playlist");
    assert_eq!(rx.try_recv().unwrap(), names.join("\n") + "\n");
}

#[test]
fn seeded_play_next_keeps_the_current_load_and_uses_track_identity() {
    let root = tempfile::tempdir().unwrap();
    let paths = ["Intro.wav", "Harbor.wav", "Outro.wav", "Harbor.mp3"].map(|name| {
        let file = root.path().join(name);
        std::fs::write(&file, [0; 8]).unwrap();
        file
    });
    let queue = Playlist::open(&paths).unwrap();
    let last = queue.rows[3].0.clone();
    let mut app = Display::with_calls(plan().unwrap(), queue, (640, 480), 96, || {}).unwrap();
    let show = |frame, _| Ok(frame);
    app.dispatch(Input::Expose, show).unwrap();
    let key = |app: &mut Display<Playlist>, name| {
        app.dispatch(Input::Stroke(name, Held::default(), false), show)
            .unwrap();
    };
    let track =
        |app: &Display<Playlist>| app.host.companion().audio.values().next().unwrap().clone();
    key(&mut app, "MediaPlay");
    let first = track(&app);
    app.host
        .audio_event(&first, AudioEvent::TimeUpdate(45.))
        .unwrap();
    app.dispatch(Input::Tick, show).unwrap();
    click(&mut app, "queue-3");
    assert_eq!(track(&app).source, first.source);
    assert!(!track(&app).paused);
    assert_eq!(app.host.text("time").as_deref(), Some("0:45 / –:––"));
    assert!(app.host.find("queue-1").is_none());
    app.host.audio_event(&first, AudioEvent::Ended).unwrap();
    app.dispatch(Input::Tick, show).unwrap();
    assert_eq!(track(&app).source, last);
    assert!(!track(&app).paused);
    key(&mut app, "MediaPause");
    click(&mut app, "queue-0");
    assert_eq!(track(&app).source, last);
    assert!(track(&app).paused);
    key(&mut app, "MediaTrackNext");
    assert_eq!(track(&app).source, first.source);
    key(&mut app, "MediaTrackPrevious");
    assert_eq!(track(&app).source, last);
    click(&mut app, "restore-order");
    assert!(app.host.find("restore-order").is_none());
    assert_eq!(track(&app).source, last);
    assert!(track(&app).paused);
    key(&mut app, "MediaTrackPrevious");
    assert_eq!(app.host.title(), Some("Outro — Player"));
}
