//! Arguments and input to a mounted surface and messages from it, by a session (LLP 1009).
use exact_apple_world::{surface, AppleWindow, Sides, WorldRow, WorldSession};
use exact_game_host::ViewFacts;
use exact_gpu_surface::{
    Arg, Args, Cx, Font, Glyphs, Gpu, Input, Next, Phase, Pipeline, Pointer, Refusal, Rows,
    Surface, View, Wheel,
};
use std::sync::{Arc, Mutex};
use std::time::{Duration, Instant};

/// Sends each size that it hears, and ends at 0.
struct Echo;
impl Surface for Echo {
    const ARGS: &'static [Arg] = &[Arg::number("size")];
    const PIPELINES: &'static [Pipeline] = &[];
    fn new(_cx: &mut Cx) -> Result<Self, Refusal> {
        Ok(Self)
    }
    fn device(&mut self, _gpu: &mut Gpu<'_>) -> Result<(), Refusal> {
        Ok(())
    }
    fn args(&mut self, args: &Args, cx: &mut Cx) -> Result<(), Refusal> {
        let size = args.number("size")?;
        cx.send(size.to_string())?;
        match size {
            0.0 => Err("no room".into()),
            _ => Ok(()),
        }
    }
    fn draw(&mut self, view: &View, gpu: &mut Gpu<'_>) -> Result<Next, Refusal> {
        if view.read {
            gpu.describe(Rows {
                text: "📁abc".into(),
                selected: Some(4..7),
                height: 10.0,
                top: -1.5,
            });
        }
        Ok(Next::Rest)
    }
}

const ROW: WorldRow = WorldRow {
    surface: "echo",
    make: |_args, _kept, _at, sides| surface::make::<Echo>("echo", sides),
    saves: false,
};

/// Keeps the frame thread of an [`Ear`] busy.
static BUSY: Mutex<()> = Mutex::new(());

/// Sends what it hears.
struct Ear;
impl Surface for Ear {
    const PIPELINES: &'static [Pipeline] = &[];
    fn new(_cx: &mut Cx) -> Result<Self, Refusal> {
        Ok(Self)
    }
    fn device(&mut self, _gpu: &mut Gpu<'_>) -> Result<(), Refusal> {
        Ok(())
    }
    fn input(&mut self, input: Input<'_>, cx: &mut Cx) {
        let heard = match input {
            Input::Pointer(pointer) => format!("{:?}", pointer.phase),
            Input::Wheel(wheel) => format!("wheel {}", wheel.delta[1]),
            Input::Key(key) => key.code.into(),
            _ => "busy".into(),
        };
        cx.send(heard).unwrap();
        if matches!(input, Input::Message(_)) {
            drop(BUSY.lock());
        }
    }
    fn draw(&mut self, _view: &View, _gpu: &mut Gpu<'_>) -> Result<Next, Refusal> {
        Ok(Next::Rest)
    }
}

const EAR: WorldRow = WorldRow {
    surface: "ear",
    make: |_args, _kept, _at, sides| surface::make::<Ear>("ear", sides),
    saves: false,
};

/// Sends the pixels of an "a" in the app's font.
#[cfg(target_vendor = "apple")]
struct Letter;
#[cfg(target_vendor = "apple")]
impl Surface for Letter {
    const PIPELINES: &'static [Pipeline] = &[];
    fn new(cx: &mut Cx) -> Result<Self, Refusal> {
        let font = Font {
            family: "Term",
            weight: 400,
            italic: false,
            size: 16.0,
        };
        let drawn = cx.glyphs().rasterize("a", &font);
        cx.send(format!("{drawn:?}"))?;
        Ok(Self)
    }
    fn device(&mut self, _gpu: &mut Gpu<'_>) -> Result<(), Refusal> {
        Ok(())
    }
    fn draw(&mut self, _view: &View, _gpu: &mut Gpu<'_>) -> Result<Next, Refusal> {
        Ok(Next::Rest)
    }
}

#[cfg(target_vendor = "apple")]
#[test]
fn a_surface_draws_in_the_font_that_the_app_declares() {
    fn row<const DECLARED: bool>() -> String {
        const FACES: &[surface::Face] = &[surface::Face {
            family: "Term",
            source: concat!(
                env!("CARGO_MANIFEST_DIR"),
                "/../../layout/corpus/data/flow-square.ttf"
            ),
            weights: [400; 2],
            italic: false,
        }];
        let session = mounted(&WorldRow {
            surface: "letter",
            make: |_args, _kept, _at, mut sides| {
                sides.fonts = if DECLARED { FACES } else { &[] };
                surface::make::<Letter>("letter", sides)
            },
            saves: false,
        });
        wait("letter", || session.take_message())
    }
    let mut own = exact_game_os_text::SystemGlyphs::new(&[]);
    let font = Font {
        family: "system-ui",
        weight: 400,
        italic: false,
        size: 16.0,
    };
    let system = format!("{:?}", own.rasterize("a", &font));
    assert_eq!(row::<false>(), system);
    assert_ne!(row::<true>(), system);
}

fn mounted(row: &WorldRow) -> WorldSession {
    let facts = ViewFacts {
        points: [8.0; 2],
        scale: 1.0,
        safe: [0.0; 4],
    };
    let sides = Sides::new(Arc::new(|| {}));
    WorldSession::start_row_with(row, AppleWindow::Headless, facts, sides, None).unwrap()
}
/// Passes `size` as an engine writes it.
fn pass(session: &WorldSession, size: f64) {
    let mut bytes = vec![];
    for field in [&b"size"[..], b"number", &size.to_le_bytes()] {
        bytes.extend((field.len() as u32).to_le_bytes());
        bytes.extend(field);
    }
    session.set_args(&bytes);
}
/// Turns the wheel by `y` points.
fn roll(session: &WorldSession, y: f32) {
    session.gesture(Input::Wheel(Wheel {
        at: [1.0; 2],
        delta: [0.0, y],
        precise: true,
        phase: None,
        momentum: false,
    }));
}
fn wait<T>(what: &str, mut found: impl FnMut() -> Option<T>) -> T {
    let end = Instant::now() + Duration::from_secs(10);
    loop {
        if let Some(found) = found() {
            return found;
        }
        assert!(Instant::now() < end, "no {what} in 10 s");
        std::thread::sleep(Duration::from_millis(1));
    }
}

#[test]
fn arguments_that_did_not_change_are_not_passed_again() {
    let session = mounted(&ROW);
    for (size, sent) in [(1.0, "1"), (2.0, "2")] {
        pass(&session, size);
        assert_eq!(wait("message", || session.take_message()), sent);
        pass(&session, size);
    }
    assert_eq!(session.refusal(), None);
}

#[test]
fn two_surfaces_of_one_name_are_apart() {
    let [first, second] = [mounted(&ROW), mounted(&ROW)];
    pass(&first, 1.0);
    pass(&second, 2.0);
    assert_eq!(wait("message", || first.take_message()), "1");
    assert_eq!(wait("message", || second.take_message()), "2");
    drop(first);
    pass(&second, 3.0);
    assert_eq!(wait("message", || second.take_message()), "3");
}

#[test]
fn a_surface_ends_after_its_last_message_is_taken() {
    let session = mounted(&ROW);
    pass(&session, 0.0);
    assert_eq!(wait("refusal", || session.refusal()).0, "no room");
    assert!(!session.ended());
    assert_eq!(session.take_message().as_deref(), Some("0"));
    wait("end", || session.ended().then_some(()));
}

#[test]
fn a_wheel_step_wakes_a_surface_at_rest() {
    let session = mounted(&EAR);
    for y in ["1", "2", "3"] {
        roll(&session, y.parse().unwrap());
        let heard = wait("message", || session.take_message());
        assert_eq!(heard, format!("wheel {y}"));
    }
}

#[test]
fn a_busy_surface_hears_one_wheel_step_and_the_end_of_a_touch() {
    let session = mounted(&EAR);
    let held = BUSY.lock().unwrap();
    wait("ready mount", || session.post_message("hold").ok());
    let next = || wait("message", || session.take_message());
    assert_eq!(next(), "busy");
    for _ in 0..200 {
        roll(&session, 2.0);
    }
    let point = |phase| session.point(Pointer::new(phase, [1.0; 2]), 0.0);
    assert!(session.action("KeyA", true, 0.0) && point(Phase::Down));
    let moves = (0..200).filter(|_| point(Phase::Move)).count();
    assert!((1..200).contains(&moves), "{moves} moves found room");
    assert!(session.action("KeyA", false, 0.0) && point(Phase::Cancel));
    drop(held);
    assert_eq!([next(), next(), next()], ["wheel 400", "KeyA", "Down"]);
    for _ in 0..moves {
        assert_eq!(next(), "Move");
    }
    assert_eq!([next(), next()], ["KeyA", "Cancel"]);
}

#[test]
fn a_reader_wakes_a_surface_at_rest() {
    let session = mounted(&ROW);
    pass(&session, 1.0);
    wait("arguments", || session.take_message());
    assert!(session.take_description().is_none());
    session.read(true);
    let rows = wait("rows", || session.take_description());
    assert_eq!(rows.text, "📁abc");
    assert_eq!(rows.selected, Some(4..7));
    assert_eq!((rows.height, rows.top), (10.0, -1.5));
}
