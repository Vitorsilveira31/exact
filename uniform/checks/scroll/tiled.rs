//! The page as tiles in the window's layers: the renderer draws what comes near the screen, and
//! the window system moves what is drawn.
use crate::{
    list::{WINDOW, offset},
    window::{List, Rows, Workers, baked, report, thread_time},
};
use exact_gpu_device::*;
use exact_gpu_metal::MetalDevice;
use exact_uniform::{PAGE_WGSL, Renderer, Tiles, vertex_layout};
use exact_uniform_apple::{display::DISPLAY_WGSL, layers::Host};
use objc2::{
    AllocAnyThread, define_class, msg_send,
    rc::Retained,
    runtime::{NSObject, NSObjectProtocol},
    sel,
};
use objc2_app_kit::NSScreen;
use objc2_core_foundation::CFRetained;
use objc2_core_graphics::CGColorSpace;
use objc2_foundation::{NSDefaultRunLoopMode, NSRunLoop};
use objc2_quartz_core::{CADisplayLink, CAFrameRateRange, CALayer};
use std::{cell::RefCell, time::Instant};

type Refresh = Box<dyn FnMut(&CADisplayLink)>;
thread_local! {
    static REFRESH: RefCell<Option<Refresh>> = const { RefCell::new(None) };
}

define_class!(
    // SAFETY: NSObject has no subclassing requirements, and this has no Drop.
    #[unsafe(super(NSObject))]
    struct Target;

    unsafe impl NSObjectProtocol for Target {}

    impl Target {
        #[unsafe(method(step:))]
        fn step(&self, link: &CADisplayLink) {
            REFRESH.with_borrow_mut(|refresh| {
                if let Some(refresh) = refresh {
                    refresh(link);
                }
            });
        }
    }
);

/// What the frame thread takes from the main thread.
pub struct Given {
    root: Retained<CALayer>,
    link: Retained<CADisplayLink>,
    space: CFRetained<CGColorSpace>,
}
// SAFETY: Core Animation's layers may be changed on any thread inside a transaction, and only the
// frame thread changes this one's sublayers. The link is only used on the frame thread.
unsafe impl Send for Given {}

impl Given {
    pub fn new(root: Retained<CALayer>, screen: &NSScreen, rate: f32) -> Self {
        // SAFETY: NSObject's initializer.
        let target: Retained<Target> = unsafe { msg_send![Target::alloc(), init] };
        // SAFETY: `step:` takes the link, as a display link's selector does.
        let link = unsafe { screen.displayLinkWithTarget_selector(&target, sel!(step:)) };
        link.setPreferredFrameRateRange(CAFrameRateRange {
            minimum: rate,
            maximum: rate,
            preferred: rate,
        });
        let space = screen.colorSpace().and_then(|space| space.CGColorSpace());
        let space = space.expect("the colours of the screen");
        let space = space.into();
        Self { root, link, space }
    }
}

/// Scrolls the list for `seconds` on this thread, and reports.
pub fn frames(given: Given, scale: u32, rate: f32, seconds: f64, rows: Rows) {
    let shaders = vec![
        baked("shader", PAGE_WGSL, &[vertex_layout()]),
        baked("display", DISPLAY_WGSL, &[]),
    ];
    let [key, display] = [0, 1].map(|at: usize| shaders[at].reflection.key);
    let mut device = MetalDevice::new(Capabilities::default()).unwrap();
    device.register_shaders(shaders).unwrap();
    eprintln!("{}, {rate} frames a second, {scale}x", device.name());
    let [width, height] = WINDOW.map(|side| side * scale);
    given.root.setGeometryFlipped(true);
    let mut host = Host::new(device, given.root);
    host.fit(Size { width, height }, scale.into());
    host.show_on(&given.space, display);
    let mut list = List::new(scale, rows);
    let mut tiles = Tiles::new(Renderer::new(key, Format::Bgra8Unorm, 16));
    let mut workers = Workers::start();
    let opened = Instant::now();
    let mut begun: Option<Instant> = None;
    let [mut costs, mut refreshes] = [vec![], vec![]];
    let mut late = 0;
    let refresh = move |link: &CADisplayLink| {
        let cpu = thread_time();
        // Still for two seconds, so that the first pictures are there.
        if begun.is_none() && opened.elapsed().as_secs_f64() > 2. {
            println!("start");
            begun = Some(Instant::now());
        }
        let t = begun.map_or(0., |begun| begun.elapsed().as_secs_f64());
        if t >= seconds {
            println!("stop");
            let held = host.device.current_allocated_size().unwrap() as f64 / 1e6;
            println!("GPU memory {held:.0} MB, {late} refreshes with a tile missing");
            report(
                std::mem::take(&mut refreshes),
                std::mem::take(&mut costs),
                rate,
                0,
            );
            std::process::exit(0);
        }
        let at = offset(t, list.reach);
        if let Some(page) = list.page(at) {
            tiles.show(&page).unwrap();
        }
        let down = -(at * f64::from(scale)).round() as i32;
        let node = list.node;
        let scrolled = |of| [0, if of == node { down } else { 0 }];
        let plan = host.refresh(&mut tiles, Some([255; 3]), scrolled, |_| None, &[]);
        workers.serve(plan.wanted, |key, pixels| tiles.give(key, pixels));
        if begun.is_some() {
            late += usize::from(plan.late);
            refreshes.push((link.timestamp() * 1e9) as u64);
            costs.push(thread_time() - cpu);
        }
    };
    REFRESH.set(Some(Box::new(refresh)));
    let run_loop = NSRunLoop::currentRunLoop();
    // SAFETY: The link is on this thread's run loop alone, in a mode that lives as long as the
    // process.
    unsafe {
        given
            .link
            .addToRunLoop_forMode(&run_loop, NSDefaultRunLoopMode);
    }
    run_loop.run();
}
