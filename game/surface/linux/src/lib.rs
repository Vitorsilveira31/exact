//! Draws an app's own `Surface` into pixels, for a library that a Linux or Windows window loads
//! (LLP 1009, LLP 1231.000 D11).
#![deny(unsafe_code)]
#![cfg(any(target_os = "linux", windows))]

#[allow(unsafe_code)]
pub mod ffi;
#[cfg(target_os = "linux")]
mod text;
#[cfg(windows)]
#[allow(unsafe_code)]
#[path = "windows.rs"]
mod text;

use exact_game_host::{
    Event, Format, Frame, FrameClock, HostTime, Input, Made, Next, Refusal, ViewFacts, WallTime,
    World,
};
use exact_game_surface::HostEvent;
use exact_gpu_device::{
    Capabilities, Command, Device, NoticeWake, ReadbackId, ReplyBody, SubmissionId,
};
use exact_gpu_surface::{self as surface, Key, Link, Phase, Pointer, Surface};
use exact_gpu_vulkan::VulkanDevice;
use ffi::Row;
use std::sync::Arc;
use std::time::{Duration, Instant};

/// A press or a key, which keeps its place among the messages. The other steps pass by the link.
pub enum DeviceEvent {
    Pointer(Pointer),
    Key { code: String, down: bool },
}
impl HostEvent for DeviceEvent {
    fn input(&self) -> Option<surface::Input<'_>> {
        Some(match self {
            Self::Pointer(pointer) => surface::Input::Pointer(*pointer),
            Self::Key { code, down } => surface::Input::Key(Key { code, down: *down }),
        })
    }
}

type Mounted = Result<Made<DeviceEvent>, Refusal>;
type Make = fn(&'static str, &'static [u8], NoticeWake, Link) -> Mounted;

pub fn make<S: Surface + 'static>(
    name: &'static str,
    shaders: &'static [u8],
    wake: NoticeWake,
    link: Link,
) -> Mounted {
    exact_game_surface::make::<S, _>(name, Some(shaders), wake, link, text::glyphs)
}

/// Writes the entry of the app's library, which opens the surfaces that the build found.
#[macro_export]
macro_rules! surface_table {
    ($($name:literal => $drawer:path => $shaders:expr),* $(,)?) => {
        /// # Safety
        /// As [`exact_linux_surface::ffi::open`].
        #[no_mangle]
        pub unsafe extern "C" fn exact_linux_surface_open_v1(
            name: *const u8,
            len: usize,
            host: $crate::ffi::Host,
        ) -> *mut $crate::ffi::Session {
            // SAFETY: The build baked the shaders that it names here.
            const ROWS: &[$crate::ffi::Row] =
                &[$(unsafe { $crate::ffi::Row::new($name, $crate::make::<$drawer>, $shaders) }),*];
            // SAFETY: The caller's guarantees are passed on unchanged.
            unsafe { $crate::ffi::open(ROWS, name, len, host) }
        }
    };
}

/// When the host asks for the next frame if nothing else happens first.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Again {
    Rest,
    /// On the display's next update.
    Frame,
    /// At this time on the clock that the host passed.
    At(u64),
}

pub struct Canvas {
    world: Box<dyn World<DeviceEvent>>,
    gpu: VulkanDevice,
    /// Holds the messages and the description for the app.
    pub link: Link,
    serial: u64,
    view: ([u32; 2], f32),
    record: Option<String>,
    pixels: Vec<u8>,
    /// The pictures copied out of the GPU so far.
    pub copies: u64,
}

fn why(refusal: Refusal) -> String {
    refusal.0
}

impl Canvas {
    /// `signal` tells the host, from any thread, to call [`Self::frame`] and [`Self::take`].
    pub fn open(
        rows: &'static [Row],
        name: &str,
        signal: Arc<dyn Fn() + Send + Sync>,
    ) -> Result<Self, String> {
        let row = rows.iter().find(|row| row.name() == name).ok_or_else(|| {
            format!("surface {name:?} has no drawer. Name its Rust type under \"surfaces\" in app.json.")
        })?;
        let link = Link::new(signal.clone());
        let wake = NoticeWake::with_signal(move || signal());
        let made = row.make(wake, link.clone()).map_err(why)?;
        let (Made::Ready { mut world, .. }
        | Made::SetAside {
            fresh: mut world, ..
        }) = made;
        let mut gpu = VulkanDevice::for_readback(Capabilities::default())?;
        world
            .shaders(Format::Rgba8Unorm, gpu.generation(), &mut |bytes| {
                row.register(&mut gpu, bytes)
            })
            .map_err(why)?;
        Ok(Self {
            world,
            gpu,
            link,
            serial: 0,
            view: ([0; 2], 0.0),
            record: None,
            pixels: Vec::new(),
            copies: 0,
        })
    }

    /// Passes the arguments that the `canvas` has now.
    pub fn args(&mut self, args: &[u8]) {
        self.link.set_args(args);
    }

    pub fn post(&mut self, at: u64, text: &str) -> Result<(), String> {
        let at = HostTime(at);
        self.world.admit(Input::Post { at, text }).map_err(why)
    }

    /// Passes a press or a key at once, and joins the other steps until the next frame.
    pub fn input(&mut self, at: u64, input: surface::Input<'_>) -> Result<(), String> {
        let event = match input {
            surface::Input::Pointer(p) if !matches!(p.phase, Phase::Hover | Phase::Leave) => {
                DeviceEvent::Pointer(p)
            }
            surface::Input::Key(Key { code, down }) => DeviceEvent::Key {
                code: code.into(),
                down,
            },
            surface::Input::Focus(focused) => {
                let at = HostTime(at);
                return self.world.admit(Input::Focus { at, focused }).map_err(why);
            }
            step => {
                self.link.step(step);
                return Ok(());
            }
        };
        let at = HostTime(at);
        self.world.admit(Input::Device { at, event }).map_err(why)
    }

    pub fn show(&mut self, shown: bool) -> Result<(), String> {
        let event = if shown { Event::Show } else { Event::Hide };
        // A surface has no save file, so nothing reads the wall clock.
        self.world.state(event, WallTime(0)).map_err(why)
    }

    /// Draws if anything asks for it. Without a new picture no pixel leaves the GPU.
    pub fn frame(
        &mut self,
        size: [u32; 2],
        scale: f32,
        began: u64,
        period: u64,
    ) -> Result<(Option<&[u8]>, Again), String> {
        if self.view != (size, scale) {
            let points = size.map(|side| side as f32 / scale);
            let safe = [0.0; 4];
            let facts = ViewFacts {
                points,
                scale,
                safe,
            };
            if self.world.view(facts).map_err(why)? != size {
                return Err("The window has no room for this canvas.".into());
            }
            self.view = (size, scale);
        }
        let mut frame = Frame {
            commands: Vec::new(),
            bytes: Vec::new(),
        };
        let clock = FrameClock {
            began: HostTime(began),
            target: HostTime(began.saturating_add(period)),
            period,
        };
        let answer = self.world.frame(clock, &mut frame);
        let answer = answer.map_err(|failed| why(failed.why))?;
        // The host has read the picture before this one.
        const READ: ReadbackId = ReadbackId::MAX;
        if let Some(texture) = answer.picture {
            self.gpu
                .return_readback(READ, std::mem::take(&mut self.pixels));
            let into = READ;
            frame.commands.push(Command::ReadTexture { texture, into });
        }
        if !frame.commands.is_empty() {
            let read = answer.picture.map(|_| READ);
            if let Some(pixels) = self.submit(&frame, read)? {
                self.pixels = pixels;
                self.copies += 1;
            }
        }
        let mut record = String::new();
        let told = self.world.record(&mut record).map_err(why)?;
        if told.sequence.is_some() {
            self.record = Some(record);
        }
        // An app edited since the build can pass other arguments. The surface keeps its own.
        for unfit in told.refused {
            eprintln!("exact: {}", why(unfit));
        }
        let again = match answer.next {
            Next::Rest => Again::Rest,
            Next::Sleep(at) => Again::At(at.0),
            Next::Frame => Again::Frame,
        };
        Ok((answer.picture.map(|_| self.pixels.as_slice()), again))
    }

    /// The newest record, if nobody took it.
    pub fn take_record(&mut self) -> Option<String> {
        self.record.take()
    }

    fn submit(
        &mut self,
        frame: &Frame,
        read: Option<ReadbackId>,
    ) -> Result<Option<Vec<u8>>, String> {
        // A cold driver can compile the pipelines during the first submission.
        let seconds = if self.serial == 0 { 30 } else { 5 };
        let deadline = Instant::now() + Duration::from_secs(seconds);
        self.serial += 1;
        let id = SubmissionId(self.serial);
        self.gpu.submit(id, frame);
        let mut committed = false;
        let mut pixels = None;
        while !committed || pixels.is_some() != read.is_some() {
            let replies = self.gpu.poll();
            self.world.replies(&replies);
            let idle = replies.is_empty();
            for reply in replies.into_iter().filter(|reply| reply.submission == id) {
                match reply.body {
                    ReplyBody::Committed => committed = true,
                    ReplyBody::Readback { id, bytes, .. } if Some(id) == read => {
                        pixels = Some(bytes);
                    }
                    ReplyBody::Refused(why) => {
                        return Err(format!("command {}: {}", why.command_index, why.reason));
                    }
                    ReplyBody::Fault { reason, .. } => return Err(reason),
                    _ => {}
                }
            }
            if Instant::now() >= deadline {
                return Err("The GPU did not finish a frame in time.".into());
            }
            if idle {
                std::thread::sleep(Duration::from_micros(100));
            }
        }
        Ok(pixels)
    }
}
