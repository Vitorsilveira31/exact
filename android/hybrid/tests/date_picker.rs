use exact_android::{FixedMeasure, Session};
use exact_engine_api::{SafeAreaInsets, DEFAULT_VIEWPORT};

#[cfg(all(exact_native, exact_date_input))]
mod wire;

fn boot() -> Result<Session, String> {
    let plan = contract::compile(
        r#"component App:
  state day = "2026-04-12"
  state language = "en"
  state earliest = "2026-01-01"
  state log = ""
  state clock = "12:30"
  state at = ""
  state opens = "2027-01-08T23:30"
  action edit(v: string):
    day = v
    log = "input " + v
  action commit(v: string):
    log = log + " change " + v
  action setClock(v: string):
    clock = v
  action setAt(v: string):
    at = v
  action moveStart:
    earliest = "2027-01-01"
    opens = ""
  action french:
    language = "fr"
  view:
    column lang=language:
      input type="date" value=day min=earliest max="2027-12-31" input=edit change=commit aria-label="Date" testId="date"
      input type="time" value=clock min="09:00" max="17:00" step="900" input=setClock aria-label="Time" testId="time"
      input type="datetime-local" value=at min=opens max="2027-01-09T01:00" change=setAt aria-label="At" testId="at"
      input type="date" value=day disabled=true change=commit aria-label="Disabled" testId="disabled"
      input type="date" value=day readonly=true change=commit aria-label="Readonly" testId="readonly"
      button "Move start" press=moveStart testId="move"
      button "French" press=french testId="french"
      text log testId="log"
"#,
    )
    .unwrap();
    Session::boot(
        &plan.encode(),
        1,
        DEFAULT_VIEWPORT,
        SafeAreaInsets::default(),
        FixedMeasure,
    )
}

#[test]
fn a_date_step_the_calendar_cannot_keep_is_refused_by_name() {
    for (attrs, refused) in [
        (r#"type="date" min="2026-12-07" step="7""#, true),
        (r#"type="date" min="2026-12-07" step=gap"#, true),
        (r#"type="date" step=(gap == "1" ? "1" : "7")"#, true),
        (r#"type="date" min="2026-12-07" max="2027-12-31""#, false),
        (r#"type="date" step="1""#, false),
        (r#"type="time" min="09:00" step="900""#, false),
        (r#"type="time" step=gap"#, false),
        (r#"type="datetime-local" step="900""#, false),
    ] {
        let plan = contract::compile(&format!(
            "component App:\n  state gap = \"1\"\n  action widen:\n    gap = \"7\"\n  view:\n    column:\n      input {attrs} aria-label=\"At\"\n      button \"Widen\" press=widen\n"
        ))
        .unwrap();
        let found: Vec<_> = exact_core_link::android_presenter_refusals(&plan)
            .map(|r| (r.key, r.message, r.repair))
            .collect();
        let expected = refused.then(|| {
            (
                "host.android.date-step".to_owned(),
                "Android date inputs offer every day, so they cannot keep a step of days."
                    .to_owned(),
                "Remove `step`. Check the chosen day in the action, or offer the days in a `select`."
                    .to_owned(),
            )
        });
        assert_eq!(found, Vec::from_iter(expected), "{attrs}");
    }
}

#[cfg(not(all(exact_native, exact_date_input)))]
#[test]
fn an_unlinked_picker_is_refused_before_mount() {
    let error = boot().err().expect("unlinked date picker");
    assert!(error.contains("exact_date_input"), "{error}");
}

#[cfg(all(exact_native, exact_date_input))]
#[test]
fn date_button_publishes_values_bounds_colours_and_ordered_events() {
    let mut session = boot().unwrap();
    let mut scene = wire::Mirror::default();
    scene.apply(&session.take_and_acknowledge_delta().unwrap());
    let date = scene.by_test_id("date").unwrap();
    let disabled = scene.by_test_id("disabled").unwrap();
    let readonly = scene.by_test_id("readonly").unwrap();
    let log = scene.by_test_id("log").unwrap();
    assert_eq!(scene.nodes[&date].text, "2026-04-12");
    assert_eq!(scene.nodes[&date].label, "Date");
    assert_eq!(scene.nodes[&date].picker, Some((2, 20454, 21183)));
    assert_eq!(scene.nodes[&readonly].picker, Some((2, i32::MIN, i32::MIN)));
    assert_ne!(scene.nodes[&disabled].flags & wire::DISABLED, 0);
    assert_ne!(
        scene.nodes[&readonly].flags & exact_scene::flag::FIELDREADONLY,
        0
    );
    {
        let node = &scene.nodes[&date];
        assert_eq!(node.kind, 3);
        assert_ne!(node.flags & wire::PRESSABLE, 0);
        assert!(node.has_text_color && node.field_hints.is_none());
        assert_eq!((node.text_color, node.background), (0xff0f172a, 0xfff1f5f9));
    }
    assert!(session.set_dark(true));
    scene.apply(&session.take_and_acknowledge_delta().unwrap());
    {
        let node = &scene.nodes[&date];
        assert!(node.has_text_color);
        assert_eq!((node.text_color, node.background), (0xfff8fafc, 0xff1e293b));
    }

    if cfg!(exact_android_canvas) {
        // Android replaces the raw value with its localized caption after each read.
        let button = scene.nodes.get_mut(&date).unwrap();
        button.text = "Apr 12, 2026".into();
        button.picker = None;
        let french = scene.by_test_id("french").unwrap();
        assert!(session.press(scene.revision, french, scene.nodes[&french].generation, 1));
        scene.apply(&session.take_and_acknowledge_delta().unwrap());
        let button = &scene.nodes[&date];
        assert_eq!(button.language, "fr");
        assert_eq!(button.text, "2026-04-12");
        assert_eq!(button.picker, Some((2, 20454, 21183)));
    }
    let moved = scene.by_test_id("move").unwrap();
    assert!(session.press(scene.revision, moved, scene.nodes[&moved].generation, 1));
    scene.apply(&session.take_and_acknowledge_delta().unwrap());
    assert_eq!(scene.nodes[&date].picker, Some((2, 20819, 21183)));
    assert_eq!(scene.nodes[&date].text, "2026-04-12");

    let rev = scene.revision;
    let generation = scene.nodes[&date].generation;
    let value = "2027-04-14";
    for id in [readonly, disabled] {
        let gen = scene.nodes[&id].generation;
        assert!(!session.text(rev, id, gen, value.into(), 2));
    }
    for bad in ["2027-02-29", "2026-12-31", "2028-01-01"] {
        assert!(!session.text(rev, date, generation, bad.into(), 3));
    }
    assert!(!session.text(rev, date, generation + 1, value.into(), 4));
    assert!(session.text(rev, date, generation, value.into(), 5));
    while let Some(delta) = session.take_and_acknowledge_delta() {
        scene.apply(&delta);
    }
    assert_eq!(scene.nodes[&date].text, value);
    assert_eq!(scene.nodes[&log].text, "input 2027-04-14 change 2027-04-14");
    assert_eq!(scene.nodes[&date].picker, Some((2, 20819, 21183)));
}

#[cfg(all(exact_native, exact_date_input))]
#[test]
fn time_buttons_publish_their_limits_and_take_only_an_allowed_time() {
    let mut session = boot().unwrap();
    let mut scene = wire::Mirror::default();
    scene.apply(&session.take_and_acknowledge_delta().unwrap());
    let time = scene.by_test_id("time").unwrap();
    let at = scene.by_test_id("at").unwrap();
    let day = 20826 * 1440;
    let bounds = [day + 1410, day + 1500];
    assert_eq!(scene.nodes[&time].text, "12:30");
    assert_eq!(scene.nodes[&time].time, Some((false, [540, 1020], 15)));
    assert_eq!(scene.nodes[&at].time, Some((true, bounds, 0)));
    for id in [time, at] {
        let node = &scene.nodes[&id];
        assert_eq!((node.kind, node.picker), (3, None));
        assert_ne!(node.flags & wire::PRESSABLE, 0);
    }

    let revision = scene.revision;
    for (id, bad, good) in [
        (time, ["08:45", "12:40"], "12:45"),
        (
            at,
            ["2027-01-08T00:30", "2027-01-09T01:01"],
            "2027-01-09T00:30",
        ),
    ] {
        let generation = scene.nodes[&id].generation;
        for text in bad {
            assert!(!session.text(revision, id, generation, text.into(), 1));
        }
        assert!(session.text(revision, id, generation, good.into(), 2));
        while let Some(delta) = session.take_and_acknowledge_delta() {
            scene.apply(&delta);
        }
        assert_eq!(scene.nodes[&id].text, good);
    }

    let moved = scene.by_test_id("move").unwrap();
    assert!(session.press(scene.revision, moved, scene.nodes[&moved].generation, 3));
    scene.apply(&session.take_and_acknowledge_delta().unwrap());
    assert_eq!(
        scene.nodes[&at].time,
        Some((true, [i64::MIN, bounds[1]], 0))
    );
}

#[cfg(all(exact_native, exact_date_input, exact_dynamic_colours))]
#[test]
fn picker_ink_and_surface_follow_the_current_palette_together() {
    use exact_android::dynamic_colours::{MaterialRole, DYNAMIC_PALETTE_WORDS, DYNAMIC_ROLE_COUNT};

    let mut session = boot().unwrap();
    let mut scene = wire::Mirror::default();
    let mut palette = [0; DYNAMIC_PALETTE_WORDS];
    let schemes = [(0xff231122u32, 0xfffff0ffu32), (0xffffeeee, 0xff241124)];
    for (i, (ink, surface)) in schemes.into_iter().enumerate() {
        let start = i * DYNAMIC_ROLE_COUNT;
        palette[start + MaterialRole::OnSurface as usize] = ink as i32;
        palette[start + MaterialRole::SurfaceContainerHighest as usize] = surface as i32;
    }
    session.set_dynamic_palette(&palette).unwrap();
    for (i, pair) in schemes.into_iter().enumerate() {
        session.set_dark(i == 1);
        scene.apply(&session.take_and_acknowledge_delta().unwrap());
        let date = &scene.nodes[&scene.by_test_id("date").unwrap()];
        assert_eq!((date.text_color, date.background), pair);
    }
}
