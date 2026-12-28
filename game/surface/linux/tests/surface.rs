//! Surfaces on a Vulkan device, as a window drives them. `meter` bakes the shader of
//! `apps/surface-meter`; the others draw by clearing alone.
#![cfg(any(target_os = "linux", windows))]
use exact_gpu_surface::*;
use exact_linux_surface::ffi::Row;
use exact_linux_surface::{make, Again, Canvas};
use std::sync::atomic::{AtomicUsize, Ordering::SeqCst};
use std::sync::{Arc, Mutex};
use std::time::Duration;

const PERIOD: u64 = 16_666_667;

/// Turns the level of red with the wheel, and tells what it hears.
struct Probe {
    red: f32,
    next: Next,
    heard: Vec<String>,
}
impl Surface for Probe {
    const PIPELINES: &'static [Pipeline] = &[];
    fn new(cx: &mut Cx) -> Result<Self, Refusal> {
        *WAKER.lock().unwrap() = Some(cx.waker());
        let (red, next, heard) = (0.0, Next::Rest, Vec::new());
        Ok(Self { red, next, heard })
    }
    fn device(&mut self, _gpu: &mut Gpu<'_>) -> Result<(), Refusal> {
        Ok(())
    }
    fn input(&mut self, input: Input<'_>, cx: &mut Cx) {
        let told = match input {
            Input::Wheel(wheel) => {
                self.red += wheel.delta[1] / 100.0;
                format!("wheel {} {}", wheel.delta[1], wheel.precise)
            }
            Input::Pointer(p) => format!("{:?} {:?} {}", p.phase, p.at, p.button),
            Input::Key(key) => format!("{} {}", key.code, key.down),
            Input::Message("later") => {
                self.next = Next::At(Duration::from_secs(1));
                return;
            }
            Input::Message("rest") => {
                self.next = Next::Rest;
                return;
            }
            Input::Message(text) => {
                let _ = cx.publish(format!("{{\"text\":\"{text}\"}}"));
                cx.describe(text);
                return;
            }
            _ => return,
        };
        let _ = cx.send(told.clone());
        self.heard.push(told);
    }
    fn draw(&mut self, _view: &View, gpu: &mut Gpu<'_>) -> Result<Next, Refusal> {
        if self.heard.iter().any(|told| told == "KeyX true") {
            return Err("closed by a key".into());
        }
        gpu.pass([self.red, 0.0, 0.0, 1.0], |_| {})?;
        Ok(self.next)
    }
}
/// The waker of the one `Probe` that a test has, which a thread of an app would keep.
static WAKER: Mutex<Option<Waker>> = Mutex::new(None);

fn rows<S: Surface + 'static>() -> &'static [Row] {
    let tool = std::env::var("EXACT_SPIRV_VAL").unwrap_or_else(|_| "spirv-val".into());
    let validator = exact_gpu_bake::Spirv(&tool);
    let shaders = exact_gpu_bake::bake_surface::<S>("probe", "probe", validator, &[]).unwrap();
    // SAFETY: They were just baked.
    Vec::leak(vec![unsafe {
        Row::new("probe", make::<S>, Vec::leak(shaders))
    }])
}

fn open<S: Surface + 'static>() -> (Canvas, Arc<AtomicUsize>) {
    let signals = Arc::new(AtomicUsize::new(0));
    let count = signals.clone();
    let signal = Arc::new(move || {
        count.fetch_add(1, SeqCst);
    });
    let canvas = Canvas::open(rows::<S>(), "probe", signal).unwrap();
    (canvas, signals)
}

/// The red of every pixel, or None when the last picture stays.
fn red(canvas: &mut Canvas, at: u64) -> (Option<u8>, Again) {
    let (picture, again) = canvas.frame([8, 4], 2.0, at, PERIOD).unwrap();
    let red = picture.map(|rgba| {
        assert_eq!(rgba.len(), 8 * 4 * 4);
        let pixels = rgba.as_chunks::<4>().0;
        assert!(pixels.iter().all(|pixel| pixel == &pixels[0]));
        pixels[0][0]
    });
    (red, again)
}

fn told(canvas: &mut Canvas) -> Vec<String> {
    std::iter::from_fn(|| canvas.link.take_message()).collect()
}

/// One test, since it holds the one `WAKER`.
#[test]
#[ignore = "requires SPIRV-Tools 2025.1 and a Vulkan device"]
fn a_canvas_draws_when_something_asks() {
    let (mut canvas, signals) = open::<Probe>();
    assert_eq!(red(&mut canvas, 0), (Some(0), Again::Rest));

    // At rest, frames that nothing asked for copy nothing.
    for at in 1..600 {
        assert_eq!(red(&mut canvas, at * PERIOD), (None, Again::Rest));
    }
    assert_eq!(canvas.copies, 1);

    // Turns before a frame are one, a press keeps its place, and the size is in points.
    let at = 600 * PERIOD;
    for _ in 0..4 {
        let (place, delta) = ([1.0, 2.0], [0.0, 5.0]);
        let wheel = Input::Wheel(Wheel {
            at: place,
            delta,
            precise: true,
            phase: None,
            momentum: false,
        });
        canvas.input(at, wheel).unwrap();
    }
    let mut press = Pointer::new(Phase::Down, [3.0, 1.0]);
    press.button = 2;
    canvas.input(at, Input::Pointer(press)).unwrap();
    let key = |code, down| Input::Key(Key { code, down });
    canvas.input(at, key("KeyA", true)).unwrap();
    assert_eq!(red(&mut canvas, at), (Some(51), Again::Rest));
    let heard = ["wheel 20 true", "Down [3.0, 1.0] 2", "KeyA true"];
    assert_eq!(told(&mut canvas), heard);

    // Losing the focus ends what is held.
    canvas.input(at, Input::Focus(false)).unwrap();
    assert_eq!(told(&mut canvas), ["Cancel [3.0, 1.0] 2", "KeyA false"]);
    canvas.input(at, Input::Focus(true)).unwrap();

    canvas.post(at, "hello").unwrap();
    assert_eq!(red(&mut canvas, at).0, Some(51));
    let record = canvas.take_record();
    assert_eq!(record.as_deref(), Some("{\"text\":\"hello\"}"));
    assert_eq!(canvas.link.take_description().as_deref(), Some("hello"));
    assert_eq!(canvas.take_record(), None);

    // A wake from another thread signals the window and asks for one frame.
    let before = signals.load(SeqCst);
    let waker = WAKER.lock().unwrap().take().unwrap();
    let thread = std::thread::spawn(move || (0..100).for_each(|_| waker.wake()));
    thread.join().unwrap();
    assert_eq!(signals.load(SeqCst), before + 1);
    assert_eq!(red(&mut canvas, at), (Some(51), Again::Rest));
    assert_eq!(red(&mut canvas, at), (None, Again::Rest));

    // Hidden, a wake draws nothing, and the next picture comes when the canvas shows.
    canvas.show(false).unwrap();
    canvas.post(at, "unseen").unwrap();
    assert_eq!(red(&mut canvas, at), (None, Again::Rest));
    canvas.show(true).unwrap();
    assert_eq!(red(&mut canvas, at).0, Some(51));

    // A later time is on the window's clock.
    canvas.post(at, "later").unwrap();
    let start = PERIOD;
    assert_eq!(red(&mut canvas, at).1, Again::At(start + 1_000_000_000));

    canvas.input(at, key("KeyX", true)).unwrap();
    let why = canvas.frame([8, 4], 2.0, at, PERIOD).unwrap_err();
    assert_eq!(why, "closed by a key");
}

/// The arguments of `meter`, as the engine writes them.
fn level(value: f64) -> Vec<u8> {
    let fields: [&[u8]; 3] = [b"level", b"number", &value.to_le_bytes()];
    let field = |field: &[u8]| [&(field.len() as u32).to_le_bytes(), field].concat();
    fields.map(field).concat()
}

/// The green bar ends where the level says, at any size.
#[test]
#[ignore = "requires SPIRV-Tools 2025.1 and a Vulkan device"]
fn a_baked_shader_draws_at_the_size_of_the_canvas() {
    let (mut canvas, _) = open::<meter_view::Meter>();
    let first = canvas.frame([40, 6], 1.0, 0, PERIOD).unwrap();
    assert_eq!(first, (None, Again::Rest), "it waits for its arguments");
    for (size, value) in [([40, 6], 0.25), ([40, 6], 0.75), ([100, 3], 0.75)] {
        canvas.args(&level(value));
        let (picture, _) = canvas.frame(size, 1.0, PERIOD, PERIOD).unwrap();
        let rows = picture.unwrap().as_chunks::<4>().0;
        let edge = (f64::from(size[0]) * value) as usize;
        assert_eq!(rows.len(), (size[0] * size[1]) as usize);
        for row in rows.chunks(size[0] as usize) {
            assert!(row[..edge].iter().all(|p| *p == [40, 180, 90, 255]));
            assert!(row[edge..].iter().all(|p| *p == [204, 204, 204, 255]));
        }
    }
    // The same arguments again change nothing.
    canvas.args(&level(0.75));
    let same = canvas.frame([100, 3], 1.0, PERIOD, PERIOD).unwrap();
    assert_eq!(same.0, None);
}

/// Panics when a message says so, and when it drops.
struct Falls;
impl Surface for Falls {
    const PIPELINES: &'static [Pipeline] = &[];
    fn new(_cx: &mut Cx) -> Result<Self, Refusal> {
        Ok(Self)
    }
    fn device(&mut self, _gpu: &mut Gpu<'_>) -> Result<(), Refusal> {
        Ok(())
    }
    fn input(&mut self, input: Input<'_>, cx: &mut Cx) {
        if let Input::Message(text) = input {
            cx.send("last words").unwrap();
            panic!("{text}");
        }
    }
    fn draw(&mut self, _view: &View, _gpu: &mut Gpu<'_>) -> Result<Next, Refusal> {
        Ok(Next::Rest)
    }
}
impl Drop for Falls {
    fn drop(&mut self) {
        panic!("again");
    }
}

/// The surface ends, the window goes on, and it gets its context back once.
#[test]
#[ignore = "requires SPIRV-Tools 2025.1 and a Vulkan device"]
fn a_panic_ends_the_surface_and_gives_its_reason() {
    use exact_linux_surface::ffi::*;
    use std::ffi::c_void;
    extern "C" fn signal(_: *mut c_void) {}
    extern "C" fn release(count: *mut c_void) {
        // SAFETY: The context is the counter below.
        unsafe { &*count.cast::<AtomicUsize>() }.fetch_add(1, SeqCst);
    }
    let released = AtomicUsize::new(0);
    let rows = rows::<Falls>();
    let run = |name: &str, message: &str| {
        let context = std::ptr::from_ref(&released).cast_mut().cast();
        let host = Host {
            context,
            signal,
            release,
        };
        let mut told = Vec::new();
        // SAFETY: One thread makes the calls in order, with places that it owns.
        unsafe {
            let session = open(rows, name.as_ptr(), name.len(), host);
            let mut picture = std::ptr::null();
            for _ in 0..2 {
                exact_linux_surface_pass_v1(session, 0, 1, message.as_ptr(), message.len());
                let again =
                    exact_linux_surface_frame_v1(session, 4, 4, 1.0, 0, PERIOD, &mut picture);
                assert_eq!((again, picture), (0, std::ptr::null()));
                let (mut text, mut len) = (std::ptr::null(), 0);
                for kind in [0, 3] {
                    while exact_linux_surface_take_v1(session, kind, &mut text, &mut len) {
                        let text = std::slice::from_raw_parts(text, len);
                        told.push(String::from_utf8(text.to_vec()).unwrap());
                    }
                }
            }
            exact_linux_surface_close_v1(session);
        }
        told
    };
    assert_eq!(
        run("probe", "fell"),
        ["last words", "The surface panicked: fell"]
    );
    let undeclared =
        "surface \"terminal\" has no drawer. Name its Rust type under \"surfaces\" in app.json.";
    assert_eq!(run("terminal", "fell"), [undeclared]);
    assert_eq!(released.load(SeqCst), 2);
}
