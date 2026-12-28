//! Tells the app what it hears, and does what a message asks.
use exact_gpu_surface::*;
use std::sync::Arc;
use std::sync::atomic::{AtomicBool, Ordering};

pub struct Probe {
    tint: f32,
    glyphs: Box<dyn Glyphs>,
    waker: Waker,
    woken: Arc<AtomicBool>,
    messages: u32,
    next: Next,
    fails: bool,
    still: bool,
}

impl Probe {
    /// The font's metrics, and the size, the place and the kind of three clusters.
    fn drawn(&mut self, family: &str) -> String {
        let font = Font {
            family,
            weight: 700,
            italic: false,
            size: 40.0,
        };
        let Metrics {
            advance,
            ascent,
            descent,
        } = self.glyphs.metrics(&font);
        let mut text = format!("{family} {advance:.2} {} {}", ascent > 20.0, descent > 0.0);
        for cluster in ["H", "😀", " "] {
            let Bitmap {
                size: [w, h],
                left,
                top,
                pixels,
            } = self.glyphs.rasterize(cluster, &font).unwrap();
            let (kind, bytes) = match &pixels {
                Pixels::Alpha(bytes) => ("alpha", bytes),
                Pixels::Color(bytes) => ("color", bytes),
            };
            let full = bytes.iter().max() == Some(&255);
            text += &format!("|{kind} {w} {h} {left} {top} {} {full}", bytes.len());
        }
        text
    }
}

impl Surface for Probe {
    const ARGS: &'static [Arg] = &[
        Arg::string("name"),
        Arg::number("tint"),
        Arg::boolean("focused"),
    ];
    const PIPELINES: &'static [Pipeline] = &[];

    fn new(cx: &mut Cx) -> Result<Self, Refusal> {
        let (glyphs, waker) = (cx.glyphs(), cx.waker());
        Ok(Self {
            tint: 0.0,
            glyphs,
            waker,
            woken: Arc::default(),
            messages: 0,
            next: Next::Rest,
            fails: false,
            still: false,
        })
    }

    fn device(&mut self, _gpu: &mut Gpu<'_>) -> Result<(), Refusal> {
        Ok(())
    }

    fn args(&mut self, args: &Args, cx: &mut Cx) -> Result<(), Refusal> {
        self.tint = args.number("tint")? as f32;
        cx.send(format!(
            "args {} {} {}",
            args.string("name")?,
            self.tint,
            args.boolean("focused")?
        ))?;
        Ok(())
    }

    fn input(&mut self, input: Input<'_>, cx: &mut Cx) {
        let text = match input {
            Input::Pointer(p) => format!("{:?} {} {} {:?}", p.phase, p.contact, p.button, p.at),
            Input::Wheel(w) => format!("Wheel {:?} {}", w.delta, w.precise),
            Input::Pinch(p) => format!("Pinch {:?} {:.2}", p.phase, p.scale),
            Input::Key(k) => format!("{} {}", k.code, k.down),
            Input::Visibility(visible) => format!("visible {visible}"),
            Input::Focus(focused) => format!("focus {focused}"),
            Input::Message(message) => {
                self.messages += 1;
                cx.publish(format!("{{\"count\":{}}}", self.messages))
                    .unwrap();
                match message {
                    "glyphs" => {
                        cx.send(self.drawn("ui-monospace")).unwrap();
                        cx.send(self.drawn("Term")).unwrap();
                    }
                    "timer" => {
                        let (waker, woken) = (self.waker.clone(), self.woken.clone());
                        later(move || {
                            woken.store(true, Ordering::Relaxed);
                            waker.wake();
                        });
                    }
                    "tell" => {
                        let waker = self.waker.clone();
                        later(move || waker.send("from a timer").unwrap());
                    }
                    "busy" => self.next = Next::Frame,
                    "still" => self.still = true,
                    "fail" => self.fails = true,
                    "panic" => panic!("The probe panicked."),
                    _ => {}
                }
                return;
            }
            _ => return,
        };
        cx.send(text).unwrap();
    }

    fn draw(&mut self, _view: &View, gpu: &mut Gpu<'_>) -> Result<Next, Refusal> {
        if self.fails {
            return Err("The probe failed.".into());
        }
        if self.still {
            return Ok(Next::Rest);
        }
        let woken = self.woken.load(Ordering::Relaxed);
        gpu.pass([self.tint, if woken { 1.0 } else { 0.0 }, 0.0, 1.0], |_| {})?;
        Ok(self.next)
    }
}

/// Fills its canvas with a color, and tells the app of each one that it gets.
pub struct Paint([f32; 4]);

impl Surface for Paint {
    const ARGS: &'static [Arg] = &[Arg::color("ground"), Arg::boolean("on"), Arg::color("dot")];
    const PIPELINES: &'static [Pipeline] = &[];

    fn new(_cx: &mut Cx) -> Result<Self, Refusal> {
        Ok(Self([0.0; 4]))
    }
    fn device(&mut self, _gpu: &mut Gpu<'_>) -> Result<(), Refusal> {
        Ok(())
    }
    fn args(&mut self, args: &Args, cx: &mut Cx) -> Result<(), Refusal> {
        let (ground, dot) = (args.color("ground")?, args.color("dot")?);
        cx.send(format!("{ground:?} {dot:?}"))?;
        let shown = if args.boolean("on")? { dot } else { ground };
        self.0 = shown.map(|channel| f32::from(channel) / 255.0);
        Ok(())
    }
    fn draw(&mut self, _view: &View, gpu: &mut Gpu<'_>) -> Result<Next, Refusal> {
        gpu.pass(self.0, |_| {})?;
        Ok(Next::Rest)
    }
}

/// A surface that never starts.
pub struct Broken;

impl Surface for Broken {
    const ARGS: &'static [Arg] = &[];
    const PIPELINES: &'static [Pipeline] = &[];

    fn new(_cx: &mut Cx) -> Result<Self, Refusal> {
        Err("The probe cannot start.".into())
    }
    fn device(&mut self, _gpu: &mut Gpu<'_>) -> Result<(), Refusal> {
        Ok(())
    }
    fn draw(&mut self, _view: &View, _gpu: &mut Gpu<'_>) -> Result<Next, Refusal> {
        Ok(Next::Rest)
    }
}

/// Runs from a timer of the browser.
#[cfg(target_arch = "wasm32")]
fn later(run: impl FnOnce() + 'static) {
    use wasm_bindgen::prelude::*;
    #[wasm_bindgen]
    extern "C" {
        #[wasm_bindgen(js_name = setTimeout)]
        fn set_timeout(run: JsValue, milliseconds: i32);
    }
    set_timeout(Closure::once_into_js(run), 50);
}
#[cfg(not(target_arch = "wasm32"))]
fn later(run: impl FnOnce() + 'static) {
    run();
}
