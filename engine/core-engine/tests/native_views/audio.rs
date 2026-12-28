use super::*;
use exact_core_engine::HostCommand;

#[test]
fn a_player_reports_to_the_handler_of_the_source_that_it_loaded() {
    use exact_engine_api::{ShownInput, ShownInputs};

    let plan = compile_app(
        r#"{"name":"Player","app":{"id":"org.example.player","name":"Player"}}"#,
        r#"component App:
  state log = ""
  state chapter = "one.mp3"
  state busy = false
  action ran:
    log = `${log} play`
  action waitForData:
    log = `${log} waiting`
  action resume:
    log = `${log} playing`
  action halted:
    log = `${log} pause`
  action finished:
    log = `${log} ended`
  action failed(message: string):
    log = `${log} ${message}`
  action tick(t: number):
    log = `${log} at ${t}`
  action length(d: number):
    log = `${log} of ${d}`
  action faster(rate: number):
    log = `${log} x${rate}`
  action next:
    chapter = "two.mp3"
  action back:
    fastSeek("player", 30.5)
    fastSeek("player", 60)
    fastSeek("player", 0 / 0)
  action cover:
    busy = true
  view:
    column:
      column inert=busy:
        audio chapter id="player" testId="player" play=ran waiting=waitForData playing=resume pause=halted ended=finished error=failed timeupdate=tick durationchange=length
      video "assets/clip.mp4" testId="clip"
      video "assets/short.mp4" testId="short" ratechange=ran
      video "assets/film.mp4" testId="film" pause=halted error=failed timeupdate=tick ratechange=faster seeked=finished
      button "Next" press=next testId="next"
      button "Cover" press=cover testId="cover"
      button "Back" press=back testId="back"
      text log testId="log"
"#,
    )
    .unwrap();
    let host = HostInputs {
        viewport: Viewport {
            width: 390.0,
            height: 844.0,
            font: 16.0,
        },
        platform: Box::new(FixedMeasure),
        column: StyleColumn::Ios,
    };
    let mut links = exact_core_link::dynamic(StyleColumn::Ios);
    links.native = Some(&exact_core_plan::native_tables::NativeTables::UIKIT_TEST);
    let mut engine = CoreEngine::product(plan, 1, host, links).unwrap();
    let mut snapshot = Snapshot::default();
    engine.open("/").unwrap();
    apply_next(&mut engine, &mut snapshot);
    let find = |engine: &mut CoreEngine, id: &str| match engine
        .sync(Question::Find { test_id: id.into() })
    {
        Ok(Answered::Node(Some(node))) => node,
        other => panic!("missing {id}: {other:?}"),
    };
    let [player, clip, short, film, next, cover, back, log] = [
        "player", "clip", "short", "film", "next", "cover", "back", "log",
    ]
    .map(|id| find(&mut engine, id));
    let time =
        |engine: &mut CoreEngine, snapshot: &Snapshot, node, kind, seconds: f64, source: &str| {
            let generation = snapshot.item(node).unwrap().node.generation;
            let target = Target::new(snapshot.header.revision, node, generation);
            let shown = engine.shown_identity();
            let posted = engine.post_shown(
                shown,
                target.revision,
                target.generation,
                ShownInput::from(Event::Native {
                    target,
                    kind,
                    request: seconds.to_bits(),
                    value: source.into(),
                }),
            );
            assert_eq!(posted, Verdict::Queued);
        };
    let report = |engine: &mut CoreEngine, snapshot: &Snapshot, node, kind, source: &str| {
        time(engine, snapshot, node, kind, 0., source)
    };
    let text = |snapshot: &Snapshot| snapshot.row::<exact_scene::Text>(log).unwrap().1.to_owned();

    use NativeEvent::{
        DurationChange, Ended, MediaError, Pause, Play, Playing, RateChange, Seeked, TimeUpdate,
        Waiting,
    };
    for kind in [Play, Waiting, Playing, Pause, Ended, MediaError] {
        report(&mut engine, &snapshot, player, kind, "one.mp3");
        assert_eq!(engine.run(), Verdict::Accepted);
        report(&mut engine, &snapshot, clip, kind, "assets/clip.mp4");
        assert_eq!(engine.run(), Verdict::Dropped);
    }
    apply_next(&mut engine, &mut snapshot);
    assert_eq!(text(&snapshot), " play waiting playing pause ended error");

    time(
        &mut engine,
        &snapshot,
        player,
        DurationChange,
        120.25,
        "one.mp3",
    );
    time(&mut engine, &snapshot, player, TimeUpdate, 60.5, "one.mp3");
    assert_eq!(engine.run(), Verdict::Accepted);
    assert_eq!(engine.run(), Verdict::Accepted);
    for seconds in [f64::NAN, f64::INFINITY, -1.] {
        time(
            &mut engine,
            &snapshot,
            player,
            TimeUpdate,
            seconds,
            "one.mp3",
        );
        assert_eq!(engine.run(), Verdict::AppRefused);
    }
    apply_next(&mut engine, &mut snapshot);
    assert_eq!(
        text(&snapshot),
        " play waiting playing pause ended error of 120.25 at 60.5"
    );

    assert_eq!(engine.post(Event::Press { node: back }), Verdict::Queued);
    assert_eq!(engine.run(), Verdict::Accepted);
    apply_next(&mut engine, &mut snapshot);
    let commands = engine.take_host_commands();
    let seek = |second: f64| HostCommand::SeekMedia(player, second.to_bits());
    assert_eq!(commands, [seek(30.5), seek(60.)]);

    // The press is ahead of the reports in the queue.
    assert_eq!(engine.post(Event::Press { node: next }), Verdict::Queued);
    report(&mut engine, &snapshot, player, Pause, "one.mp3");
    time(&mut engine, &snapshot, player, TimeUpdate, 61., "one.mp3");
    assert_eq!(engine.run(), Verdict::Accepted);
    assert_eq!(engine.run(), Verdict::Dropped);
    assert_eq!(engine.run(), Verdict::Dropped);
    apply_next(&mut engine, &mut snapshot);
    assert_eq!(
        text(&snapshot),
        " play waiting playing pause ended error of 120.25 at 60.5"
    );

    assert_eq!(engine.post(Event::Press { node: cover }), Verdict::Queued);
    assert_eq!(engine.run(), Verdict::Accepted);
    apply_next(&mut engine, &mut snapshot);
    assert!(snapshot.inert(player));
    report(&mut engine, &snapshot, player, Pause, "two.mp3");
    assert_eq!(engine.run(), Verdict::Accepted);
    apply_next(&mut engine, &mut snapshot);
    assert_eq!(
        text(&snapshot),
        " play waiting playing pause ended error of 120.25 at 60.5 pause"
    );

    let film_time = |engine: &mut CoreEngine, snapshot: &Snapshot, source: &str| {
        time(engine, snapshot, film, TimeUpdate, 4.5, source);
        engine.run()
    };
    assert_eq!(
        film_time(&mut engine, &snapshot, "one.mp3"),
        Verdict::Dropped
    );
    assert_eq!(
        film_time(&mut engine, &snapshot, "assets/film.mp4"),
        Verdict::Accepted
    );
    apply_next(&mut engine, &mut snapshot);
    assert!(text(&snapshot).ends_with(" pause at 4.5"));
    report(&mut engine, &snapshot, film, Seeked, "old.mp4");
    assert_eq!(engine.run(), Verdict::Dropped);
    report(&mut engine, &snapshot, film, Seeked, "assets/film.mp4");
    assert_eq!(engine.run(), Verdict::Accepted);
    apply_next(&mut engine, &mut snapshot);
    assert!(text(&snapshot).ends_with(" at 4.5 ended"));

    // An action takes the speed or leaves it.
    for (node, rate, source) in [
        (film, 1.5, "assets/film.mp4"),
        (short, 0.75, "assets/short.mp4"),
    ] {
        time(&mut engine, &snapshot, node, RateChange, rate, source);
        assert_eq!(engine.run(), Verdict::Accepted);
    }
    apply_next(&mut engine, &mut snapshot);
    assert!(text(&snapshot).ends_with(" at 4.5 ended x1.5 play"));
}

#[test]
fn a_video_floats_by_its_id_and_reports_whatever_it_has_loaded() {
    let plan = compile_app(
        r#"{"name":"Film","app":{"id":"org.example.film","name":"Film"}}"#,
        r#"component App:
  state log = ""
  state film = "one.mp4"
  action float:
    requestPictureInPicture("film")
    requestPictureInPicture("twin")
    requestPictureInPicture("nothing")
    exitPictureInPicture()
  action entered:
    log = `${log} enter`
  action left:
    log = `${log} leave`
  action refused(reason: string):
    log = `${log} ${reason}`
  action next:
    film = "two.mp4"
  view:
    column:
      video film id="film" testId="film" enterpictureinpicture=entered leavepictureinpicture=left pictureinpictureerror=refused
      video "assets/a.mp4" id="twin"
      video "assets/b.mp4" id="twin"
      button "Float" press=float testId="float"
      button "Next" press=next testId="next"
      text log testId="log"
"#,
    )
    .unwrap();
    let host = HostInputs {
        viewport: Viewport {
            width: 390.0,
            height: 844.0,
            font: 16.0,
        },
        platform: Box::new(FixedMeasure),
        column: StyleColumn::Ios,
    };
    let mut links = exact_core_link::dynamic(StyleColumn::Ios);
    links.native = Some(&exact_core_plan::native_tables::NativeTables::UIKIT_TEST);
    let mut engine = CoreEngine::product(plan, 1, host, links).unwrap();
    let mut snapshot = Snapshot::default();
    engine.open("/").unwrap();
    apply_next(&mut engine, &mut snapshot);
    let [film, float, next, log] = ["film", "float", "next", "log"].map(|id| {
        match engine.sync(Question::Find { test_id: id.into() }) {
            Ok(Answered::Node(Some(node))) => node,
            other => panic!("missing {id}: {other:?}"),
        }
    });

    assert_eq!(engine.post(Event::Press { node: float }), Verdict::Queued);
    assert_eq!(engine.run(), Verdict::Accepted);
    assert_eq!(
        engine.take_host_commands(),
        [
            HostCommand::FloatVideo(Some(film)),
            HostCommand::FloatVideo(None)
        ],
    );

    let shown = snapshot.header.revision;
    let generation = snapshot.item(film).unwrap().node.generation;
    use NativeEvent::{PictureEnter, PictureError, PictureLeave};
    for (kind, value) in [
        (PictureEnter, ""),
        (PictureLeave, ""),
        (PictureError, "NotAllowedError"),
    ] {
        // The film changes under the open window.
        assert_eq!(engine.post(Event::Press { node: next }), Verdict::Queued);
        let event = Event::Native {
            target: Target::new(shown, film, generation),
            kind,
            request: 0,
            value: value.into(),
        };
        assert_eq!(engine.post(event), Verdict::Queued);
        assert_eq!([engine.run(), engine.run()], [Verdict::Accepted; 2]);
    }
    apply_next(&mut engine, &mut snapshot);
    assert_eq!(
        snapshot.row::<exact_scene::Text>(log).unwrap().1,
        " enter leave NotAllowedError"
    );
}

#[test]
fn an_id_names_each_mounted_element_that_has_it() {
    let plan = compile_app(
        r#"{"name":"Player","app":{"id":"org.example.player","name":"Player"}}"#,
        r#"component App:
  state shown = true
  action drop:
    shown = false
  view:
    column:
      audio "assets/one.mp3" id="note" testId="one"
      audio "assets/other.mp3" id="notes"
      if shown:
        audio "assets/two.mp3" id="note" testId="two"
      button "Drop" press=drop testId="drop"
"#,
    )
    .unwrap();
    let host = HostInputs {
        viewport: Viewport {
            width: 390.0,
            height: 844.0,
            font: 16.0,
        },
        platform: Box::new(FixedMeasure),
        column: StyleColumn::Ios,
    };
    let mut links = exact_core_link::dynamic(StyleColumn::Ios);
    links.native = Some(&exact_core_plan::native_tables::NativeTables::UIKIT_TEST);
    let mut engine = CoreEngine::product(plan, 1, host, links).unwrap();
    engine.open("/").unwrap();
    let mut snapshot = Snapshot::default();
    apply_next(&mut engine, &mut snapshot);
    let [one, two, drop] =
        ["one", "two", "drop"].map(
            |id| match engine.sync(Question::Find { test_id: id.into() }) {
                Ok(Answered::Node(Some(node))) => node,
                other => panic!("missing {id}: {other:?}"),
            },
        );
    let named = |engine: &CoreEngine, id| {
        let mut nodes = Vec::new();
        engine.named_elements(id, |node| nodes.push(node));
        nodes
    };
    assert_eq!(named(&engine, "note"), [one, two]);
    assert_eq!(named(&engine, "none"), [0; 0]);
    assert_eq!(engine.post(Event::Press { node: drop }), Verdict::Queued);
    assert_eq!(engine.run(), Verdict::Accepted);
    apply_next(&mut engine, &mut snapshot);
    assert_eq!(named(&engine, "note"), [one]);
}
