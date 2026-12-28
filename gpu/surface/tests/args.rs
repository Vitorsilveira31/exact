//! Arguments into a surface and messages out of it (LLP 1009).
use exact_gpu_surface::*;
use std::sync::Arc;
use std::sync::atomic::{AtomicUsize, Ordering::SeqCst};
use std::time::Duration;

const FRAME: Duration = Duration::from_millis(20);
const DECLARED: &[Arg] = &[Arg::string("frame"), Arg::number("font")];

/// Keeps every set of arguments, and sends the parts of each message that it hears.
#[derive(Default)]
struct Terminal {
    argued: Vec<Args>,
    unsent: usize,
    draws: usize,
    waker: Option<Waker>,
}
impl Surface for Terminal {
    const ARGS: &'static [Arg] = DECLARED;
    const PIPELINES: &'static [Pipeline] = &[];
    fn new(cx: &mut Cx) -> Result<Self, Refusal> {
        let waker = Some(cx.waker());
        Ok(Self {
            waker,
            ..Self::default()
        })
    }
    fn device(&mut self, _gpu: &mut Gpu<'_>) -> Result<(), Refusal> {
        Ok(())
    }
    fn args(&mut self, args: &Args, _cx: &mut Cx) -> Result<(), Refusal> {
        self.argued.push(args.clone());
        Ok(())
    }
    fn input(&mut self, input: Input<'_>, cx: &mut Cx) {
        if let Input::Message(text) = input {
            let sent = text.split(',').map(|part| cx.send(part));
            self.unsent += sent.filter(|answer| *answer == Err(Full)).count();
        }
    }
    fn draw(&mut self, _view: &View, _gpu: &mut Gpu<'_>) -> Result<Next, Refusal> {
        self.draws += 1;
        Ok(Next::Rest)
    }
}
fn args(font: f64) -> Args {
    Args::default()
        .with_string("frame", "thin")
        .with_number("font", font)
}
fn mounted() -> Stage<Terminal> {
    let mut stage = Stage::new().unwrap();
    stage.args(&args(12.0)).unwrap();
    stage.run(FRAME).unwrap();
    stage
}
fn messages(stage: &mut Stage<Terminal>) -> Vec<String> {
    std::iter::from_fn(|| stage.message()).collect()
}

/// What an engine writes for `rows` of a name, a type and a value.
fn wire(rows: &[(&str, &str, &[u8])]) -> Vec<u8> {
    let mut out = vec![];
    for field in rows
        .iter()
        .flat_map(|(name, kind, value)| [name.as_bytes(), kind.as_bytes(), value])
    {
        out.extend((field.len() as u32).to_le_bytes());
        out.extend(field);
    }
    out
}

#[test]
fn a_surface_draws_when_it_has_the_arguments_that_it_declares() {
    let mut stage = Stage::<Terminal>::new().unwrap();
    let why = stage.run(FRAME).unwrap_err();
    assert_eq!(
        why.0,
        "Call args before run, since the surface declares ARGS."
    );
    assert_eq!(stage.surface().draws, 0);
    stage.args(&args(12.0)).unwrap();
    stage.run(FRAME).unwrap();
    assert_eq!(stage.surface().argued, [args(12.0)]);
    assert_eq!(stage.surface().draws, 1);
}

#[test]
fn a_list_is_the_numbers_that_the_canvas_passes() {
    let bytes = [0.5f64, -2.0].map(f64::to_le_bytes).concat();
    let read = Args::read(
        "fog",
        &[Arg::list("tint")],
        &wire(&[("tint", "list", &bytes)]),
    );
    let read = read.unwrap();
    assert_eq!(read, Args::default().with_list("tint", vec![0.5, -2.0]));
    assert_eq!(read.list("tint").unwrap(), [0.5, -2.0]);
    assert!(read.number("tint").is_err() && read.list("haze").is_err());
}

#[test]
fn a_loose_argument_of_another_type_is_left_out_and_a_build_refuses_it() {
    const LOOSE: &[Arg] = &[Arg::number("level").loose(), Arg::list("tint").loose()];
    let half = 0.5f64.to_le_bytes();
    let passed = wire(&[("level", "string", b"8 bytes."), ("tint", "list", &half)]);
    let read = Args::read("fog", LOOSE, &passed).unwrap();
    assert_eq!(read, Args::default().with_list("tint", vec![0.5]));
    let known = [("level", "string"), ("tint", "list")];
    let why = check("fog", LOOSE, known.into_iter()).unwrap_err();
    assert_eq!(why.0, "surface fog takes level as a number, not a string.");
    let unknown = wire(&[("level", "number", &half), ("fnt", "list", &half)]);
    assert!(Args::read("fog", LOOSE, &unknown).is_err());
}

#[test]
fn messages_arrive_in_the_order_sent() {
    let mut stage = mounted();
    stage.input(Input::Message("one,two"));
    stage.input(Input::Message("three"));
    assert_eq!(messages(&mut stage), ["one", "two", "three"]);
}

#[test]
fn a_message_without_room_is_full_and_the_ones_before_it_arrive() {
    let mut stage = mounted();
    let numbers: Vec<_> = (0..MAX_MESSAGES).map(|n| n.to_string()).collect();
    stage.input(Input::Message(&numbers.join(",")));
    assert_eq!(stage.surface().unsent, 0);
    stage.input(Input::Message("one more"));
    assert_eq!(stage.surface().unsent, 1);
    assert_eq!(messages(&mut stage), numbers);

    let half = "x".repeat(MAX_MESSAGE_BYTES / 2);
    stage.input(Input::Message(&format!("{half},{half},x")));
    assert_eq!(stage.surface().unsent, 2);
    assert_eq!(messages(&mut stage), [half.clone(), half]);
    stage.input(Input::Message("room"));
    assert_eq!(messages(&mut stage), ["room"]);
}

#[test]
fn a_thread_sends_without_a_draw_also_while_the_surface_is_hidden() {
    let mut stage = mounted();
    let waker = stage.surface().waker.clone().unwrap();
    for (hidden, text) in [(false, "title"), (true, "ended")] {
        stage.hide(hidden);
        stage.run(FRAME).unwrap();
        let (draws, waker) = (stage.surface().draws, waker.clone());
        let thread = std::thread::spawn(move || waker.send(text));
        assert_eq!(thread.join().unwrap(), Ok(()));
        stage.run(FRAME).unwrap();
        assert_eq!(stage.surface().draws, draws);
        assert_eq!(messages(&mut stage), [text]);
    }
}

#[test]
fn a_host_that_takes_no_message_holds_up_no_send() {
    let told = Arc::new(AtomicUsize::new(0));
    let count = told.clone();
    let link = Link::new(Arc::new(move || {
        count.fetch_add(1, SeqCst);
    }));
    let mut runner = Runner::<Terminal>::new(|| {}, link.clone(), || Box::new(Boxes)).unwrap();
    let (done, unsent) = std::sync::mpsc::channel();
    std::thread::spawn(move || {
        runner.input(Input::Message(&",".repeat(MAX_MESSAGES)));
        done.send(runner.surface.unsent).unwrap();
    });
    // This thread holds the link's other end, and does nothing until the sends are done.
    assert_eq!(unsent.recv_timeout(Duration::from_secs(10)), Ok(1));
    assert_eq!(told.load(SeqCst), MAX_MESSAGES);
    assert!(std::iter::from_fn(|| link.take_message()).eq(vec![""; MAX_MESSAGES]));
}

#[test]
fn a_link_holds_the_newest_arguments_and_tells_a_change() {
    let link = Link::new(Arc::new(|| {}));
    assert_eq!(link.take_args(), None);
    // An edit of the Contract can leave a canvas without arguments.
    assert!(link.set_args(&[]));
    let changes: Vec<_> = [1, 1, 2, 3].map(|n| link.set_args(&[n])).into();
    assert_eq!(changes, [true, false, true, true]);
    assert_eq!(link.take_args(), Some(vec![3]));
    assert!(!link.set_args(&[3]));
    assert_eq!(link.take_args(), None);
}

#[test]
fn the_wire_form_gives_the_declared_values() {
    let font = 13.5f64.to_le_bytes();
    let bytes = wire(&[
        ("font", "number", &font),
        ("frame", "string", b"d\xc3\xbcnn"),
    ]);
    let read = Args::read("terminal", DECLARED, &bytes).unwrap();
    assert_eq!(read.number("font").unwrap(), 13.5);
    assert_eq!(read.string("frame").unwrap(), "d\u{fc}nn");
    let why = Args::read("terminal", DECLARED, &bytes[..bytes.len() - 1]).unwrap_err();
    assert_eq!(why.0, "surface terminal takes frame and font. Pass frame.");
}

#[test]
fn arguments_that_a_surface_does_not_declare_are_refused() {
    let refused = |declared: &[Arg], passed: &[(&str, &str)]| {
        check("terminal", declared, passed.iter().copied()).map_err(|why| why.0)
    };
    let string = ("frame", "string");
    for (declared, passed, expected) in [
        (
            DECLARED,
            vec![string, ("fnt", "number")],
            "frame and font, not fnt.",
        ),
        (
            DECLARED,
            vec![string, ("font", "string")],
            "font as a number, not a string.",
        ),
        (
            DECLARED,
            vec![("frame", "boolean")],
            "frame as a string, not a boolean.",
        ),
        (DECLARED, vec![string, string], "frame once."),
        (DECLARED, vec![string], "frame and font. Pass font."),
        (
            DECLARED,
            vec![("", "number")],
            "frame and font, each by its name.",
        ),
        (&DECLARED[..1], vec![], "frame. Pass frame."),
        (&[], vec![string], "no arguments, not frame."),
    ] {
        let why = refused(declared, &passed).unwrap_err();
        assert_eq!(why, format!("surface terminal takes {expected}"));
    }
    // The compiler does not know the type of every expression.
    assert_eq!(refused(DECLARED, &[string, ("font", "")]), Ok(()));
}

#[test]
fn a_boolean_is_checked_and_preserves_both_values() {
    const ARGS: &[Arg] = &[Arg::boolean("focused")];
    let read = |value: &[u8]| Args::read("term", ARGS, &wire(&[("focused", "boolean", value)]));
    for focused in [true, false] {
        let args = read(&[u8::from(focused)]).unwrap();
        assert_eq!(args, Args::default().with_boolean("focused", focused));
        assert_eq!(args.boolean("focused").unwrap(), focused);
        assert!(args.number("focused").is_err());
    }
    for value in [&[][..], &[2], &[0, 1]] {
        assert!(read(value).is_err());
    }
    let error = check("term", ARGS, [("focused", "number")].into_iter()).unwrap_err();
    assert_eq!(
        error.0,
        "surface term takes focused as a boolean, not a number."
    );
}

#[test]
fn a_color_is_checked_and_keeps_its_four_bytes() {
    const ARGS: &[Arg] = &[Arg::color("ground")];
    let read = |value: &[u8]| Args::read("term", ARGS, &wire(&[("ground", "color", value)]));
    let args = read(&[1, 2, 3, 128]).unwrap();
    assert_eq!(args, Args::default().with_color("ground", [1, 2, 3, 128]));
    assert_eq!(args.color("ground").unwrap(), [1, 2, 3, 128]);
    assert!(args.string("ground").is_err());
    assert!(read(&[1, 2, 3]).is_err());
    let error = check("term", ARGS, [("ground", "string")].into_iter()).unwrap_err();
    assert_eq!(
        error.0,
        "surface term takes ground as a color, not a string."
    );
}
