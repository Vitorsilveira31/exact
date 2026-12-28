use crate::{Args, Boxes, Format, Frame, Input, Link, Next, Refusal, Rows, Runner, Surface};
use exact_gpu_device::{
    Capabilities, Command, Device, PresentTarget, Recorder, ReplyBody, Submissions, SurfaceId,
};
use std::sync::Arc;
use std::time::Duration;

const PERIOD: Duration = Duration::from_nanos(1_000_000_000 / 60);

/// Runs a surface in `cargo test`, with no GPU and a clock that the test moves. Every frame
/// passes the validation that a device makes, and [`Self::frames`] keeps its commands.
pub struct Stage<S> {
    runner: Runner<S>,
    link: Link,
    device: Recorder,
    serial: Submissions,
    now: Duration,
    /// The display's next update.
    update: Duration,
    next: Next,
}
impl<S: Surface> Stage<S> {
    /// Mounts the surface on a canvas of 320 by 240 points, at 2 pixels for each point.
    pub fn new() -> Result<Self, Refusal> {
        let link = Link::new(Arc::new(|| {}));
        let mut stage = Self {
            runner: Runner::new(|| {}, link.clone(), || Box::new(Boxes))?,
            link,
            device: Recorder::new(0, Capabilities::default()),
            serial: Submissions::default(),
            now: Duration::ZERO,
            update: Duration::ZERO,
            next: Next::Rest,
        };
        stage.resize([640, 480], 2.0);
        stage.mount(0);
        Ok(stage)
    }
    fn mount(&mut self, generation: u32) {
        self.device = Recorder::new(generation, Capabilities::default());
        self.device.attach(SurfaceId(0));
        self.runner.device(generation, Format::Bgra8Unorm, None);
    }
    /// Moves the clock, and draws at 60 frames a second whatever is asked for on the way.
    /// A surface with [`Surface::ARGS`] needs [`Self::args`] first.
    pub fn run(&mut self, time: Duration) -> Result<(), Refusal> {
        if self.runner.lacks_args() {
            return Err("Call args before run, since the surface declares ARGS.".into());
        }
        let end = self.now + time;
        loop {
            let at = match self.next {
                _ if self.runner.wanted() => self.now,
                Next::Rest => break,
                Next::At(at) => at,
                Next::Frame => self.now,
            };
            let at = at.max(self.now).max(self.update);
            if at > end {
                break;
            }
            self.now = at;
            self.update = at + PERIOD;
            self.turn()?;
        }
        self.now = end;
        Ok(())
    }
    fn turn(&mut self) -> Result<(), Refusal> {
        let mut frame = Frame {
            commands: Vec::new(),
            bytes: Vec::new(),
        };
        let answer = self.runner.frame(self.now, &mut frame)?;
        self.next = answer.next;
        if let Some(texture) = answer.picture {
            let surface = SurfaceId(0);
            let target = PresentTarget::Surface { surface, texture };
            frame.commands.push(Command::Present { target });
        }
        if !frame.commands.is_empty() {
            self.serial.submit(&mut self.device, &frame);
        }
        for reply in self.device.poll() {
            if let ReplyBody::Refused(why) = reply.body {
                return Err(format!("command {}: {}", why.command_index, why.reason).into());
            }
        }
        Ok(())
    }
    /// Passes the values that a `canvas` would. Give all of [`Surface::ARGS`].
    pub fn args(&mut self, args: &Args) -> Result<(), Refusal> {
        self.runner.args(args)
    }
    pub fn input(&mut self, input: Input<'_>) {
        self.runner.input(input);
    }
    /// Sets the canvas's size in pixels and the pixels for each point.
    pub fn resize(&mut self, size: [u32; 2], scale: f32) {
        self.runner.resize(size, scale);
    }
    pub fn hide(&mut self, hidden: bool) {
        self.runner.hide(hidden);
    }
    /// Takes the GPU away and gives a new one, with no commands kept from the old one.
    pub fn lose(&mut self) {
        self.mount(self.device.generation() + 1);
    }
    /// The frames that this device took, with the bytes that each uploaded.
    pub fn frames(&self) -> &[Frame] {
        self.device.frames()
    }
    /// The object that the surface published since the last call.
    pub fn record(&mut self) -> Option<String> {
        self.runner.record()
    }
    /// Takes the oldest message that the surface sent, as the app would.
    pub fn message(&mut self) -> Option<String> {
        self.link.take_message()
    }
    /// Takes the text that the surface described last, if it is a new one.
    pub fn description(&mut self) -> Option<String> {
        self.link.take_description()
    }
    /// The same with the places of its rows.
    pub fn rows(&mut self) -> Option<Rows> {
        self.link.take_rows()
    }
    /// Starts or stops a screen reader.
    pub fn read(&mut self, read: bool) {
        self.link.read(read);
    }
    pub fn surface(&self) -> &S {
        &self.runner.surface
    }
}
