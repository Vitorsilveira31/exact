use crate::list::{CARDS, COLUMNS, ROW, WINDOW, offset, photographs, read};
use crate::tiled::{self, Given};
use exact_gpu_device::*;
use exact_gpu_metal::{HostLayer, MetalDevice};
use exact_painted::Read;
use exact_uniform::{
    Bytes, PAGE_WGSL, Page, Pictures, RasterKey, Renderer, Scheme, Vectors, lower, vertex_layout,
};
use objc2::{MainThreadMarker, MainThreadOnly, rc::Retained};
use objc2_app_kit::{
    NSApplication, NSApplicationActivationPolicy, NSBackingStoreType, NSColor, NSScreen, NSView,
    NSWindow, NSWindowStyleMask,
};
use objc2_core_foundation::{CGPoint, CGRect, CGSize};
use objc2_quartz_core::{CALayer, CAMetalLayer};
use std::{
    sync::{Arc, Mutex, mpsc},
    time::{Duration, Instant},
};

const SURFACE: SurfaceId = SurfaceId(1);

unsafe extern "C" {
    fn clock_gettime_nsec_np(clock: u32) -> u64;
}
/// The CPU time of this thread, in nanoseconds.
pub fn thread_time() -> u64 {
    // SAFETY: CLOCK_THREAD_CPUTIME_ID, a clock that every thread has.
    unsafe { clock_gettime_nsec_np(16) }
}

/// Threads that resample the pictures the renderer wants.
pub struct Workers {
    ask: mpsc::Sender<RasterKey>,
    done: mpsc::Receiver<(RasterKey, Bytes)>,
    asked: std::collections::HashSet<RasterKey>,
}

impl Workers {
    pub fn start() -> Self {
        let photographs = Arc::new(photographs());
        let (ask, asks) = mpsc::channel::<RasterKey>();
        let (give, done) = mpsc::channel();
        let asks = Arc::new(Mutex::new(asks));
        for _ in 0..4 {
            let (asks, give, photographs) = (asks.clone(), give.clone(), photographs.clone());
            std::thread::spawn(move || {
                loop {
                    let Ok(key) = asks.lock().unwrap().recv() else {
                        return;
                    };
                    let photograph = &photographs[key.picture as usize % photographs.len()];
                    let _ = give.send((key, key.resample(photograph)));
                }
            });
        }
        Self {
            ask,
            done,
            asked: Default::default(),
        }
    }

    /// Asks for what is wanted, and gives what is done.
    pub fn serve(&mut self, wanted: Vec<RasterKey>, mut give: impl FnMut(RasterKey, Bytes)) {
        for key in wanted {
            if self.asked.insert(key) {
                self.ask.send(key).unwrap();
            }
        }
        for (key, pixels) in self.done.try_iter() {
            self.asked.remove(&key);
            give(key, pixels);
        }
    }
}

/// How the page is given to the renderer: all of it once, or the rows near the screen each time
/// that they change, as a list that makes its rows while it scrolls does.
#[derive(Clone, Copy, PartialEq)]
pub enum Rows {
    All,
    Near,
}

/// The list, and what gives its rows to the renderer.
pub struct List {
    read: Read,
    pictures: Pictures,
    /// Where each row starts in the list: at its first picture.
    starts: Vec<usize>,
    scale: u32,
    rows: Rows,
    /// The first row of the page given last.
    first: Option<usize>,
    /// The node of its scroller, and how far that scrolls in points.
    pub node: u32,
    pub reach: f64,
}

impl List {
    pub fn new(scale: u32, rows: Rows) -> Self {
        let read = read();
        let mut pictures = Pictures::default();
        for i in 0..CARDS {
            pictures.insert(&i.to_string(), [600, 800]);
        }
        let scroller = read
            .clippers
            .iter()
            .find(|clipper| clipper.content.is_some())
            .unwrap();
        let reach = f64::from(scroller.content.unwrap().1) - f64::from(WINDOW[1]);
        let node = scroller.node;
        let images = (0..read.display.len()).filter(|&at| read.display[at].figure.is_some());
        let mut starts: Vec<usize> = images.step_by(COLUMNS).collect();
        starts.push(read.display.len());
        Self {
            read,
            pictures,
            starts,
            scale,
            rows,
            first: None,
            node,
            reach,
        }
    }

    /// The page to show when the list is scrolled to `at`, if it is not the one given last.
    pub fn page(&mut self, at: f64) -> Option<Page> {
        let last = self.starts.len() - 1;
        let rows = match self.rows {
            Rows::All => 0..last,
            Rows::Near => {
                let first = ((at / ROW) as usize).saturating_sub(2);
                first..(first + 7).min(last)
            }
        };
        if self.first.replace(rows.start) == Some(rows.start) {
            return None;
        }
        // The rows, over the boxes behind the list.
        let [start, end] = [rows.start, rows.end].map(|row| self.starts[row]);
        let shown = [
            &self.read.display[..self.starts[0]],
            &self.read.display[start..end],
        ]
        .concat();
        let scale = self.scale as f32;
        let page = lower(
            &shown,
            &self.read.clippers,
            &self.pictures,
            &Vectors::default(),
            Scheme::Light,
            scale,
        );
        Some(page.unwrap())
    }
}

/// A shader that was baked once into a file beside this program, by this extension.
pub fn baked(
    extension: &str,
    wgsl: &str,
    vertices: &[VertexLayout],
) -> exact_gpu_manifest::BakedMetalVariant {
    let file = std::env::current_exe().unwrap().with_extension(extension);
    if !file.exists() {
        let math = exact_gpu_manifest::MetalMathMode::Safe;
        let target = exact_gpu_metal::target();
        let shader = exact_gpu_bake::bake_metal(wgsl, vertices, target, math).unwrap();
        std::fs::write(
            &file,
            exact_gpu_manifest::encode_metal_manifest(&[shader]).unwrap(),
        )
        .unwrap();
    }
    let bytes = std::fs::read(file).unwrap();
    exact_gpu_manifest::decode_metal_manifest(&bytes)
        .unwrap()
        .remove(0)
}

fn frames(host: HostLayer, scale: u32, rate: f32, seconds: f64, rows: Rows) {
    let shader = baked("shader", PAGE_WGSL, &[vertex_layout()]);
    let key = shader.reflection.key;
    // Timing the passes costs a little, so it is asked for.
    let timed = std::env::var_os("GPU_TIME").is_some();
    let asked = u32::from(timed) << Capability::TimestampQueries as u32;
    let mut device = MetalDevice::for_host(&host, Capabilities(asked)).unwrap();
    device.register_shaders(vec![shader]).unwrap();
    let pixels = WINDOW.map(|side| side * scale);
    device
        .attach_host_layer(SURFACE, &host, pixels, true)
        .unwrap();
    let pacing = device.pace_metal_layer(SURFACE, Some(rate)).unwrap();
    eprintln!(
        "{}, {pacing:?}, {rate} frames a second, {scale}x",
        device.name()
    );

    let started = Instant::now();
    let mut list = List::new(scale, rows);
    let (node, reach) = (list.node, list.reach);
    let mut renderer = Renderer::new(key, Format::Bgra8Unorm, 16);
    eprintln!("laid out in {:?}, reaches {reach}", started.elapsed());

    let size = Size {
        width: pixels[0],
        height: pixels[1],
    };
    let (texture, view) = (Handle::new(1, 1), Handle::new(1, 1));
    let target = TextureDesc {
        size,
        format: Format::Bgra8Unorm,
        usage: TextureUsage::RENDER_ATTACHMENT | TextureUsage::COPY_SRC,
        samples: SampleCount::One,
        layers: 0,
    };
    let mut submissions = Submissions::default();
    let made = Frame {
        bytes: vec![],
        commands: vec![
            Command::CreateTexture(texture, target),
            Command::CreateTextureView(view, texture),
        ],
    };
    submissions.submit(&mut device, &made);

    let mut workers = Workers::start();
    let mut presented: Vec<u64> = vec![];
    let mut costs: Vec<u64> = vec![];
    let mut passes: Vec<u64> = vec![];
    let mut begun: Option<Instant> = None;
    let opened = Instant::now();
    let mut skipped = 0;
    loop {
        if !device
            .acquire_drawable(SURFACE, Duration::from_secs(1))
            .unwrap()
        {
            assert!(
                opened.elapsed().as_secs() < 20 || begun.is_some(),
                "the window is not shown"
            );
            continue;
        }
        let cpu = thread_time();
        // Still for two seconds, so that the first pictures are there.
        if begun.is_none() && opened.elapsed().as_secs_f64() > 2. {
            println!("start");
            begun = Some(Instant::now());
        }
        let t = begun.map_or(0., |begun| begun.elapsed().as_secs_f64());
        let save = begun.is_some() && costs.is_empty();
        if t >= seconds {
            break;
        }
        let at = offset(t, reach);
        let down = -(at * f64::from(scale)).round() as i32;
        let scrolled = |of: u32| [0, if of == node { down } else { 0 }];
        if let Some(page) = list.page(at) {
            renderer.show(&page).unwrap();
        }
        let wanted = renderer.wanted(size, scrolled);
        workers.serve(wanted, |key, pixels| renderer.give(key, pixels));
        let mut frame = renderer.draw(view, size, [255; 3], scrolled);
        let surface = SURFACE;
        let target = PresentTarget::Surface { surface, texture };
        frame.commands.push(Command::Present { target });
        // What the window shows, to be looked at.
        if save && std::env::var_os("PICTURE").is_some() {
            frame
                .commands
                .push(Command::ReadTexture { texture, into: 1 });
        }
        submissions.submit(&mut device, &frame);
        renderer.reuse(frame);
        for reply in device.poll() {
            match reply.body {
                ReplyBody::Presentation(Presentation::Presented { at }) if begun.is_some() => {
                    presented.push(at);
                }
                ReplyBody::Presentation(Presentation::PresentSkipped) => skipped += 1,
                ReplyBody::Readback { bytes, .. } => {
                    std::fs::write(std::env::var_os("PICTURE").unwrap(), bytes).unwrap();
                }
                ReplyBody::PassTime {
                    nanos: Some(nanos), ..
                } if begun.is_some() => passes.push(nanos),
                ReplyBody::Committed
                | ReplyBody::Presentation(_)
                | ReplyBody::PassTime { .. }
                | ReplyBody::PipelineReady(_) => {}
                other => panic!("{other:?}"),
            }
        }
        if begun.is_some() {
            costs.push(thread_time() - cpu);
        }
    }
    println!("stop");
    let held = device.current_allocated_size().unwrap() as f64 / 1e6;
    println!("GPU memory {held:.0} MB");
    if !passes.is_empty() {
        let mean = passes.iter().sum::<u64>() as f64 / passes.len() as f64 / 1e6;
        println!("GPU pass {mean:.3} ms, the mean of {}", passes.len());
    }
    report(presented, costs, rate, skipped);
    std::process::exit(0);
}

/// Prints how many refreshes showed no new frame, and what a frame cost its thread.
pub fn report(mut presented: Vec<u64>, mut costs: Vec<u64>, rate: f32, skipped: usize) {
    presented.sort_unstable();
    let period = 1e9 / f64::from(rate);
    let missed: f64 = presented
        .windows(2)
        .map(|pair| ((pair[1] - pair[0]) as f64 / period).round() - 1.)
        .map(|missed| missed.max(0.))
        .sum();
    costs.sort_unstable();
    let ms = |at: f64| costs[((costs.len() - 1) as f64 * at) as usize] as f64 / 1e6;
    let mean = costs.iter().sum::<u64>() as f64 / costs.len() as f64 / 1e6;
    // A virtual screen shows frames and says so of none.
    let shown = match presented.len() {
        0 => "frames unknown, as the screen reports none shown".to_string(),
        frames => format!("frames {frames} missed {missed} skipped {skipped}"),
    };
    println!(
        "{shown} thread_ms mean {mean:.3} median {:.3} p99 {:.3} most {:.3}",
        ms(0.5),
        ms(0.99),
        ms(1.)
    );
}

/// A window that shows `layer` and what is in it.
fn window(main: MainThreadMarker, layer: &CALayer) -> Retained<NSWindow> {
    let [width, height] = WINDOW.map(f64::from);
    let frame = CGRect::new(CGPoint::new(40., 40.), CGSize::new(width, height));
    // SAFETY: AppKit's designated initializer, on the main thread.
    let window = unsafe {
        NSWindow::initWithContentRect_styleMask_backing_defer(
            NSWindow::alloc(main),
            frame,
            NSWindowStyleMask::Titled,
            NSBackingStoreType::Buffered,
            false,
        )
    };
    window.setBackgroundColor(Some(&NSColor::whiteColor()));
    let view = NSView::new(main);
    layer.setContentsScale(window.backingScaleFactor());
    layer.setOpaque(true);
    view.setLayer(Some(layer));
    view.setWantsLayer(true);
    window.setContentView(Some(&view));
    window.orderFrontRegardless();
    window
}

pub fn main() {
    let mut args = std::env::args().skip(1);
    let seconds = args.next().map_or(20., |seconds| seconds.parse().unwrap());
    let rows = match args.next().as_deref() {
        None | Some("all") => Rows::All,
        Some("near") => Rows::Near,
        Some(other) => panic!("rows are \"all\" or \"near\", not {other:?}"),
    };
    let tiled = match args.next().as_deref() {
        None => false,
        Some("tiles") => true,
        Some(other) => panic!("the last word is \"tiles\" or none, not {other:?}"),
    };
    let main = MainThreadMarker::new().unwrap();
    let app = NSApplication::sharedApplication(main);
    app.setActivationPolicy(NSApplicationActivationPolicy::Regular);
    let metal = CAMetalLayer::new();
    let root = CALayer::new();
    let window = window(main, if tiled { &root } else { &metal });
    let scale = window.backingScaleFactor() as u32;
    let screen = window
        .screen()
        .or_else(|| NSScreen::mainScreen(main))
        .unwrap();
    let rate = screen.maximumFramesPerSecond() as f32;
    let run: Box<dyn FnOnce() + Send> = if tiled {
        let given = Given::new(root, &screen, rate);
        Box::new(move || tiled::frames(given, scale, rate, seconds, rows))
    } else {
        let host = HostLayer::new(&metal, main).unwrap();
        host.set_pixel_size(WINDOW.map(|side| side * scale), main)
            .unwrap();
        Box::new(move || frames(host, scale, rate, seconds, rows))
    };
    std::thread::spawn(move || {
        exact_gpu_metal::raise_frame_thread();
        if std::panic::catch_unwind(std::panic::AssertUnwindSafe(run)).is_err() {
            std::process::exit(1);
        }
    });
    app.run();
}
