use crate::{glyphs::Canvas, host};
use exact_gpu_device::{PresentTarget, SurfaceId};
use exact_gpu_surface::{
    Answer, Args, Command, Format, Frame, Handle, Input, Link, Next, Refusal, Runner, Surface,
    Texture,
};
use std::sync::Arc;
use std::time::Duration;

/// A surface of any type.
trait Hosted {
    fn device(&mut self, generation: u32);
    fn resize(&mut self, size: [u32; 2], scale: f32);
    fn args(&mut self, name: &str, args: &[u8]) -> Result<(), Refusal>;
    fn input(&mut self, input: Input<'_>);
    fn hide(&mut self, hidden: bool);
    fn wanted(&self) -> bool;
    fn record(&mut self) -> Option<String>;
    fn frame(&mut self, now: Duration, out: &mut Frame) -> Result<Answer, Refusal>;
}
impl<S: Surface> Hosted for Runner<S> {
    fn device(&mut self, generation: u32) {
        self.device(generation, Format::Rgba8Unorm, None);
    }
    fn resize(&mut self, size: [u32; 2], scale: f32) {
        self.resize(size, scale);
    }
    fn args(&mut self, name: &str, args: &[u8]) -> Result<(), Refusal> {
        self.args(&Args::read(name, S::ARGS, args)?)
    }
    fn input(&mut self, input: Input<'_>) {
        self.input(input);
    }
    fn hide(&mut self, hidden: bool) {
        self.hide(hidden);
    }
    fn wanted(&self) -> bool {
        !self.lacks_args() && self.wanted()
    }
    fn record(&mut self) -> Option<String> {
        self.record()
    }
    fn frame(&mut self, now: Duration, out: &mut Frame) -> Result<Answer, Refusal> {
        self.frame(now, out)
    }
}

/// The least time from one frame that [`Next`] asks for to the following one.
const STEP: Duration = Duration::from_nanos(1_000_000_000 / 120);
/// How early the display can be and still show a frame in its step.
const SLACK: Duration = Duration::from_millis(1);

/// A surface's name in `app.json` and what mounts it.
#[derive(Clone, Copy)]
pub struct Row {
    name: &'static str,
    make: fn(Link) -> Result<Box<dyn Hosted>, Refusal>,
}
pub const fn row<S: Surface + 'static>(name: &'static str) -> Row {
    Row {
        name,
        make: |link| {
            let runner = Runner::<S>::new(|| host::wake(), link, || Box::new(Canvas))?;
            Ok(Box::new(runner))
        },
    }
}

/// What [`Session::take`] left in [`Session::text`].
#[derive(Clone, Copy)]
pub(crate) enum Told {
    Nothing,
    Message,
    Record,
    Description,
}

/// One mounted surface.
pub struct Session {
    row: Row,
    link: Link,
    surface: Option<Box<dyn Hosted>>,
    /// Why the surface ended, which the next frame answers.
    failed: Option<Refusal>,
    /// Whether arguments or steps wait in `link`.
    passed: bool,
    sized: bool,
    hidden: bool,
    next: Next,
    /// When the next [`STEP`] begins, on the clock of `now`.
    step: Duration,
    picture: Option<Handle<Texture>>,
    frame: Frame,
    /// What a call that takes text reads.
    pub(crate) input: Vec<u8>,
    /// What the last call that answers text wrote.
    pub(crate) text: String,
    pub(crate) output: Vec<u8>,
    pub(crate) now: Duration,
}
impl Session {
    pub fn new(row: Row) -> *mut Self {
        Box::into_raw(Box::new(Self {
            row,
            link: Link::new(Arc::new(|| host::wake())),
            surface: None,
            failed: None,
            passed: false,
            sized: false,
            hidden: false,
            next: Next::Rest,
            step: Duration::ZERO,
            picture: None,
            frame: Frame {
                commands: Vec::new(),
                bytes: Vec::new(),
            },
            input: Vec::new(),
            text: String::new(),
            output: Vec::new(),
            now: Duration::ZERO,
        }))
    }
    pub(crate) fn open(&mut self) {
        std::panic::set_hook(Box::new(|info| {
            let text = info.to_string();
            // SAFETY: The text lives through the call.
            unsafe { host::panicked(text.as_ptr(), text.len()) };
        }));
        match (self.row.make)(self.link.clone()) {
            Ok(surface) => self.surface = Some(surface),
            Err(why) => self.failed = Some(why),
        }
    }
    pub(crate) fn device(&mut self, generation: u32) {
        self.picture = None;
        if let Some(surface) = &mut self.surface {
            surface.device(generation);
        }
    }
    pub(crate) fn resize(&mut self, size: [u32; 2], scale: f32) {
        self.sized = !size.contains(&0);
        if let Some(surface) = &mut self.surface {
            surface.resize(size, scale);
        }
    }
    pub(crate) fn hide(&mut self, hidden: bool) {
        self.take_passed();
        self.hidden = hidden;
        if let Some(surface) = &mut self.surface {
            surface.hide(hidden);
        }
    }
    /// Keeps the newest arguments, which `input` holds.
    pub(crate) fn args(&mut self) {
        self.passed |= self.link.set_args(&self.input);
    }
    /// Keeps a hover, a wheel or a pinch step until the next frame or input.
    pub(crate) fn step(&mut self, step: Input<'_>) {
        self.link.step(step);
        self.passed = true;
    }
    pub(crate) fn hear(&mut self, input: Input<'_>) {
        self.take_passed();
        if let Some(surface) = &mut self.surface {
            surface.input(input);
        }
    }
    /// Hears the event that `event` makes of the text in `input`.
    pub(crate) fn hear_text(&mut self, event: impl for<'a> FnOnce(&'a str) -> Input<'a>) {
        let text = std::mem::take(&mut self.input);
        self.hear(event(&String::from_utf8_lossy(&text)));
    }
    fn take_passed(&mut self) {
        self.passed = false;
        let Some(surface) = &mut self.surface else {
            return;
        };
        if let Some(args) = self.link.take_args()
            && let Err(why) = surface.args(self.row.name, &args)
        {
            self.failed.get_or_insert(why);
        }
        for step in self.link.take_steps() {
            surface.input(step);
        }
    }
    /// Milliseconds on the clock of `now` at which the next frame is due. Negative for none, which
    /// is also the answer while nobody can see the surface, unless it failed. A `lost` device is
    /// made again by the next frame.
    pub(crate) fn due(&self, lost: bool) -> f64 {
        if self.failed.is_some() {
            return 0.0;
        }
        let seen = self.sized && !self.hidden;
        let Some(surface) = self.surface.as_ref().filter(|_| seen) else {
            return -1.0;
        };
        if lost || self.passed || surface.wanted() {
            return 0.0;
        }
        match self.next {
            Next::Rest => -1.0,
            Next::At(at) => at.as_secs_f64() * 1000.0,
            Next::Frame => 0.0,
        }
    }
    /// Whether a frame at `now` would only be the one that [`Next`] asked for, before its step. An
    /// event, a resize and a wake do not wait for a step.
    pub(crate) fn early(&self) -> bool {
        let wanted = self
            .surface
            .as_ref()
            .is_some_and(|surface| surface.wanted());
        let at_once = self.failed.is_some() || self.passed || wanted;
        !at_once && self.now + SLACK < self.step
    }
    /// Draws what is due. Without `present`, or when nothing was drawn, the canvas keeps what it
    /// shows, and [`Self::present`] can follow.
    pub(crate) fn draw(&mut self, present: bool) -> Result<(), Refusal> {
        self.take_passed();
        if let Some(why) = self.failed.take() {
            return Err(why);
        }
        self.frame.commands.clear();
        self.frame.bytes.clear();
        self.picture = None;
        if let Some(surface) = &mut self.surface {
            let answer = surface.frame(self.now, &mut self.frame)?;
            (self.picture, self.next) = (answer.picture, answer.next);
        }
        if self.now + SLACK >= self.step {
            self.step += STEP;
            if self.step < self.now {
                self.step = self.now + STEP;
            }
        }
        if present {
            self.show();
        }
        self.encode();
        Ok(())
    }
    pub(crate) fn pictured(&self) -> bool {
        self.picture.is_some()
    }
    /// Shows the picture of the last [`Self::draw`].
    pub(crate) fn present(&mut self) {
        self.frame.commands.clear();
        self.frame.bytes.clear();
        self.show();
        self.encode();
    }
    fn show(&mut self) {
        let surface = SurfaceId(0);
        self.frame
            .commands
            .extend(self.picture.map(|texture| Command::Present {
                target: PresentTarget::Surface { surface, texture },
            }));
    }
    fn encode(&mut self) {
        self.frame.encode_live(&mut self.output);
    }
    pub(crate) fn arena(&self) -> usize {
        self.frame.bytes.len()
    }
    /// Whether the frame makes resources, whose checks the ring waits for.
    pub(crate) fn makes(&self) -> bool {
        use Command::*;
        self.frame.commands.iter().any(|command| {
            matches!(
                command,
                CreateBuffer(..)
                    | CreateTexture(..)
                    | CreateMipTexture(..)
                    | CreateTextureView(..)
                    | CreateTextureViewMip { .. }
                    | CreateSampler(..)
                    | CreateAnisotropicSampler(..)
                    | CreateShaderModule(..)
                    | CreateBindGroupLayout(..)
                    | CreateBindGroup { .. }
                    | CreatePipelineLayout(..)
                    | CreateRenderPipeline(..)
                    | CreateComputePipeline(..)
            )
        })
    }
    /// Takes the oldest thing that the surface told the app.
    pub(crate) fn take(&mut self) -> Told {
        let record = self.surface.as_mut().and_then(|surface| surface.record());
        let (told, text) = if let Some(text) = record {
            (Told::Record, text)
        } else if let Some(text) = self.link.take_description() {
            (Told::Description, text)
        } else if let Some(text) = self.link.take_message() {
            (Told::Message, text)
        } else {
            return Told::Nothing;
        };
        self.text = text;
        told
    }
}
