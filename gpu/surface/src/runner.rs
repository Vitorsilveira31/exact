use crate::gpu::State;
use crate::{
    Args, Bundle, Cx, Format, Frame, Glyphs, Gpu, Handle, Input, Key, Link, Next, Phase, Pinch,
    Pointer, Refusal, Surface, Texture, View, Waker, Wheel,
};
use std::time::Duration;

/// What one frame of a [`Runner`] gives its host.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Answer {
    /// The picture to present. None leaves the last one on the display.
    pub picture: Option<Handle<Texture>>,
    /// When to ask again. [`Next::At`] is on the clock that the host passed.
    pub next: Next,
}

/// Holds one surface to the rules of [`Surface`], for a host and for [`Stage`](crate::Stage).
#[doc(hidden)]
pub struct Runner<S> {
    pub surface: S,
    cx: Cx,
    gpu: Option<State>,
    /// Whether the surface has made its resources on this device.
    made: bool,
    /// Whether the surface has the arguments that it declares.
    argued: bool,
    size: [u32; 2],
    scale: f32,
    focused: bool,
    hidden: bool,
    start: Option<Duration>,
    next: Next,
    due: bool,
    owed: bool,
    read: bool,
    /// The last sample of each contact that is down.
    contacts: Vec<Pointer>,
    hover: Option<Pointer>,
    wheel: Option<Wheel>,
    pinch: Option<Pinch>,
    keys: Vec<String>,
}

impl<S: Surface> Runner<S> {
    /// `signal` tells the host's thread that a frame is wanted. Messages leave by `link`, and
    /// `glyphs` makes what [`Cx::glyphs`] answers.
    pub fn new(
        signal: impl Fn() + Send + Sync + 'static,
        link: Link,
        glyphs: impl Fn() -> Box<dyn Glyphs> + Send + 'static,
    ) -> Result<Self, Refusal> {
        let mut cx = Cx {
            waker: Waker::new(signal, link.clone()),
            record: None,
            link,
            glyphs: Box::new(glyphs),
        };
        Ok(Self {
            surface: S::new(&mut cx)?,
            cx,
            gpu: None,
            made: false,
            argued: S::ARGS.is_empty(),
            size: [0; 2],
            scale: 1.0,
            focused: true,
            hidden: false,
            start: None,
            next: Next::Rest,
            due: true,
            owed: false,
            read: false,
            contacts: Vec::new(),
            hover: None,
            wheel: None,
            pinch: None,
            keys: Vec::new(),
        })
    }
    /// Starts on a device. Without a bundle the device compiles the WGSL.
    pub fn device(&mut self, generation: u32, format: Format, bundle: Option<&Bundle<'_>>) {
        let keys = bundle.map_or_else(Vec::new, |bundle| bundle.keys.clone());
        self.gpu = Some(State::new(generation, format, keys));
        self.made = false;
        self.due = true;
    }
    pub fn args(&mut self, args: &Args) -> Result<(), Refusal> {
        self.argued = true;
        self.due = true;
        self.surface.args(args, &mut self.cx)
    }
    pub fn resize(&mut self, size: [u32; 2], scale: f32) {
        self.due |= (self.size, self.scale) != (size, scale);
        (self.size, self.scale) = (size, scale);
    }
    /// Delivers one event. A press while the surface is hidden or has no focus is not one,
    /// nor is the move or release of what is not held.
    pub fn input(&mut self, input: Input<'_>) {
        let away = self.hidden || !self.focused;
        match input {
            Input::Key(Key { down: true, .. }) if away => return,
            Input::Pointer(pointer) if !self.points(pointer, away) => return,
            Input::Wheel(wheel) if !self.hidden => {
                if let Some(phase) = wheel.phase
                    && !gesture(&mut self.wheel, wheel, phase)
                {
                    return;
                }
            }
            Input::Pinch(pinch) if !self.hidden => {
                if !gesture(&mut self.pinch, pinch, pinch.phase) {
                    return;
                }
            }
            Input::Wheel(_) | Input::Pinch(_) => return,
            Input::Pointer(_) | Input::Message(_) | Input::Edit(_) => {}
            Input::Key(Key { code, down: true }) => {
                if !self.keys.iter().any(|held| held == code) {
                    self.keys.push(code.into());
                }
            }
            Input::Key(Key { code, down: false }) => {
                let Some(held) = self.keys.iter().position(|held| held == code) else {
                    return;
                };
                self.keys.swap_remove(held);
            }
            Input::Visibility(visible) => return self.hide(!visible),
            Input::Focus(focused) => {
                if focused == self.focused {
                    return;
                }
                self.release();
                self.focused = focused;
            }
        }
        self.due = true;
        self.surface.input(input, &mut self.cx);
    }
    /// Whether the surface hears this sample after the ones before it.
    fn points(&mut self, pointer: Pointer, away: bool) -> bool {
        let mut contacts = self.contacts.iter();
        let held = contacts.position(|held| held.contact == pointer.contact);
        match (pointer.phase, held) {
            (Phase::Down, None) if !away => self.contacts.push(pointer),
            (Phase::Move, Some(at)) => self.contacts[at] = pointer,
            (Phase::Up | Phase::Cancel, Some(at)) => drop(self.contacts.remove(at)),
            (Phase::Hover, None) if !self.hidden => self.hover = Some(pointer),
            (Phase::Leave, _) => return self.hover.take().is_some(),
            _ => return false,
        }
        true
    }
    /// Ends what is held, since the surface will not hear its end.
    fn release(&mut self) {
        let phase = Phase::Cancel;
        while let Some(&held) = self.contacts.last() {
            self.input(Input::Pointer(Pointer { phase, ..held }));
        }
        while let Some(code) = self.keys.last().cloned() {
            let code = code.as_str();
            self.input(Input::Key(Key { code, down: false }));
        }
    }
    /// A hidden surface keeps its state and draws nothing.
    pub fn hide(&mut self, hidden: bool) {
        if self.hidden == hidden {
            return;
        }
        if hidden {
            self.release();
            let phase = Phase::Cancel;
            if let Some(held) = self.wheel {
                let (delta, phase) = ([0.0; 2], Some(phase));
                self.input(Input::Wheel(Wheel {
                    delta,
                    phase,
                    ..held
                }));
            }
            if let Some(held) = self.pinch {
                let scale = 1.0;
                self.input(Input::Pinch(Pinch {
                    scale,
                    phase,
                    ..held
                }));
            }
            if let Some(over) = self.hover {
                let phase = Phase::Leave;
                self.input(Input::Pointer(Pointer { phase, ..over }));
            }
        }
        self.hidden = hidden;
        self.surface.input(Input::Visibility(!hidden), &mut self.cx);
        self.due = true;
    }
    /// The last picture did not reach the display, so the next frame presents it again.
    pub fn skipped(&mut self) {
        self.owed = true;
    }
    /// Whether a frame waits for the arguments that the surface declares.
    pub fn lacks_args(&self) -> bool {
        !self.argued
    }
    /// Whether a frame is wanted now, whatever [`Answer::next`] said.
    pub fn wanted(&self) -> bool {
        let asked = self.cx.link.is_read(self.read) != self.read;
        !self.hidden && (self.due || self.owed || asked || self.cx.waker.woken())
    }
    /// The object that the surface published since the last call.
    pub fn record(&mut self) -> Option<String> {
        self.cx.record.take()
    }
    /// Draws if anything asks for it, once the surface has its arguments. `now` is when the
    /// display shows this frame.
    pub fn frame(&mut self, now: Duration, out: &mut Frame) -> Result<Answer, Refusal> {
        let idle = Answer {
            picture: None,
            next: Next::Rest,
        };
        let Some(gpu) = self
            .gpu
            .as_mut()
            .filter(|_| self.argued && !self.hidden && !self.size.contains(&0))
        else {
            return Ok(idle);
        };
        if !self.made {
            let mut gpu = Gpu::new(gpu, out, S::PIPELINES, None);
            gpu.declare()?;
            self.surface.device(&mut gpu)?;
            gpu.finish()?;
            self.made = true;
        }
        let start = *self.start.get_or_insert(now);
        let time = now.saturating_sub(start);
        let asked = match self.next {
            Next::Rest => false,
            Next::At(at) => time >= at,
            Next::Frame => true,
        };
        // The flag clears before the draw, so a wake during it asks for one more.
        let woken = self.cx.waker.take();
        let read = self.cx.link.take_read(self.read);
        self.due |= std::mem::replace(&mut self.read, read) != read;
        let mut shows = std::mem::take(&mut self.owed);
        if std::mem::take(&mut self.due) || woken || asked {
            let view = View {
                size: self.size,
                scale: self.scale,
                time,
                focused: self.focused,
                read,
            };
            let mut gpu = Gpu::new(gpu, out, S::PIPELINES, Some(self.size));
            self.next = self.surface.draw(&view, &mut gpu)?;
            gpu.finish()?;
            shows |= gpu.drawn;
            if let Some(rows) = gpu.described {
                self.cx.link.describe(rows);
            }
        }
        let target = gpu
            .target
            .filter(|target| shows && target.size == self.size);
        Ok(Answer {
            picture: target.map(|target| target.texture),
            next: match self.next {
                _ if self.cx.waker.woken() => Next::Frame,
                Next::At(at) => Next::At(start.saturating_add(at)),
                next => next,
            },
        })
    }
}

/// Whether a surface hears this step: a start first, then the steps after it.
fn gesture<T>(held: &mut Option<T>, step: T, phase: Phase) -> bool {
    if (phase == Phase::Down) == held.is_some() {
        return false;
    }
    *held = matches!(phase, Phase::Down | Phase::Move).then_some(step);
    true
}
