use crate::{window::AndroidApp, BootInputs, FixedMeasure, Session};
use exact_engine_api::Viewport;
use exact_scene::flag;

const APP: &str = r##"
component App
  state scheme = "light"
  action pick(next: string)
    scheme = next
    setScheme(next)
  action dark
    setScheme("dark")
  view
    column background-color="light-dark(#ffffff, #000000)"
      button press=dark
        text "Dark"
      button press=pick("dark")
        text "Pick dark"
      button press=pick("light")
        text "Pick light"
      button press=pick("system")
        text "Pick system"
      text scheme color="light-dark(#111111, #eeeeee)"
"##;
const DARK: usize = 0;
const PICK_DARK: usize = 1;
const PICK_LIGHT: usize = 2;
const PICK_SYSTEM: usize = 3;

fn app() -> AndroidApp {
    compile(APP)
}

fn compile(source: &str) -> AndroidApp {
    AndroidApp::from_bytes(&contract::compile(source).unwrap().encode()).unwrap()
}

fn open(app: &AndroidApp, id: u64, wake: impl Fn() + Send + Sync + 'static) -> Session {
    open_in(app, id, false, wake)
}

fn open_in(
    app: &AndroidApp,
    id: u64,
    dark: bool,
    wake: impl Fn() + Send + Sync + 'static,
) -> Session {
    let viewport = Viewport {
        width: 390.,
        height: 844.,
        font: 16.,
    };
    let inputs = BootInputs {
        dark,
        ..Default::default()
    };
    Session::new_in_app_with_hook(
        app,
        id,
        id == 1,
        false,
        "/",
        None,
        inputs,
        viewport,
        Default::default(),
        FixedMeasure,
        wake,
        |_| Ok(()),
    )
    .unwrap()
}

fn press(session: &mut Session, button: usize) {
    let snapshot = session.snapshot();
    let node = snapshot
        .all_reading_order()
        .into_iter()
        .filter_map(|id| snapshot.item(id))
        .filter(|item| item.node.flags & flag::PRESSABLE != 0)
        .nth(button)
        .unwrap()
        .node;
    assert!(session.press(
        session.snapshot().header.revision,
        node.node,
        node.generation,
        0
    ));
}

/// The bytes after the revision header, which hold every colour of a whole delta.
fn colours(session: &mut Session) -> Option<Vec<u8>> {
    let delta = session.take_and_acknowledge_delta()?;
    assert_eq!(delta[12], 1, "a scheme change repaints the whole scene");
    Some(delta[13..].to_vec())
}

#[test]
fn set_scheme_overrides_the_system_until_the_app_returns_to_it() {
    let app = app();
    let mut session = open(&app, 1, || {});
    let light = colours(&mut session).unwrap();
    assert_eq!(session.take_scheme(), Some(false));
    assert_eq!(session.take_scheme(), None);

    // No state changes here, so the command alone must repaint.
    press(&mut session, DARK);
    let dark = colours(&mut session).expect("setScheme(\"dark\") repaints");
    assert_ne!(light, dark);
    assert_eq!(session.take_scheme(), Some(true));

    // The system may change under the override without showing through.
    for system in [true, false, true] {
        assert!(session.set_dark(system));
        assert!(!session.set_dark(system));
        assert!(session.take_and_acknowledge_delta().is_none());
        assert_eq!(session.take_scheme(), None);
    }

    // State and scheme change in one delta.
    press(&mut session, PICK_LIGHT);
    assert_eq!(colours(&mut session).unwrap(), light);
    assert_eq!(session.take_scheme(), Some(false));
    assert!(session.take_and_acknowledge_delta().is_none());

    press(&mut session, PICK_SYSTEM);
    colours(&mut session).unwrap();
    assert_eq!(session.take_scheme(), Some(true), "the system is dark now");
    assert!(session.set_dark(false));
    colours(&mut session).unwrap();
    assert_eq!(session.take_scheme(), Some(false));
}

#[test]
fn a_task_may_set_the_scheme_without_changing_the_scene() {
    let app = compile(&APP.replace(
        "  view\n",
        "  task later mount\n    after(50, dark)\n  view\n",
    ));
    let mut session = open(&app, 1, || {});
    session.set_test_clock_ms(0.);
    let light = colours(&mut session).unwrap();
    session.take_scheme();

    let due = session.next_deadline().unwrap();
    session.set_test_clock_ms(50.);
    assert_eq!(
        session.wake_deadline(due.token, 50),
        crate::WakeOutcome::Ran
    );
    let dark = colours(&mut session).expect("the task's setScheme repaints");
    assert_ne!(light, dark);
    assert_eq!(session.take_scheme(), Some(true));
}

#[test]
fn a_scheme_chosen_during_a_flight_waits_for_the_next_delta() {
    let app = app();
    let mut session = open(&app, 1, || {});
    colours(&mut session).unwrap();
    session.take_scheme();
    press(&mut session, PICK_DARK);
    session.take_delta().unwrap();
    assert_eq!(session.take_scheme(), Some(true));

    app.app.set_app_scheme(2, 1);
    assert!(session.take_delta().is_none());
    assert_eq!(session.take_scheme(), None, "the delta in flight is dark");
    assert!(session.acknowledge_in_flight());
    colours(&mut session).unwrap();
    assert_eq!(session.take_scheme(), Some(false));

    // The system's scheme waits in the same way.
    press(&mut session, PICK_SYSTEM);
    session.take_delta().unwrap();
    assert!(session.set_dark(true));
    assert_eq!(session.take_scheme(), None, "the delta in flight is light");
    assert!(session.acknowledge_in_flight());
    colours(&mut session).unwrap();
    assert_eq!(session.take_scheme(), Some(true));
}

#[test]
fn a_viewport_reader_keeps_reading_the_system_scheme() {
    let app = compile(&APP
        .replace(
            "component App\n",
            "type Media = { prefersColorScheme: string }\ncomponent App\n  resource vp = exactViewport() as shape Media\n",
        )
        .replace("text scheme color", "text `system ${vp.prefersColorScheme}` color"));
    let mut session = open(&app, 1, || {});
    let light = colours(&mut session).unwrap();
    assert_eq!(session.take_scheme(), Some(false));
    let reads = |bytes: &[u8], system: &str| {
        let text = format!("system {system}");
        bytes.windows(text.len()).any(|w| w == text.as_bytes())
    };
    assert!(reads(&light, "light"));

    press(&mut session, DARK);
    let dark = colours(&mut session).unwrap();
    assert!(reads(&dark, "light"));
    assert_eq!(session.take_scheme(), Some(true));

    // Only the text changes, because the app still draws in dark.
    assert!(session.set_dark(true));
    let delta = session.take_and_acknowledge_delta().unwrap();
    assert!(reads(&delta, "dark"));
    assert_eq!(delta[12], 0, "nothing is recoloured");
    assert_eq!(session.take_scheme(), None);

    press(&mut session, PICK_SYSTEM);
    assert_eq!(session.take_and_acknowledge_delta(), None);
    assert!(session.set_dark(false));
    assert_eq!(colours(&mut session).unwrap(), light);
    assert_eq!(session.take_scheme(), Some(false));
}

#[test]
fn a_window_opened_in_the_dark_follows_the_system_from_there() {
    let app = app();
    let mut light = open(&app, 1, || {});
    let mut dark = open_in(&app, 2, true, || {});
    let light = colours(&mut light).unwrap();
    let night = colours(&mut dark).unwrap();
    assert_ne!(light, night);
    assert_eq!(dark.take_scheme(), Some(true));
    assert!(!dark.set_dark(true));

    press(&mut dark, PICK_LIGHT);
    let picked = colours(&mut dark).unwrap();
    assert_eq!(dark.take_scheme(), Some(false));
    press(&mut dark, PICK_SYSTEM);
    assert_ne!(colours(&mut dark).unwrap(), picked);
    assert_eq!(dark.take_scheme(), Some(true));
}

#[test]
fn every_window_of_the_app_draws_in_the_chosen_scheme() {
    use std::sync::atomic::{AtomicUsize, Ordering};
    use std::sync::Arc;
    let app = app();
    let wakes = Arc::new(AtomicUsize::new(0));
    let woken = wakes.clone();
    let mut first = open(&app, 1, || {});
    let mut second = open(&app, 2, move || {
        woken.fetch_add(1, Ordering::SeqCst);
    });
    let light = colours(&mut first).unwrap();
    assert_eq!(colours(&mut second).unwrap(), light);

    press(&mut first, DARK);
    let dark = colours(&mut first).unwrap();
    assert_eq!(wakes.load(Ordering::SeqCst), 1);
    assert_eq!(colours(&mut second).unwrap(), dark);
    assert_eq!(second.take_scheme(), Some(true));

    // A window opened later starts in the chosen scheme.
    let mut third = open(&app, 3, || {});
    assert_eq!(colours(&mut third).unwrap(), dark);
    assert_eq!(third.take_scheme(), Some(true));
}

#[test]
#[cfg(exact_dynamic_colours)]
fn a_new_palette_repaints_the_scene_and_does_not_repeat_the_scheme() {
    let app = app();
    let mut session = open(&app, 1, || {});
    assert!(session.take_delta().is_some());
    session.take_scheme();

    // The host keeps the palette back while a revision is pending.
    assert!(session.set_dynamic_palette(&[-1; 24]).unwrap());
    assert!(
        session.take_delta().is_none(),
        "the first scene is in flight"
    );
    assert!(session.has_pending_revision());
    assert!(session.acknowledge_in_flight());
    assert!(session.has_pending_revision());

    colours(&mut session).unwrap();
    assert_eq!(session.take_scheme(), None);
    assert!(!session.has_pending_revision());
}

/// Two canvases that pass a token, a CSS pair and a role. The second is in a dark box.
#[cfg(all(exact_android_canvas, exact_scene_admission, exact_dynamic_colours))]
const BOARDS: &str = r##"
component App
  state on = false
  action dark
    setScheme("dark")
  action flip
    on = !on
  view
    column
      button press=dark
        text "Dark"
      button press=flip
        text "Flip"
      canvas surface=board(a=color("surface.board"), on=on, b=color("light-dark(#ffffff, #00000080)")) width=20 height=20
      column color-scheme="dark"
        canvas surface=board(a=color("surface.board"), on=on, b=color("-exact-label")) width=20 height=20
"##;

/// An app whose `app.forma` has the one token.
#[cfg(all(exact_android_canvas, exact_scene_admission, exact_dynamic_colours))]
fn designed(token: &str, source: &str) -> AndroidApp {
    AndroidApp::from_bytes(&compile_with(token, source).encode()).unwrap()
}

#[cfg(all(exact_native, exact_scene_admission))]
fn compile_with(token: &str, source: &str) -> exact_plan::Plan {
    let dir = tempfile::tempdir().unwrap();
    let design = format!("forma t\n\ntheme\n  {token}\n");
    std::fs::write(dir.path().join("app.forma"), design).unwrap();
    std::fs::write(dir.path().join("app.contract"), source).unwrap();
    contract::compile_path(&dir.path().join("app.contract")).unwrap()
}

/// The colours in the arguments of each canvas, in the order of the page.
#[cfg(all(exact_native, exact_scene_admission, exact_dynamic_colours))]
fn passed(rows: &[u8]) -> Vec<[u8; 4]> {
    let kind = [&5u32.to_le_bytes()[..], b"color", &4u32.to_le_bytes()].concat();
    let found = rows
        .windows(kind.len() + 4)
        .filter(|w| w.starts_with(&kind));
    found.map(|w| w[kind.len()..].try_into().unwrap()).collect()
}

#[test]
#[cfg(all(exact_android_canvas, exact_scene_admission, exact_dynamic_colours))]
fn a_surface_gets_the_colours_of_its_place_and_each_change_once() {
    let app = designed("surface.board = light-dark(#fafafa, #102030)", BOARDS);
    let mut session = open(&app, 1, || {});

    // A canvas has no place, and so no colour, before the host has the scene.
    assert_eq!(session.take_shown_surfaces(), None);
    session.take_and_acknowledge_delta().unwrap();
    let light = passed(&session.take_shown_surfaces().unwrap());
    let night = [0x10, 0x20, 0x30, 255];
    assert_eq!(light[..3], [[250, 250, 250, 255], [255; 4], night]);
    assert_eq!(session.take_shown_surfaces(), None);

    press(&mut session, 0);
    session.take_and_acknowledge_delta().unwrap();
    let dark = passed(&session.take_shown_surfaces().unwrap());
    assert_eq!(dark[..2], [night, [0, 0, 0, 128]]);
    assert_eq!(dark[2..], light[2..], "the dark box keeps its scheme");
    assert_eq!(session.take_shown_surfaces(), None);

    // Another argument keeps the colours.
    press(&mut session, 1);
    session.take_and_acknowledge_delta();
    assert_eq!(passed(&session.take_shown_surfaces().unwrap()), dark);

    // The role is the palette's, as in the text and the boxes beside it.
    #[cfg(exact_dynamic_colours)]
    {
        let words = [0xff12_3456_u32 as i32; 24];
        assert!(session.set_dynamic_palette(&words).unwrap());
        session.take_and_acknowledge_delta();
        let palette = passed(&session.take_shown_surfaces().unwrap());
        assert_eq!(palette[3], [0x12, 0x34, 0x56, 255]);
        assert_eq!(palette[..3], dark[..3]);
    }
}

#[test]
#[cfg(all(exact_android_canvas, exact_scene_admission, exact_dynamic_colours))]
fn a_surface_gets_a_token_outside_srgb_and_the_designs_colour_for_a_role() {
    for (token, colour, light, dark) in [
        (
            "board = light-dark(#fafafa, oklch(0.3 0.04 250))",
            "board",
            [0xfa, 0xfa, 0xfa, 255],
            [0x1e, 0x2f, 0x41, 255],
        ),
        (
            "board = color(display-p3 1 0 0 / 50%)",
            "board",
            [255, 0, 0, 128],
            [255, 0, 0, 128],
        ),
        (
            "label = #123456",
            "-exact-label",
            [0x12, 0x34, 0x56, 255],
            [0x12, 0x34, 0x56, 255],
        ),
    ] {
        let source = format!("component App\n  view\n    column\n      canvas surface=board(a=color(\"{colour}\")) width=20 height=20\n      column color-scheme=\"dark\"\n        canvas surface=board(a=color(\"{colour}\")) width=20 height=20\n");
        let mut session = open(&designed(token, &source), 1, || {});
        session.take_and_acknowledge_delta().unwrap();
        let rows = session.take_shown_surfaces().unwrap_or_default();
        assert_eq!(passed(&rows), [light, dark], "{token}");
    }
}

/// What the scene draws for `background-color="AccentColor"` with the plan's design.
#[cfg(all(exact_native, exact_scene_admission, exact_dynamic_colours))]
fn accent_of_a_box(plan: &exact_plan::Plan, dark: bool) -> [u8; 4] {
    use exact_core_plan::{paint::PaintValue, vocab::StyleId, BindingKey, Declaration};
    let mut bindings = plan.bindings.iter();
    let binding = bindings
        .find(|b| b.is_style(StyleId::BackgroundColor))
        .unwrap();
    let value = exact_plan::Value::str("AccentColor");
    match exact_core_link::parse_style(plan, &binding, &value) {
        Some(Declaration::Paint(op)) => match op.value {
            PaintValue::Pair(pair) => pair[usize::from(dark)].to_be_bytes(),
            other => panic!("{other:?}"),
        },
        other => panic!("{other:?}"),
    }
}

#[test]
#[cfg(all(exact_native, exact_scene_admission, exact_dynamic_colours))]
fn a_surface_gets_the_nearest_accent_then_the_designs_then_the_systems() {
    const RED: [u8; 4] = [255, 0, 0, 255];
    let page = |colour: &str| {
        let canvas = format!("canvas surface=board(a=color(\"{colour}\")) width=9 height=9");
        format!(
            r##"component App
  view
    column background-color="AccentColor"
      {canvas}
      column color-scheme="dark"
        {canvas}
      column accent-color="#ff0000"
        {canvas}
        column accent-color="auto"
          {canvas}
"##
        )
    };
    let mut session = open(&compile(&page("AccentColor")), 1, || {});
    session
        .set_dynamic_palette(&[0xff12_3456_u32 as i32; 24])
        .unwrap();
    session.take_and_acknowledge_delta().unwrap();
    let system = [0x12, 0x34, 0x56, 255];
    let shown = passed(&session.take_shown_surfaces().unwrap());
    assert_eq!(shown, [system, system, RED, system]);

    // Android opens no plan whose design gives a role a colour outside hex, so the page above asks
    // for each design's colour, and only a hex one has a box to compare.
    let mut nodes = Vec::new();
    let every = |node, _: &str| {
        nodes.push(node);
        Some([0; 4])
    };
    session.engine.shown_surfaces_with(every);
    for (own, light, dark) in [
        ("#0055cc", [0, 0x55, 0xcc, 255], [0, 0x55, 0xcc, 255]),
        (
            "oklch(0.6 0.15 250)",
            [0x27, 0x84, 0xd5, 255],
            [0x27, 0x84, 0xd5, 255],
        ),
        (
            "light-dark(#0055cc, oklch(0.7 0.15 250))",
            [0, 0x55, 0xcc, 255],
            [0x4b, 0xa3, 0xf7, 255],
        ),
    ] {
        // The design's token is the design's colour, which no `accent-color` changes.
        for (colour, near) in [("AccentColor", RED), ("board", light)] {
            let design = format!("AccentColor = {own}\n  board = AccentColor");
            let plan = compile_with(&design, &page(colour));
            let text = exact_core_plan::surface_colour(&plan, exact_plan::SurfaceArgsId(0));
            let given = nodes
                .iter()
                .map(|&node| session.colour_at(&plan, node, text.unwrap()).unwrap());
            let given: Vec<_> = given.collect();
            assert_eq!(given, [light, dark, near, light], "{own} {colour}");
            if own.starts_with('#') {
                let boxes = [false, true].map(|dark| accent_of_a_box(&plan, dark));
                assert_eq!(boxes, [light, dark], "{own}");
            }
        }
    }
}
