//! An app's own `Surface` on the Android pump (LLP 1009). The surface rests, and this thread
//! parks, until the page or the surface's own thread wakes it. A lost wake fails a step here.
#![cfg(all(feature = "surfaces", any(target_os = "android", target_os = "linux")))]

use exact_android_shell::{
    monotonic_ns, Drawn, Insets, LaunchClock, Lifecycle, PostInbox, RawViewFacts, ShellCrossing,
};
use exact_game_android::{AndroidFrameHost, AndroidSurfaceOps, Lease, PlatformClocks, Pump};
use exact_game_host::{Refusal, WallTime};
use exact_game_hosted::DeviceEvent;
use exact_game_mount::{
    channel, Closure, FrameExecutor, Launch, Mount, NoticeWake, TargetKind, Wait,
};
use exact_game_surface::make;
use exact_gpu_device::{Capabilities, Recorder, Reply, SubmissionId, SurfaceId};
use exact_gpu_surface::{
    self as surface, Arg, Args, Boxes, Cx, Gpu, Next, Pipeline, Surface, View,
};
use std::num::NonZeroU32;
use std::sync::{mpsc, Arc};
use std::time::Duration;

const PERIOD: u64 = 16_666_667;
const SURFACE: SurfaceId = SurfaceId(1);

/// Reads its lines on a thread of its own, as a terminal reads its connection.
struct Terminal {
    lines: mpsc::Receiver<String>,
    connection: mpsc::Sender<String>,
    waker: surface::Waker,
    connect: bool,
}

impl Surface for Terminal {
    const ARGS: &'static [Arg] = &[Arg::number("size")];
    const PIPELINES: &'static [Pipeline] = &[];

    fn new(cx: &mut Cx) -> Result<Self, surface::Refusal> {
        let (connection, lines) = mpsc::channel();
        Ok(Self {
            lines,
            connection,
            waker: cx.waker(),
            connect: false,
        })
    }
    fn device(&mut self, _: &mut Gpu<'_>) -> Result<(), surface::Refusal> {
        Ok(())
    }
    fn args(&mut self, args: &Args, _: &mut Cx) -> Result<(), surface::Refusal> {
        self.waker
            .send(format!("size {}", args.number("size")?))
            .unwrap();
        Ok(())
    }
    fn input(&mut self, input: surface::Input<'_>, cx: &mut Cx) {
        match input {
            surface::Input::Message("title") => {
                for part in ["one", "two"] {
                    cx.send(part).unwrap();
                }
            }
            surface::Input::Message("connect") => self.connect = true,
            _ => {}
        }
    }
    fn draw(&mut self, _: &View, gpu: &mut Gpu<'_>) -> Result<Next, surface::Refusal> {
        let lines: String = self.lines.try_iter().collect();
        self.waker.send(format!("draw {lines}").trim_end()).unwrap();
        if std::mem::take(&mut self.connect) {
            let (line, waker) = (self.connection.clone(), self.waker.clone());
            std::thread::spawn(move || {
                line.send("$ ".into()).unwrap();
                waker.wake();
            });
        }
        gpu.pass([0.0; 4], |_| {})?;
        Ok(Next::Rest)
    }
}

/// An executor that waits for its wake alone, and has an update whenever it is asked for one.
#[derive(Default)]
struct Parked {
    asking: bool,
}

impl FrameExecutor<Recorder> for Parked {
    type Binding = ();
    fn wait(&mut self, wake: &NoticeWake, until: Option<u64>, _: u64) -> Result<Wait<()>, String> {
        loop {
            let now = monotonic_ns();
            if wake.interrupted() {
                return Ok(Wait::Wake);
            } else if until.is_some_and(|at| at <= now) {
                return Ok(Wait::Deadline);
            } else if self.asking {
                return Ok(Wait::Update {
                    target: now + PERIOD,
                    period: PERIOD,
                    kind: TargetKind::Display,
                    binding: (),
                });
            }
            match until {
                Some(at) => std::thread::park_timeout(Duration::from_nanos(at - now)),
                None => std::thread::park(),
            }
        }
    }
    fn updates(&mut self, enabled: bool) -> Result<(), String> {
        self.asking = enabled;
        Ok(())
    }
    fn poll_by(&self, d: &Recorder) -> Option<u64> {
        d.has_replies().then_some(0)
    }
    fn expires(&self, _: &Recorder, _: SubmissionId, began: u64) -> u64 {
        began + 10_000_000_000
    }
    fn visible(&mut self, _: &mut Recorder, _: bool) -> Result<(), String> {
        Ok(())
    }
    fn rate(&mut self, _: &mut Recorder, _: SurfaceId, _: NonZeroU32) -> Result<(), String> {
        Ok(())
    }
    fn register(&mut self, _: &mut Recorder, _: &[u8]) -> Result<(), String> {
        Ok(())
    }
    fn end_generation(&mut self, device: &mut Recorder) -> Vec<Reply> {
        exact_gpu_device::Device::poll(device)
    }
    fn close_retained_generation(&mut self) -> Vec<Reply> {
        vec![]
    }
    fn recover(&mut self, _: Option<Recorder>, _: u32) -> Result<Recorder, String> {
        Err("this device is not recovered".into())
    }
}

struct Window;

impl AndroidSurfaceOps<Recorder> for Window {
    type Window = Lease<()>;
    fn attach(
        &mut self,
        d: &mut Recorder,
        _: &Lease<()>,
        _: [u32; 2],
    ) -> Result<SurfaceId, Refusal> {
        d.attach(SURFACE);
        Ok(SURFACE)
    }
    fn resize(&mut self, _: &mut Recorder, _: [u32; 2]) -> Result<(), Refusal> {
        Ok(())
    }
    fn fits(&mut self, _: &mut Recorder, _: [u32; 2]) -> bool {
        true
    }
    fn detach(&mut self, _: &mut Recorder) -> Result<Closure, Refusal> {
        Ok(Closure::Released)
    }
    fn close_lost(&mut self, _: &mut Recorder) {}
}

/// The one argument, as the engine passes it.
fn size(value: f64) -> Vec<u8> {
    let fields = [&b"size"[..], b"number", &value.to_le_bytes()];
    let field = |bytes: &[u8]| [&(bytes.len() as u32).to_le_bytes(), bytes].concat();
    fields.map(field).concat()
}

#[test]
fn a_surface_at_rest_wakes_for_its_page_and_for_its_own_thread() {
    let (told, tells) = mpsc::channel();
    let drawn = Drawn::new(
        Arc::new(move || told.send(()).unwrap()),
        Arc::new(|_, _| None),
    );
    drawn.set_args(&size(12.0));

    let (main, mut frame) = ShellCrossing::<()>::new().split();
    let now = monotonic_ns();
    let bars = Insets([0; 4]);
    let raw = RawViewFacts {
        width_px: 64,
        height_px: 64,
        density: 1.0,
        status: bars,
        navigation: bars,
        caption: bars,
        cutout: bars,
    };
    main.open_window((), raw, now, now)
        .expect("the crossing takes the window");
    let mut pump = Pump::new(34);
    let (window, facts, at) = pump
        .opening(&mut frame.drain())
        .unwrap()
        .expect("the window is handed over");
    let (mut handle, notices) = channel::<DeviceEvent, Lease<()>>();
    let wake = pump.shell_wake(notices.wake());
    frame.register_wake(wake.clone());
    let posts = PostInbox::new();
    posts.set_wake(wake);
    let draw = notices.wake();
    drawn.draws_with(move || draw.request_draw());
    let host = AndroidFrameHost::unsaved(
        Parked::default(),
        Window,
        PlatformClocks,
        LaunchClock::start(|| (1_000_000, 0)),
    );
    let (wake, link) = (notices.wake(), drawn.link.clone());
    let launch = Launch {
        make: move |_: &str, _: Option<&[u8]>, _: WallTime| {
            make::<Terminal, _>("terminal", None, wake, link, || Box::new(Boxes))
        },
        args: "{}",
        at,
        kept: None,
        window,
        facts,
    };
    let device = Recorder::new(1, Capabilities::default());
    let mut mount = Mount::open(host, device, notices, launch)
        .unwrap()
        .expect("a live mount");

    let inbox = posts.clone();
    let page = std::thread::spawn(move || {
        let did = |steps: &[&str]| {
            for step in steps {
                tells.recv_timeout(Duration::from_secs(5)).unwrap();
                assert_eq!(drawn.link.take_message().as_deref(), Some(*step));
            }
        };
        let post = |text: &str| {
            assert!(inbox.push(monotonic_ns(), text.into()));
        };
        let steps = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| {
            did(&["size 12", "draw"]);
            drawn.set_args(&size(14.0));
            did(&["size 14", "draw"]);
            drawn.set_args(&size(14.0));
            assert!(tells.try_recv().is_err());

            post("title");
            did(&["one", "two", "draw"]);
            post("connect");
            did(&["draw", "draw $"]);
        }));
        let at = monotonic_ns();
        assert!(main.lifecycle(Lifecycle::Destroy, 1_000_000 + at, at));
        steps
    });
    let ended = pump.drive_with_surface(&mut mount, &mut frame, &mut handle, |_| {}, &posts, None);
    page.join().unwrap().unwrap();
    ended.unwrap();
}
