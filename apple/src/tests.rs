use super::*;
mod activities;
#[cfg(unix)]
mod live_return;
mod page;
mod refusals;
mod turn_retention;
struct StyledFixed;
impl exact_scene::text::StyledPlatform for StyledFixed {
    fn measure(&self, r: &exact_scene::text::Measurement<'_>) -> Metrics {
        let text: String = r.runs.iter().map(|run| run.text.as_ref()).collect();
        let size = r.runs[0].style.font_size;
        Metrics::new((text.len() as f32) * (size / 2.), size, size * 0.75)
    }
}

pub(crate) struct Measured;
impl Platform for Measured {
    fn measure(&self, text: &str, size: f32, width: f32) -> Metrics {
        let count = text.chars().count() as f32;
        let w = (count * size * 0.5).min(width);
        Metrics {
            width: w,
            height: size * (count * size * 0.5 / width).ceil().max(1.),
            baseline: size * 0.8,
        }
    }
}
pub(crate) fn presented(session: &mut Session) -> Revision {
    let revision = session.take().unwrap();
    let h = revision.header;
    assert_eq!(
        session.engine().unwrap().acknowledge(Acknowledgement::new(
            h.session,
            h.revision,
            h.generation
        )),
        Verdict::Accepted
    );
    revision
}

/// The words of a frame, without the names of their languages.
pub(crate) fn drawn(revision: &Revision) -> String {
    let words = revision.texts.iter().map(|row| {
        let start = row.text_offset as usize;
        &revision.utf8[start..start + row.text_count as usize]
    });
    String::from_utf8(words.flatten().copied().collect()).unwrap()
}

fn hello(id: u64) -> Session {
    hello_at(id, 390., 700., 17.)
}

fn hello_at(id: u64, width: f32, height: f32, font: f32) -> Session {
    let plan = contract::compile("component Hello\n  view\n    text \"Hello world\"\n").unwrap();
    Session::boot::<true>(&plan.encode(), id, width, height, font, Box::new(Measured)).unwrap()
}

#[cfg(unix)]
#[test]
fn standalone_wall_clock_matches_the_first_elapsed_reading() {
    use exact_plan::Value;
    use std::time::{SystemTime, UNIX_EPOCH};

    // Isolate TZ from concurrent tests and require a nonzero, fractional-hour offset.
    const CHILD: &str = "EXACT_TEST_STANDALONE_WALL_CLOCK";
    if std::env::var_os(CHILD).is_none() {
        let output = std::process::Command::new(std::env::current_exe().unwrap())
            .args([
                "--exact",
                "tests::standalone_wall_clock_matches_the_first_elapsed_reading",
            ])
            .env(CHILD, "1")
            .env("TZ", "Asia/Kathmandu")
            .output()
            .unwrap();
        let log = String::from_utf8_lossy(&output.stdout);
        assert!(
            output.status.success() && log.contains("1 passed"),
            "{log}{}",
            String::from_utf8_lossy(&output.stderr)
        );
        return;
    }
    let bytes = contract::compile(
        r#"component App:
  resource wall = exactTime()
  view:
    text wall.epochAtZero
"#,
    )
    .unwrap()
    .encode();
    let unix_ms = || {
        SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .unwrap()
            .as_secs_f64()
            * 1_000.
    };
    for uptime in [0., 86_400_000.] {
        let before = unix_ms();
        let mut session = if uptime == 0. {
            Session::boot::<true>(&bytes, 1, 390., 700., 17., Box::new(Measured)).unwrap()
        } else {
            let mut session =
                Session::boot::<false>(&bytes, 1, 390., 700., 17., Box::new(Measured)).unwrap();
            let engine = session.engine().unwrap();
            assert_eq!(
                engine.engine.live_clock(Box::new(move || uptime)),
                Verdict::Accepted
            );
            engine.open("/").unwrap();
            session
        };
        let after = unix_ms();
        let engine = &session.engine().unwrap().engine;
        let Some(Value::Record(wall)) = engine.resource_by_name("wall") else {
            panic!("exactTime must settle at boot");
        };
        let Value::Number(epoch) = wall[0] else {
            panic!("expected Unix milliseconds")
        };
        assert_eq!(engine.now_ms(), uptime);
        assert!(
            (before - 1.0..=after + 1.0).contains(&(epoch + uptime)),
            "{epoch} + {uptime}"
        );
        assert_eq!(wall[1], Value::Number(345.));
        #[cfg(target_vendor = "apple")]
        {
            let (zone, identifier) = core_product::clock_place::device();
            let expected = core_foundation::timezone::CFTimeZone::default().name();
            assert_eq!(zone, expected.to_string());
            let locale = identifier.split('@').next().unwrap().replace('_', "-");
            assert!(!locale.is_empty());
            for field in &wall[2..=4] {
                assert_eq!(*field, Value::str(&locale));
            }
            assert_eq!(wall[5], Value::str(&zone));
        }
    }
    assert_eq!(hello(2).engine().unwrap().engine.wall_time(), (0., 0.));
}

/// Two launches roll the same with a chance of one in 2^32.
#[cfg(target_vendor = "apple")]
#[test]
fn each_launch_has_a_seed_of_its_own_and_keeps_it() {
    let plan = contract::compile(
        "type Time = { seed: number }\ncomponent App:\n  resource time = exactTime() as shape Time\n  view:\n    text `${time.seed}`\n",
    )
    .unwrap()
    .encode();
    let seeds = [1, 2].map(|id| {
        let mut session =
            Session::boot::<true>(&plan, id, 390., 700., 17., Box::new(Measured)).unwrap();
        let engine = &mut session.engine().unwrap().engine;
        let time = engine.resource_by_name("time").cloned();
        engine.refresh_wall_clock().unwrap();
        assert_eq!(engine.resource_by_name("time"), time.as_ref());
        time
    });
    assert_ne!(seeds[0], seeds[1]);
}

#[cfg(unix)]
#[test]
fn standalone_wall_clock_starts_and_resumes_an_interval_without_a_resource() {
    const START: f64 = 1_700_000_000_000.;
    let plan = contract::compile(
        r#"component Break:
  view:
    progress start=1700000000000 end=1700000120000 format="countdown"
"#,
    )
    .unwrap();
    let mut session =
        Session::boot::<false>(&plan.encode(), 1, 390., 700., 17., Box::new(Measured)).unwrap();
    let loaded = session.engine().unwrap();
    loaded.engine.set_wall_clock(|_| Ok((START + 45_000., 0.)));
    loaded.open("/").unwrap();
    let mut scene = exact_scene::Snapshot::default();
    scene.apply(&presented(&mut session)).unwrap();
    let bar = scene.tables().roots[0];
    let value = |scene: &exact_scene::Snapshot| {
        let row = scene.row::<exact_scene::Authored>(bar).unwrap().0;
        assert_ne!(row.state & exact_scene::state::VALUED, 0);
        row.value
    };
    assert_eq!(value(&scene), 625_000);
    let engine = &mut session.engine().unwrap().engine;
    assert!(engine.armed_deadline().is_some());
    engine.set_wall_clock(|_| Ok((START + 130_000., 0.)));
    engine.refresh_wall_clock().unwrap();
    scene.apply(&presented(&mut session)).unwrap();
    assert_eq!(value(&scene), 0);
    assert!(session.engine().unwrap().engine.armed_deadline().is_none());
}

#[cfg(unix)]
#[test]
fn standalone_wall_clock_refresh_preserves_the_armed_tick() {
    use std::{cell::Cell, rc::Rc};
    const WALL: f64 = 1_700_000_000_000.;
    const UPTIME: f64 = 50_000.;
    let plan = contract::compile(
        r#"type Time = {
  epochAtZero: number,
  utcOffset: number,
  timeZone: string,
}
component App:
  resource time = exactTime() as shape Time
  state stamp = 0
  action sample:
    stamp = time.epochAtZero + performanceNow()
  task tick mount:
    every(1000, sample)
  view:
    column:
      text testId="stamp" `${stamp}`
      text testId="zone" `${time.timeZone} ${time.utcOffset}`
"#,
    )
    .unwrap();
    let mut session =
        Session::boot::<false>(&plan.encode(), 1, 390., 700., 17., Box::new(Measured)).unwrap();
    let now = Rc::new(Cell::new(UPTIME));
    let clock = now.clone();
    let loaded = session.engine().unwrap();
    loaded
        .engine
        .set_wall_clock(|_| Ok((WALL - 86_400_000., 0.)));
    assert_eq!(
        loaded.engine.live_clock(Box::new(move || clock.get())),
        Verdict::Accepted
    );
    loaded.open("/").unwrap();
    presented(&mut session);
    let engine = &mut session.engine().unwrap().engine;
    let arm = engine.armed_deadline().unwrap();
    now.set(UPTIME + 500.);
    engine.set_wall_clock(|facts| {
        facts.time_zone = "Asia/Kathmandu".into();
        Ok((WALL + 500., 345.))
    });
    let raw = (&mut session as *mut Session).cast();
    assert!(unsafe { core_product::exact_session_refresh_wall_clock(raw) });
    let zone = presented(&mut session);
    assert_eq!(String::from_utf8_lossy(&zone.utf8), "Asia/Kathmandu 345");
    let engine = &mut session.engine().unwrap().engine;
    assert_eq!(engine.now_ms(), UPTIME);
    assert_eq!(engine.armed_deadline().as_ref(), Some(&arm));
    now.set(UPTIME + 1000.);
    assert_eq!(engine.post_deadline(arm, now.get()), Verdict::Queued);
    assert!(session.run(), "{}", session.error);
    let update = presented(&mut session);
    assert_eq!(String::from_utf8_lossy(&update.utf8), "1700000001000");
}

#[cfg(unix)]
#[test]
fn standalone_wall_clock_projects_the_place_without_a_timer() {
    use exact_plan::Value;

    let bytes = contract::compile(
        r#"type Place = { timeZone: string, locale: string, formatLocale: string, resolvedLocale: string }
component App:
  resource place = exactTime() as shape Place
  view:
    text place.timeZone
"#,
    )
    .unwrap()
    .encode();
    let mut session =
        Session::boot::<false>(&bytes, 1, 390., 700., 17., Box::new(Measured)).unwrap();
    let loaded = session.engine().unwrap();
    loaded.engine.set_wall_clock(|facts| {
        core_product::clock_place::apply(
            facts,
            ("America/St_Johns", "en_CA@calendar=gregorian", 1),
        );
        Ok((1_700_000_000_000., -210.))
    });
    loaded.open("/").unwrap();
    let Some(Value::Record(place)) = loaded.engine.resource_by_name("place") else {
        panic!("exactTime must settle at boot");
    };
    assert_eq!(place[0], Value::str("America/St_Johns"));
    for field in &place[1..=3] {
        assert_eq!(*field, Value::str("en-CA"));
    }
    presented(&mut session);
    let engine = &mut session.engine().unwrap().engine;
    engine.set_wall_clock(|facts| {
        facts.time_zone = "UTC".into();
        Err("clock unavailable")
    });
    assert_eq!(engine.refresh_wall_clock(), Err("clock unavailable"));
    assert!(session.take().is_none());
    let engine = &mut session.engine().unwrap().engine;
    engine.set_wall_clock(|facts| {
        assert_eq!(facts.time_zone, "America/St_Johns");
        facts.time_zone = "Asia/Tokyo".into();
        Ok((1_699_999_000_000., 540.))
    });
    engine.refresh_wall_clock().unwrap();
    assert_eq!(engine.wall_time(), (1_699_999_000_000., 540.));
    assert_eq!(
        String::from_utf8_lossy(&presented(&mut session).utf8),
        "Asia/Tokyo"
    );
}

#[cfg(unix)]
#[test]
fn standalone_wall_clock_keeps_each_missing_setting_at_its_default() {
    use exact_core_plan::host_facts::HostFacts;

    for (zone, identifier, expected_zone, expected_locale) in [
        ("", "", "UTC", "en-US"),
        ("Asia/Tokyo", "@calendar=gregorian", "Asia/Tokyo", "en-US"),
        ("", "zh_Hans_CN", "UTC", "zh-Hans-CN"),
        ("Etc/GMT+3", "en_CA", "Etc/GMT+3", "en-CA"),
        ("bad zone", "es-419@collation=standard", "UTC", "es-419"),
        ("", "en__CA", "UTC", "en-US"),
        ("", "12_CA", "UTC", "en-US"),
        ("", "en_!", "UTC", "en-US"),
        ("", "en_CA1234567", "UTC", "en-US"),
    ] {
        let mut facts = HostFacts::default();
        core_product::clock_place::apply(&mut facts, (zone, identifier, 0));
        assert_eq!(facts.time_zone, expected_zone);
        assert_eq!(facts.locale, expected_locale);
        assert_eq!(facts.resolved_locale, expected_locale);
        if expected_locale == "en-US" {
            assert!(facts.format_locale.is_empty());
        } else {
            assert_eq!(facts.format_locale, expected_locale);
        }
    }
}

#[test]
fn seeded_haptic_commands_drain_once_in_order_without_consuming_other_commands() {
    let label = contract::compile("component App\n  view\n    text \"haptic\"\n").unwrap();
    assert!(!exact_core_plan::haptic_commands_required(&label));
    let plan = contract::compile(
        r#"component App
  state unknown = "unregistered"
  action play
    haptic("impact-soft")
    reload()
    haptic(unknown)
    haptic("success")
    haptic("impact-soft")
  view
    button "Play" press=play
"#,
    )
    .unwrap();
    assert!(exact_core_plan::haptic_commands_required(&plan));
    let mut s =
        Session::boot::<true>(&plan.encode(), 1, 390., 700., 17., Box::new(Measured)).unwrap();
    let frame = presented(&mut s);
    let target = frame
        .nodes
        .iter()
        .find(|n| n.flags & exact_scene::flag::PRESSABLE != 0)
        .unwrap();
    assert!(s.post(Event::Press { node: target.node }));

    extern "C" fn record(ctx: *mut c_void, kind: u8) {
        unsafe { (*ctx.cast::<Vec<u8>>()).push(kind) }
    }
    let drain = |session: &mut Session| {
        let mut cues = Vec::<u8>::new();
        unsafe {
            exact_session_take_haptics(session, ptr::from_mut(&mut cues).cast(), Some(record));
        }
        cues
    };
    assert!(drain(&mut s).is_empty(), "posting cannot play a cue");
    assert!(s.run(), "{}", s.error);
    let kinds: Vec<_> = drain(&mut s)
        .into_iter()
        .map(|code| exact_plan::HAPTIC_KINDS[usize::from(code)])
        .collect();
    assert_eq!(kinds, ["impact-soft", "success", "impact-soft"]);
    assert!(drain(&mut s).is_empty());
    assert_eq!(
        s.engine().unwrap().engine.drain_terminal_commands(),
        [("reload".to_string(), vec![])]
    );
}

/// What a counter publishes over its boot, two presses, a resize, and a refusal's whole resend.
fn published() -> Vec<Revision> {
    let source = "component Counter\n  state count = 0\n  action increment\n    count = count + 1\n  view\n    column\n      text \"Hello world\"\n      button press=increment\n        text `${count}`\n";
    let plan = contract::compile(source).unwrap();
    let mut s = Session::boot::<true>(&plan.encode(), 5, 390., 700., 17., Box::new(Measured));
    let s = s.as_mut().unwrap();
    let mut out = vec![presented(s)];
    let pressable = |r: &Revision| {
        r.nodes
            .iter()
            .find(|n| n.flags & exact_scene::flag::PRESSABLE != 0)
            .map(|n| (n.node, n.generation))
    };
    let (node, generation) = pressable(&out[0]).unwrap();
    for _ in 0..2 {
        let revision = out.last().unwrap().header.revision;
        assert!(s.post(Event::Shown {
            revision,
            generation,
            input: Box::new(Event::Press { node })
        }));
        assert_eq!(s.engine().unwrap().run(), Verdict::Accepted);
        out.push(presented(s));
    }
    s.resize(60., 500., 17.).unwrap();
    let refused = s.take().unwrap_or_else(|| panic!("{}", s.error));
    let h = refused.header;
    let ack = Acknowledgement::new(h.session, h.revision, h.generation);
    assert_eq!(s.engine().unwrap().refuse(ack), Verdict::Accepted);
    out.extend([refused, presented(s)]);
    for rev in &mut out {
        rev.header.generation = 0;
    }
    out
}

#[test]
fn the_registrys_core_selection_publishes_deterministically() {
    assert_eq!(published(), published());
}

fn frames(revision: &Revision) -> Vec<[f32; 4]> {
    revision
        .nodes
        .iter()
        .map(|n| [n.x, n.y, n.width, n.height])
        .collect()
}

/// Whether a consumer holding `held` applies `next`.
fn follows(held: &Revision, next: &Revision) -> bool {
    let mut consumer = exact_scene::Snapshot::default();
    consumer.apply(held).is_ok() && consumer.apply(next).is_ok()
}

#[test]
fn a_resized_session_publishes_the_kernels_layout_at_the_new_viewport() {
    let mut session = hello(5);
    let first = presented(&mut session);
    session.resize(60., 500., 17.).unwrap();
    let second = presented(&mut session);
    assert!(follows(&first, &second));
    let booted = hello_at(6, 60., 500., 17.).take().unwrap();
    assert_eq!(frames(&second), frames(&booted));
    assert_ne!(frames(&second), frames(&first));
    session.resize(60., 500., 23.).unwrap();
    let third = presented(&mut session);
    let mut held = exact_scene::Snapshot::default();
    held.apply(&first).unwrap();
    held.apply(&second).unwrap();
    held.apply(&third).unwrap();
    let booted = hello_at(7, 60., 500., 23.).take().unwrap();
    assert_eq!(frames(&third), frames(&booted));
    assert_ne!(frames(&third), frames(&second));
}

#[test]
fn an_untaken_revision_is_replaced_and_still_follows_the_last_taken() {
    let mut session = hello(8);
    let first = presented(&mut session);
    session.resize(200., 500., 17.).unwrap();
    session.resize(300., 500., 17.).unwrap();
    let latest = presented(&mut session);
    assert!(follows(&first, &latest));
    assert_eq!(
        frames(&latest),
        frames(&hello_at(9, 300., 500., 17.).take().unwrap())
    );
    assert!(session.take().is_none());
}

#[test]
fn an_invalid_resize_is_refused_and_publishes_nothing() {
    let mut session = hello(10);
    presented(&mut session);
    assert!(session.resize(f32::NAN, 500., 17.).is_err());
    assert!(session.resize(300., 500., 0.).is_err());
    assert!(session.take().is_none());
    let raw = Box::into_raw(Box::new(session)).cast();
    unsafe {
        assert!(!exact_session_resize(raw, -1., 500., 17.));
        let mut len = 0;
        let error = slice::from_raw_parts(exact_session_error(raw, &mut len), len);
        assert!(std::str::from_utf8(error)
            .unwrap()
            .contains("positive finite"));
        assert!(exact_session_resize(raw, 300., 500., 17.));
        let revision = exact_session_take(raw);
        assert_eq!((*exact_revision_header(revision)).revision, 2);
        exact_revision_release(revision);
        exact_session_free(raw);
    }
}

#[test]
fn two_sessions_have_independent_owned_snapshots() {
    let mut first = hello(1);
    let mut second = hello(2);
    let snapshot = first.take().unwrap();
    assert!(first.take().is_none());
    drop(first);
    let other = second.take().unwrap();
    assert_eq!(snapshot.utf8, b"Hello world");
    assert_eq!(other.utf8, snapshot.utf8);
    assert_ne!(other.header.session, snapshot.header.session);
    assert!(second.open("exact3:///"));
    assert!(second.open("exact3://"));
    assert!(second.open("exact3-tier2-text://"));
    assert!(second.open("exact3-tier2-text:///"));
    assert_eq!(strip_app_scheme("exact3-tier2-text:///items/1"), "/items/1");
    assert_eq!(
        strip_app_scheme("https://example.com"),
        "https://example.com"
    );
    assert!(second.take().is_none());
}

#[test]
fn unknown_location_names_its_fix_and_changes_no_revision() {
    let mut session = hello(3);
    session.take();
    assert!(!session.open("exact3:///missing"));
    assert!(session.error.contains("exact3:///missing"));
    assert!(session.error.contains("open exact3:///"));
    assert!(session.take().is_none());
}

#[test]
fn invalid_boot_is_refused_before_a_scene_is_published() {
    assert!(Session::boot::<true>(b"bad", 1, 390., 700., 17., Box::new(Measured)).is_err());
    assert!(Session::boot::<true>(b"bad", 1, f32::NAN, 700., 17., Box::new(Measured)).is_err());
}

#[test]
fn c_revision_outlives_its_session_until_release() {
    let raw = Box::into_raw(Box::new(hello(4))).cast();
    unsafe {
        let revision = exact_session_take(raw);
        assert!(!revision.is_null());
        exact_session_free(raw);
        let header = &*exact_revision_header(revision);
        assert_eq!(header.session, 4);
        let mut count = 0;
        assert!(!exact_revision_rows(revision, Array::Nodes as u32, &mut count).is_null());
        assert_eq!(count, 1);
        let text = &*exact_revision_rows(revision, Array::Texts as u32, &mut count)
            .cast::<exact_scene::Text>();
        assert_eq!(count, 1);
        let utf8 = exact_revision_rows(revision, Array::Utf8 as u32, &mut count).cast::<u8>();
        let utf8 = utf8.add(text.text_offset as usize);
        assert_eq!(
            slice::from_raw_parts(utf8, text.text_count as usize),
            b"Hello world"
        );
        assert!(
            exact_revision_rows(revision, Array::Fonts as u32, &mut count).is_null() || count == 0
        );
        assert!(exact_revision_rows(revision, 99, &mut count).is_null() && count == 0);
        exact_revision_release(revision);
    }
}

#[test]
fn notes_fixture_carrier_delivers_without_a_swift_url() {
    assert!(fixture_case(false));
    assert!(
        !fixture_case(true),
        "the same acceptance refuses an empty list fixture"
    );
}
fn fixture_case(seed: bool) -> bool {
    let app = std::path::Path::new(env!("CARGO_MANIFEST_DIR")).join("../apps/notes");
    let plan = contract::compile_path_mapped(&app.join("app.contract"))
        .unwrap()
        .0;
    let table: toml::Value = toml::from_str(include_str!("../fixtures.toml")).unwrap();
    let mut rows = serde_json::to_value(&table["reply"]).unwrap();
    for row in rows.as_array_mut().unwrap() {
        row["body"] = serde_json::json!(std::fs::read_to_string(
            app.join(row["body"].as_str().unwrap())
        )
        .unwrap());
    }
    if seed {
        rows[0]["body"] = serde_json::json!("[]");
    }
    let mut s =
        Session::boot::<true>(&plan.encode(), 42, 390., 844., 17., Box::new(Measured)).unwrap();
    let first = presented(&mut s);
    let mut held = exact_scene::Snapshot::default();
    held.apply(&first).unwrap();
    let bytes = rows.to_string();
    unsafe {
        assert!(exact_session_fixtures(
            (&mut s as *mut Session).cast(),
            bytes.as_ptr(),
            bytes.len()
        ));
    }
    let Some(list) = s.take() else { return false };
    let h = list.header;
    assert_eq!(
        s.engine()
            .unwrap()
            .acknowledge(Acknowledgement::new(h.session, h.revision, h.generation)),
        Verdict::Accepted
    );
    held.apply(&list).unwrap();
    if !held
        .tables()
        .sides
        .texts
        .values()
        .any(|(_, t)| t == "Ideas")
    {
        return false;
    }
    let Answered::Node(Some(node)) = s
        .engine()
        .unwrap()
        .sync(Question::Find {
            test_id: "row-2".into(),
        })
        .unwrap()
    else {
        panic!("row is presented")
    };
    assert!(s.post(Event::Shown {
        revision: held.header.revision,
        generation: held.item(node).unwrap().node.generation,
        input: Box::new(Event::Press { node })
    }));
    unsafe {
        assert!(exact_session_run((&mut s as *mut Session).cast()));
    }
    held.apply(&presented(&mut s)).unwrap();
    assert_eq!(s.engine().unwrap().url(), "/notes/2");
    let Answered::Node(Some(title)) = s
        .engine()
        .unwrap()
        .sync(Question::Find {
            test_id: "title".into(),
        })
        .unwrap()
    else {
        panic!("detail is presented")
    };
    assert_eq!(held.row::<exact_scene::Text>(title).unwrap().1, "Ideas");
    true
}

pub(crate) fn pressed(session: &mut Session, test_id: &str) -> Verdict {
    let engine = session.engine().unwrap();
    let node = match engine.sync(Question::Find {
        test_id: test_id.into(),
    }) {
        Ok(Answered::Node(Some(node))) => node,
        other => panic!("no node `{test_id}`: {other:?}"),
    };
    assert_eq!(engine.post(Event::Press { node }), Verdict::Queued);
    engine.run()
}

#[test]
fn handoff_follows_each_windows_guarded_visit_and_back() {
    let plan = contract::compile(
        r#"
routes nav:
  home "/"
  article "/articles/:id" window=reuse handoff=true
  draft "/draft/:id" window=reuse handoff=false
  restricted "/restricted" handoff=true
    when visible else redirect home

component App:
  state visible = false
  action edit:
    nav = push(nav, "/draft/1")
  view:
    button press=edit testId="edit":
      text "Edit"
"#,
    )
    .unwrap()
    .encode();
    let open = |id, url: &str| {
        let mut s =
            Session::boot_inputs::<true, false>(&plan, id, 390., 700., 17., Box::new(Measured))
                .unwrap();
        assert!(s.open(url), "{}", s.error);
        s
    };
    let mut a = open(1, "/articles/1");
    let mut b = open(2, "/articles/2");
    let eligible =
        |s: &mut Session| unsafe { exact_session_allows_handoff((s as *mut Session).cast()) };
    assert!(eligible(&mut a) && eligible(&mut b));
    assert_eq!(pressed(&mut a, "edit"), Verdict::Accepted);
    assert_eq!(a.engine().unwrap().url(), "/draft/1");
    assert!(!eligible(&mut a) && eligible(&mut b));
    let engine = a.engine().unwrap();
    assert_eq!(engine.post(Event::Back), Verdict::Queued);
    assert_eq!(engine.run(), Verdict::Accepted);
    assert_eq!(engine.url(), "/articles/1");
    assert!(eligible(&mut a) && eligible(&mut b));
    assert!(a.open("/restricted"));
    assert_eq!(a.engine().unwrap().url(), "/");
    assert!(!eligible(&mut a));
}

#[test]
fn ordinary_session_delivers_window_intents_and_restores_the_route() {
    let plan = contract::compile(
        r#"
routes nav:
  home "/"
  note "/note" window=reuse handoff=true

component App:
  action popOut:
    openWindow(path("note"))
  view:
    button press=popOut testId="pop":
      text "Open Note"
"#,
    )
    .unwrap()
    .encode();
    let mut s =
        Session::boot_inputs::<true, false>(&plan, 4, 390., 700., 17., Box::new(Measured)).unwrap();
    assert!(s.open("/note"), "{}", s.error);
    assert_eq!(pressed(&mut s, "pop"), Verdict::Accepted);
    let raw = (&mut s as *mut Session).cast();
    unsafe {
        let mut len = 0;
        let take = || {
            let (mut url, mut length, mut reuse) = (ptr::null(), 0, false);
            let kind = exact_session_take_window_intent(
                raw,
                &mut url,
                &mut length,
                ptr::null_mut(),
                ptr::null_mut(),
                &mut reuse,
                ptr::null_mut(),
            );
            let path = (!url.is_null()).then(|| slice::from_raw_parts(url, length).to_vec());
            (kind, path, reuse)
        };
        assert_eq!(take(), (1, Some(b"/note".to_vec()), true));
        assert_eq!(take(), (0, None, false));
        let data = exact_session_export_nav(raw, &mut len);
        assert!(!data.is_null() && len > 0);
        let snapshot = slice::from_raw_parts(data, len).to_vec();
        assert!(exact_session_open(raw, b"/".as_ptr(), 1));
        assert!(!exact_session_allows_handoff(raw));
        assert!(exact_session_target_id(raw, &mut len).is_null());
        assert!(exact_session_restore_nav(
            raw,
            snapshot.as_ptr(),
            snapshot.len()
        ));
        assert!(exact_session_allows_handoff(raw));
        let site = b"https://example.org";
        exact_session_set_webpage_origin(raw, site.as_ptr(), site.len());
        let id = exact_session_target_id(raw, &mut len);
        assert!(!id.is_null());
        assert_eq!(slice::from_raw_parts(id, len), b"https://example.org/note");
    }
}

/// The walk's shortest panicking sequence on the routed fixture, on the engine a device host
/// builds: `open /items/1; press refused` pushes `/items/b?unread=1`, whose query parameter no
/// route declares. The turn is refused by name, and the next input runs.
#[test]
fn a_pushed_url_the_location_table_refuses_is_a_refused_turn_on_a_device_host() {
    let source = include_str!("../../apps/web-fixture/routes/app.contract");
    let plan = contract::compile(source).unwrap().encode();
    let mut s =
        Session::boot_inputs::<true, false>(&plan, 4, 390., 700., 17., Box::new(Measured)).unwrap();
    assert!(s.open("exact3:///items/1"), "{}", s.error);
    let url = s.engine().unwrap().url();
    assert_eq!(pressed(&mut s, "refused"), Verdict::CommitRefused);
    let engine = s.engine().unwrap();
    let turn = engine.turns(0).last().unwrap().clone();
    assert_eq!(
        (turn.verdict, turn.writes.len(), &turn.url),
        (Verdict::CommitRefused, 0, &url)
    );
    assert_eq!(engine.url(), url);
    assert_eq!(pressed(&mut s, "next"), Verdict::Accepted);
    assert_eq!(s.engine().unwrap().url(), "/items/b?q=second");
}

#[test]
fn snapshot_tracks_modals_scroll_extent_and_lazy_order() {
    let source = "component App:
  state open = false
  action toggle:
    open = !open
  view:
    column:
      button press=toggle:
        text \"Toggle\"
      scroll height=100 width=200:
        column height=350 width=200:
          text \"Tall\"
      if open:
        view role=\"alertdialog\" aria-label=\"Confirm\":
          text \"Sure?\"
";
    let plan = contract::compile(source).unwrap();
    let mut session =
        Session::boot::<true>(&plan.encode(), 901, 390., 700., 17., Box::new(Measured)).unwrap();
    let snap = unsafe { exact_snapshot_create() };
    let rev1 = presented(&mut session);
    assert!(unsafe { exact_snapshot_apply(snap, (&rev1 as *const Revision).cast()) });
    assert!(!unsafe { exact_snapshot_has_modal(snap) });

    // Scroll extent returns the nested child height in one FFI call.
    let scroll_id = rev1
        .nodes
        .iter()
        .find(|n| n.flags & exact_scene::flag::SCROLLS != 0)
        .expect("scroll node")
        .node;
    let (mut w, mut h) = (0.0f32, 0.0f32);
    unsafe { exact_snapshot_scroll_extent(snap, scroll_id, &mut w, &mut h) };
    assert!(
        (w - 200.0).abs() < 0.5 && (h - 350.0).abs() < 0.5,
        "got ({w}, {h})"
    );

    // Lazy reading order populates on demand.
    let mut order_len = 0usize;
    let order_ptr = unsafe { exact_snapshot_order(snap, &mut order_len) };
    assert!(!order_ptr.is_null() && order_len >= 3);

    // Toggling the modal sets and clears exact_snapshot_has_modal.
    let (btn_id, btn_gen) = rev1
        .nodes
        .iter()
        .find(|n| n.flags & exact_scene::flag::PRESSABLE != 0)
        .map(|n| (n.node, n.generation))
        .expect("button node");
    assert!(session.post(Event::Shown {
        revision: rev1.header.revision,
        generation: btn_gen,
        input: Box::new(Event::Press { node: btn_id }),
    }));
    assert_eq!(session.engine().unwrap().run(), Verdict::Accepted);
    let rev2 = presented(&mut session);
    assert!(unsafe { exact_snapshot_apply(snap, (&rev2 as *const Revision).cast()) });
    assert!(unsafe { exact_snapshot_has_modal(snap) });

    assert!(session.post(Event::Shown {
        revision: rev2.header.revision,
        generation: btn_gen,
        input: Box::new(Event::Press { node: btn_id }),
    }));
    assert_eq!(session.engine().unwrap().run(), Verdict::Accepted);
    let rev3 = presented(&mut session);
    assert!(unsafe { exact_snapshot_apply(snap, (&rev3 as *const Revision).cast()) });
    assert!(!unsafe { exact_snapshot_has_modal(snap) });

    unsafe { exact_snapshot_free(snap) };
}

#[test]
fn styled_selected_with_lists_registry_emits_row_pairs_while_without_lists_emits_none() {
    let source = r#"component App:
  state rows: number[] = range(100)
  view:
    column width=320 height=240:
      list virtualized=true height=96 width=320 estimated-item-height=32:
        for i in rows key=i:
          column height=32:
            text `Row ${i}` height=16
            text `Sub ${i}` height=16
"#;
    let plan = contract::compile(source).unwrap().encode();
    let viewport = Viewport {
        width: 320.,
        height: 240.,
        font: 16.,
    };
    let run = |select_lists: bool| {
        let mut links = crate::links::Registry::core();
        if select_lists {
            links.select_lists();
        }
        let mut session = Session::boot_styled_selected::<false>(
            &plan,
            if select_lists { 801 } else { 802 },
            viewport,
            Box::new(StyledFixed),
            links,
        )
        .unwrap();
        let whole = presented(&mut session);
        let list_id = whole
            .nodes
            .iter()
            .find(|n| n.flags & exact_scene::flag::SCROLLS != 0)
            .expect("list scroller")
            .node;
        let list_gen = whole
            .nodes
            .iter()
            .find(|n| n.node == list_id)
            .unwrap()
            .generation;
        let value = "640".as_bytes().to_vec();
        let record = exact_scene::Observation {
            session: whole.header.session,
            revision: whole.header.revision,
            generation: whole.header.generation,
            node: list_id,
            node_generation: list_gen,
            interaction: 0,
            kind: exact_scene::Observed::Scroll as u32,
            phase: exact_scene::Phase::Changed as u32,
            value_offset: 0,
            value_count: value.len() as u32,
        };
        assert!(session.post(Event::Observed { record, value }));
        assert_eq!(session.engine().unwrap().run(), Verdict::Accepted);
        presented(&mut session).replaces
    };

    assert!(
        run(false).is_empty(),
        "boot_styled_selected without select_lists must emit 0 pairs"
    );
    assert!(
        !run(true).is_empty(),
        "boot_styled_selected with select_lists must emit row pairs"
    );
}

#[test]
fn exact_session_text_accepts_null_empty_utf8_buffer_and_rejects_null_nonempty() {
    let plan = contract::compile(
        "component App:\n  state text = \"a\"\n  action edit(v: string):\n    text = v\n  view:\n    input value=text input=edit aria-label=\"Query\"\n",
    )
    .unwrap();
    let mut session =
        Session::boot::<true>(&plan.encode(), 902, 390., 700., 17., Box::new(Measured)).unwrap();
    let rev1 = presented(&mut session);
    let field = rev1
        .nodes
        .iter()
        .find(|n| n.kind == exact_scene::Kind::Field as u32)
        .expect("input node");
    let target = Target {
        revision: rev1.header.revision,
        node: field.node,
        generation: field.generation,
    };
    let raw = (&mut session as *mut Session).cast::<c_void>();

    // Clearing a field from Swift passes (nil, 0); must succeed and clear state to "".
    assert!(unsafe { exact_session_text(raw, &target, ptr::null(), 0) });
    assert!(unsafe { exact_session_run(raw) });
    let rev2 = presented(&mut session);
    let text_after = rev2
        .texts
        .iter()
        .find(|t| t.node == field.node)
        .map(|t| {
            let start = t.text_offset as usize;
            let end = start + t.text_count as usize;
            std::str::from_utf8(&rev2.utf8[start..end]).unwrap()
        })
        .unwrap_or("");
    assert_eq!(text_after, "");

    // Non-empty length with a null pointer must still be refused loudly.
    assert!(!unsafe { exact_session_text(raw, &target, ptr::null(), 3) });
    let mut err_len = 0;
    let err_ptr = unsafe { exact_session_error(raw, &mut err_len) };
    let err = unsafe { std::str::from_utf8(slice::from_raw_parts(err_ptr, err_len)).unwrap() };
    assert!(
        err.contains("missing UTF-8 bytes"),
        "unexpected error: {err}"
    );

    // Direct read helper must also return Ok("") for (null, 0) and Err for (null, >0).
    assert_eq!(
        unsafe { crate::captured_session::read(ptr::null(), 0) },
        Ok("")
    );
    assert!(unsafe { crate::captured_session::read(ptr::null(), 1) }.is_err());
}

#[test]
fn a_page_table_does_not_require_list_seek() {
    let plan = contract::compile(
        r#"
type Page = { token: string? }
component App:
  resource feed = fetch(cursor) pages cursor: string next p => p.token limit 3 as shape Page
  view:
    text feed.length.toString()
"#,
    )
    .unwrap();
    let mut registry = crate::links::Registry::core();
    registry.select_requests();
    registry.check_session_bytes(&plan.encode()).unwrap();
}

/// The system hands an app URLs in schemes it registers and its web addresses, cold (the first
/// open) and warm. Each opens its location: a triple slash, an authority read as the first
/// segment, any case.
#[test]
fn a_url_in_a_registered_scheme_opens_its_location_cold_and_warm() {
    let source = include_str!("../../apps/web-fixture/routes/app.contract");
    let plan = contract::compile(source).unwrap().encode();
    let mut s =
        Session::boot_inputs::<true, false>(&plan, 5, 390., 700., 17., Box::new(Measured)).unwrap();
    for (url, location) in [
        ("lab:///items/1", "/items/1"),
        ("lab://items/b?q=second", "/items/b?q=second"),
        ("LAB:///about", "/about"),
        ("exact3://items/2", "/items/2"),
        ("exact3-routes://people/ada", "/people/ada"),
    ] {
        assert!(s.open(url), "{url}: {}", s.error);
        assert_eq!(s.engine().unwrap().url(), location, "{url}");
    }
    // The host is no part of a web address's location, and other sites add parameters to one.
    let web = "https://routes.example/items/3?utm_source=mail";
    assert_eq!(strip_app_scheme(web), web);
    assert!(s.open(web), "{}", s.error);
    assert_eq!(s.engine().unwrap().url(), "/items/3");
    assert!(!s.open("lab://items/4?utm_source=mail"));
    assert_eq!(s.engine().unwrap().url(), "/items/3");
}

#[test]
fn list_reveal_wire_keeps_the_row_and_distinguishes_alignment_from_signed_offsets() {
    use exact_core_engine::RevealPosition::{Align, Offset};
    let row = u32::MAX;
    let wire = |position| host_command_wire(HostCommand::Reveal(row, position)).collect::<Vec<_>>();
    assert_eq!(
        wire(Align {
            block: 2,
            inline: 3,
            smooth: false
        }),
        [(30, row)]
    );
    assert_eq!(
        wire(Align {
            block: 2,
            inline: 1,
            smooth: true
        }),
        [(38, row)]
    );
    for offset in [-7f32, 0., 9.5, f32::MAX] {
        let bits = offset.to_bits();
        assert_eq!(wire(Offset(bits)), [(bits ^ f32::INFINITY.to_bits(), row)]);
    }
}

/// LLP 1172.008.001 D2. Only hosts with a wake consumer admit the property.
#[test]
fn the_wake_record_follows_the_committed_result() {
    let plan = contract::compile(
        "component App\n  state on = false\n  action toggle\n    on = !on\n  view\n    button press=toggle wakelock=(on ? \"screen\" : \"none\")\n      text \"Play\"\n",
    )
    .unwrap();
    // These non-product test sessions link the wake reader on AppKit too.
    let mut s =
        Session::boot::<true>(&plan.encode(), 3, 390., 700., 17., Box::new(Measured)).unwrap();
    let read = |session: &Session| {
        let mut record = WakeRecord::default();
        assert!(unsafe { exact_session_wakelock(session, &mut record) });
        record
    };
    let frame = presented(&mut s);
    assert!(!read(&s).held);
    let target = frame
        .nodes
        .iter()
        .find(|n| n.flags & exact_scene::flag::PRESSABLE != 0)
        .unwrap();
    for (held, revision) in [(true, 1), (false, 2)] {
        assert!(s.post(Event::Press { node: target.node }));
        assert!(s.run(), "{}", s.error);
        // The press changes nothing the scene shows, so the take publishes no revision
        // and still reads the committed result.
        assert!(s.take().is_none());
        let record = read(&s);
        assert_eq!((record.held, record.revision), (held, revision));
        assert_eq!(record.incarnation, 1);
    }
}

#[test]
fn a_missing_session_leaves_the_wake_record_untouched() {
    let mut kept = WakeRecord {
        incarnation: 7,
        revision: 7,
        held: true,
    };
    assert!(!unsafe { exact_session_wakelock(ptr::null(), &mut kept) });
    assert_eq!((kept.incarnation, kept.revision, kept.held), (7, 7, true));
}

#[cfg(feature = "ibex-carrier")]
#[test]
fn ibex_live_clock_anchors_at_construction_and_validates_samples() {
    let mut session = hello(1);
    assert!(
        session.clock_origin.is_some(),
        "ibex-carrier session must record clock_origin at construction"
    );
    let backdated = crate::running_ms() - 25.;
    session.clock_origin = Some(backdated);
    let uptime = 250_000_000.;
    let base = session.resolve_uptime_anchor(|| uptime, 0.).unwrap();
    let elapsed = uptime - base;
    let upper = crate::running_ms() - backdated + 5.;
    assert!(
        elapsed >= 25. && elapsed <= upper,
        "anchor must include time since session creation: elapsed={elapsed} upper={upper}"
    );
    // Uncommitted resolve leaves uptime_at_zero unchanged (P13).
    assert_eq!(session.uptime_at_zero(), 0.);
    session.commit_uptime_anchor(base);
    assert_eq!(session.uptime_at_zero(), base);
    // Repeated finite resolve reuses the committed anchor instead of drifting.
    assert_eq!(
        session
            .resolve_uptime_anchor(|| uptime + 50_000., 0.)
            .unwrap(),
        base
    );
    // Non-finite replacements must still fail after commit so active wakes stay intact (P13).
    assert!(session.resolve_uptime_anchor(|| f64::NAN, 0.).is_err());
    assert!(session.resolve_uptime_anchor(|| f64::INFINITY, 0.).is_err());
    assert_eq!(session.uptime_at_zero(), base);

    // Non-finite samples are rejected and leave a fresh session untouched.
    let fresh = hello(2);
    assert!(fresh.resolve_uptime_anchor(|| f64::NAN, 0.).is_err());
    assert!(fresh.resolve_uptime_anchor(|| f64::INFINITY, 0.).is_err());
    assert_eq!(fresh.uptime_at_zero(), 0.);

    // Committed engine time floors elapsed so a late lend never moves time backward.
    let floored = fresh.resolve_uptime_anchor(|| uptime, 5_000.).unwrap();
    assert!(uptime - floored >= 5_000.);
}

#[cfg(not(feature = "ibex-carrier"))]
#[test]
fn a_session_without_ibex_counts_from_the_first_clock_lent() {
    let mut session = hello(3);
    let uptime = 1_209_600_000.;
    let base = session.resolve_uptime_anchor(|| uptime, 0.).unwrap();
    session.commit_uptime_anchor(base);
    assert_eq!((base, session.uptime_at_zero()), (uptime, uptime));
    // A second lend keeps the first clock's zero.
    let later = session.resolve_uptime_anchor(|| uptime + 50., 0.).unwrap();
    assert_eq!(later, base);
}

#[test]
fn orientationlock_commits_late_feedback_and_a_withdrawal_without_a_visual_delta() {
    let plan = contract::compile(
        r#"component App
  state locked = true
  action toggle
    locked = !locked
  view
    button press=toggle orientationlock=(locked ? "current" : "none")
      text "Change"
"#,
    )
    .unwrap();
    let boot = Session::boot::<true>(&plan.encode(), 9, 390., 700., 17., Box::new(Measured));
    if cfg!(exact_host_appkit) {
        assert!(matches!(boot, Err(message) if message.contains("prop.orientationlock")));
        return;
    }
    let mut session = boot.unwrap();
    let sample = |observed| OrientationSample {
        manifest: 13,
        platform: 15,
        natural: 1,
        observed,
    };
    let read = |s: &mut Session, observed| {
        let mut record = OrientationRecord::default();
        assert!(unsafe { exact_session_orientationlock(s, sample(observed), &mut record) });
        record
    };
    let frame = presented(&mut session);
    let node = frame
        .nodes
        .iter()
        .find(|row| row.flags & exact_scene::flag::PRESSABLE != 0)
        .unwrap()
        .node;
    let pending = read(&mut session, 0);
    assert_eq!(pending.mask, 13);
    let locked = read(&mut session, 4);
    assert_eq!(locked.mask, 4);
    assert!(locked.revision > pending.revision);
    assert_eq!(read(&mut session, 8), locked);
    assert!(session.post(Event::Press { node }));
    assert!(session.run());
    assert!(session.take().is_none());
    let withdrawn = read(&mut session, 8);
    assert_eq!(withdrawn.mask, 13);
    assert_eq!(withdrawn.incarnation, locked.incarnation);
    assert_eq!(withdrawn.revision, locked.revision + 1);
    let mut kept = withdrawn;
    assert!(!unsafe { exact_session_orientationlock(ptr::null_mut(), sample(1), &mut kept) });
    assert!(!unsafe { exact_session_orientationlock(&mut session, sample(3), &mut kept) });
    assert_eq!(kept, withdrawn);
}

static BUNDLE: &[u8] = b"immutable plan";

#[no_mangle]
extern "C" fn exact_mac_bundled_plan(count: &mut usize) -> *const u8 {
    *count = BUNDLE.len();
    BUNDLE.as_ptr()
}

#[test]
fn only_the_complete_bundle_can_outlive_a_constructor() {
    let bytes = bundled_plan(BUNDLE).unwrap();
    assert!(core::ptr::eq(bytes, BUNDLE));
    assert!(bundled_plan(&BUNDLE[..BUNDLE.len() - 1]).is_none());
    assert!(bundled_plan(&BUNDLE.to_vec()).is_none());
    assert!(core::ptr::eq(&*BootBytes::from(BUNDLE), BUNDLE));
    for input in [&BUNDLE[..BUNDLE.len() - 1], &BUNDLE.to_vec()] {
        let plan = BootBytes::from(input);
        assert_eq!(&*plan, input);
        assert_ne!(plan.as_ptr(), input.as_ptr());
    }
}

#[cfg(unix)]
#[test]
fn translations_use_the_device_place_without_exact_time() {
    let file = std::path::Path::new(env!("CARGO_MANIFEST_DIR"))
        .join("../semantics/corpus/localized/texts.contract");
    let plan =
        contract::compile_path_source(&file, "component App:\n  view:\n    text t(\"plain\")\n")
            .unwrap();
    let mut session =
        Session::boot::<false>(&plan.encode(), 1, 390., 700., 17., Box::new(Measured)).unwrap();
    let loaded = session.engine().unwrap();
    loaded.engine.set_wall_clock(|facts| {
        core_product::clock_place::apply(facts, ("UTC", "de_DE", 0));
        facts.preferred_languages = vec!["de-DE".into(), "fr-CA".into()];
        Ok((0., 0.))
    });
    loaded.open("/").unwrap();
    assert_eq!(drawn(&presented(&mut session)), "Sans paramètres");
    let engine = &mut session.engine().unwrap().engine;
    engine.set_wall_clock(|facts| {
        core_product::clock_place::apply(facts, ("UTC", "de_DE", 0));
        facts.preferred_languages = vec!["de-DE".into(), "en-US".into()];
        Ok((0., 0.))
    });
    engine.refresh_wall_clock().unwrap();
    assert!(session.run(), "{}", session.error);
    assert_eq!(drawn(&presented(&mut session)), "No placeholders");
}

#[test]
fn staged_workspace_table_uses_the_installed_declaration() {
    let words = include_str!("../../host/macos/tests/words/app.contract");
    let schema = "vocabulary\0café\0cafe\u{301}\0reads\0last\0level";
    let installed = |source: &str, activation, type_select| {
        let bytes = contract::compile(source).unwrap().encode();
        unsafe {
            core_product::exact_mac_table_matches(
                bytes.as_ptr(),
                bytes.len(),
                schema.as_ptr(),
                schema.len(),
                activation,
                type_select,
            )
        }
    };
    assert!(!installed(words, false, true));
    assert!(!installed(words, true, false));
    let plain = words.replace(" -exact-type-select=w.reading", "");
    assert!(installed(&plain, true, false));
    let accepts = |source: &str| installed(source, true, true);
    assert!(!accepts(&words.replace(
        "button press=sort",
        "button dblclick=lock press=sort"
    )));
    assert!(!accepts(&words.replace(
        "button press=sort",
        r#"button -exact-type-select="bad" press=sort"#
    )));
    assert!(accepts(&words.replace("Last Read", "Most Recent")));
    assert!(!accepts(&words.replace("id=\"last\"", "id=\"reads\"")));
    assert!(!accepts(
        &words.replace("id=\"cafe\u{301}\"", "id=\"café\"")
    ));
    assert!(!accepts(&words.replace("id=\"last\"", "id=\"changed\"")));
    assert!(!accepts(
        &words.replace("id=\"last\"", "id=\"last\" colspan=2")
    ));
    let sixth = words
        .replace(
            "                tbody:",
            "                    th id=\"last\":\n                      text \"Extra\"\n                tbody:",
        )
        .replace(
            "text w.last",
            "text w.last\n                      td:\n                        text w.last",
        );
    assert!(!accepts(&sixth));
    assert!(!accepts(&words.replace("vocabulary", "other")));
}

#[test]
fn resident_session_boots_a_split_reader() {
    let plan = contract::compile(include_str!("../../host/linux/tests/split.contract")).unwrap();
    let mut session =
        Session::boot::<true>(&plan.encode(), 1, 667., 375., 17., Box::new(Measured)).unwrap();
    presented(&mut session);
}

#[test]
fn app_intent_returns_the_count_it_presents_once() {
    let mut plan = contract::compile(
        r#"component App:
  state count = 0
  state last = ""
  tool addNote writes additive "Add a note by title." = addNote
    returns count
    fails when count == 2
  action addNote(title: string):
    count = count + 1
    last = title
    haptic("success")
  view:
    main:
      text `${count} ${last}`
"#,
    )
    .unwrap();
    let tool = plan.tools.pop().unwrap();
    let result = tool.returns.unwrap().0;
    let mut session =
        Session::boot::<true>(&plan.encode(), 5, 390., 700., 17., Box::new(Measured)).unwrap();
    presented(&mut session);
    let mut ignored = 0.;
    let mut failed = false;
    assert_eq!(
        unsafe {
            core_product::exact_session_tool(
                &mut session,
                tool.action.0,
                u32::MAX,
                u32::MAX,
                ptr::null(),
                0,
                &mut ignored,
                &mut failed,
            )
        },
        core_product::ToolStatus::Invalid
    );
    assert!(!session.error.is_empty());
    for (n, title) in [(1, "First"), (2, "Été"), (3, "Third")] {
        let mut answer = 0.;
        let mut input = vec![b's'];
        input.extend_from_slice(&(title.len() as u64).to_le_bytes());
        input.extend_from_slice(title.as_bytes());
        assert_eq!(
            unsafe {
                core_product::exact_session_tool(
                    &mut session,
                    tool.action.0,
                    result,
                    tool.fails.unwrap().0,
                    input.as_ptr(),
                    input.len(),
                    &mut answer,
                    &mut failed,
                )
            },
            core_product::ToolStatus::Accepted
        );
        assert_eq!(failed, n == 2);
        assert!(session.error.is_empty());
        session
            .engine()
            .unwrap()
            .engine
            .take_haptics(|_| panic!("tool played a haptic"));
        assert_eq!(answer, n as f64);
        assert_eq!(drawn(&presented(&mut session)), format!("{n} {title}"));
    }
}

#[cfg(exact_inset_clip)]
#[test]
fn inset_clip_reaches_the_snapshot_reader() {
    let plan = contract::compile(
        r#"component App:
  view:
    column:
      text "Today" clip-path="inset(2px 10% 3 4)"
      button "Next" clip-path="inset(50%)"
      button "Previous" appearance="none" clip-path="inset(50%)"
      text "Clear" clip-path="none"
"#,
    )
    .unwrap();
    let host = exact_core_engine::HostInputs {
        viewport: Viewport {
            width: 390.,
            height: 700.,
            font: 17.,
        },
        platform: Box::new(StyledFixed),
        column: exact_core_plan::StyleColumn::Ios,
    };
    let mut links = exact_core_link::dynamic(host.column);
    links.native = Some(&exact_core_plan::native_tables::NativeTables::UIKIT_TEST);
    let mut engine = exact_core_engine::CoreEngine::selected(&plan, 1, host, links).unwrap();
    engine.open("/").unwrap();
    let revision = engine.take_revision().unwrap().unwrap();
    let mut held = snapshot::Held::default();
    let raw = (&mut held as *mut snapshot::Held).cast();
    assert!(unsafe { exact_snapshot_apply(raw, (&revision as *const Revision).cast()) });
    let clips: Vec<_> = revision
        .nodes
        .iter()
        .filter_map(|node| {
            let row = unsafe { inset_clip::exact_snapshot_inset_clip(raw, node.node).as_ref() }?;
            Some(([row.top, row.right, row.bottom, row.left], row.percent))
        })
        .collect();
    assert_eq!(
        clips,
        [([2., 10., 3., 4.], 2), ([50.; 4], 15), ([50.; 4], 15)]
    );
}
