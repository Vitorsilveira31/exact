//! What a view shows as tiles: the page, a dialog or a box that moves. One GPU queue draws them all.
use crate::view::log;
use exact_gpu_device::*;
use exact_gpu_vulkan::{LayerMemory, VulkanDevice};
use exact_painted::Read;
use exact_uniform::{Layer, Place, Plan, RasterKey, Renderer, Scheme, Shape, Shows, Tiles};
use std::{
    collections::{HashMap, HashSet, VecDeque},
    ffi::c_int,
    mem,
    sync::mpsc::{Receiver, Sender, TryRecvError, channel},
};

/// The handles of a surface's renderer begin at a multiple of the second number after the first, and
/// those of the tiles of every surface at the third. The host takes a tile's as a number above zero.
const FIRST: u32 = 16;
const RANGE: u32 = 1 << 20;
const TILES: u32 = 1 << 30;
/// How many frames are kept for their memory.
const FRAMES: usize = 3;
const MANIFEST: &[u8] = include_bytes!(concat!(env!("OUT_DIR"), "/page.shader"));

unsafe extern "C" {
    // It takes any numbers. The last is how much later than others this thread runs.
    safe fn setpriority(which: c_int, who: u32, nice: c_int) -> c_int;
}

/// What the thread that has the GPU is asked for: a frame of this number, and the size of each texture
/// that it creates in memory that the host shows.
struct Work {
    number: u64,
    frame: Frame,
    new: Vec<(u32, [u32; 2])>,
}

/// What that thread tells.
enum Told {
    /// It gave the device this frame, whose memory can be used again.
    Given(Frame),
    /// The GPU has done the frame of this number, which drew into these.
    Done(u64, Vec<(u32, LayerMemory)>),
}

/// The GPU queue, which is on a thread of its own, and the tiles that it drew. What makes, fills and
/// frees memory takes milliseconds of a refresh, and only what is on the screen now is waited for.
pub struct Gpu {
    work: Sender<Work>,
    told: Receiver<Told>,
    /// The numbers of the last frame given, and of the last that the GPU has done.
    given: u64,
    done: u64,
    /// Frames that were given, for their memory.
    frames: Vec<Frame>,
    shader: ShaderKey,
    surfaces: u32,
    next: u32,
    /// The memory of each texture that the host has not taken.
    pub drawn: HashMap<u32, LayerMemory>,
    /// The textures that are gone since the host last asked what is shown.
    gone: Vec<i32>,
}

/// Gives the device each frame that is asked for, and tells when the GPU has done it, until the view
/// that asks is gone.
fn draw(device: &mut VulkanDevice, works: &Receiver<Work>, tell: &Sender<Told>) {
    let mut submissions = Submissions::default();
    // Frames that the GPU has not done, with what they draw into.
    let mut flying = vec![];
    loop {
        let work = match flying.is_empty() {
            true => works.recv().map_err(|_| TryRecvError::Disconnected),
            false => works.try_recv(),
        };
        match work {
            Ok(Work { number, frame, new }) => {
                let mut drawn = vec![];
                for (at, size) in new {
                    match LayerMemory::new(size) {
                        Ok(memory) => {
                            device.draw_into(Handle::new(at, 1), &memory);
                            drawn.push((at, memory));
                        }
                        Err(why) => log(&why),
                    }
                }
                submissions.submit(device, &frame);
                flying.push(Told::Done(number, drawn));
                if frame.bytes.capacity() > 0 {
                    let _ = tell.send(Told::Given(frame));
                }
            }
            Err(TryRecvError::Empty) => {
                device.finish();
                mem::take(&mut flying).into_iter().for_each(|done| {
                    let _ = tell.send(done);
                });
            }
            Err(TryRecvError::Disconnected) => return,
        }
        for reply in device.poll() {
            if !matches!(
                reply.body,
                ReplyBody::Committed | ReplyBody::PassTime { .. } | ReplyBody::PipelineReady(_)
            ) {
                log(&format!(
                    "The uniform renderer's GPU failed: {:?}",
                    reply.body
                ));
            }
        }
    }
}

/// What a refresh shows a surface as.
#[derive(Clone, Copy, PartialEq)]
pub struct Look {
    pub scheme: Scheme,
    pub scale: f32,
    /// How far, in CSS pixels, what it shows is moved from where the scene has it.
    pub by: [f32; 2],
    /// The colour of the box that it is for, as 0xRRGGBBAA, if the host gives one.
    pub fill: Option<u32>,
}

pub struct Surface {
    pub tiles: Tiles,
    /// Whether the scene changed since `read`, and how the page of it was lowered. None when that
    /// has changed since.
    pub changed: bool,
    pub read: Option<Read>,
    pub lowered: Option<Look>,
    /// The left, top, right and bottom of all that it shows.
    pub extent: [i32; 4],
    /// The pictures that it waits for.
    pub asked: HashSet<RasterKey>,
    /// The plans whose frames the GPU has not done, the oldest first, each with the frame's number.
    flying: VecDeque<(u64, u64)>,
    layers: Vec<Layer>,
    /// The boxes in it that surfaces of their own show.
    pub parts: Vec<Place>,
}

impl Gpu {
    pub fn open() -> Result<Self, String> {
        let shader = exact_gpu_manifest::decode_vulkan_manifest(MANIFEST)?.remove(0);
        let ((work, works), (tell, told)) = (channel(), channel());
        let (opened, opening) = channel();
        let thread = std::thread::Builder::new().name("uniform GPU".into());
        let started = thread.spawn(move || {
            // The number of `Process.THREAD_PRIORITY_URGENT_DISPLAY`, as the main thread can wait for
            // this one.
            setpriority(0, 0, -8);
            let mut device = VulkanDevice::new(Capabilities::default())
                .and_then(|mut device| device.register_manifest(MANIFEST).map(|()| device));
            let _ = opened.send(device.as_ref().err().cloned());
            if let Ok(device) = &mut device {
                draw(device, &works, &tell);
            }
        });
        started.map_err(|why| why.to_string())?;
        if let Some(why) = opening.recv().map_err(|why| why.to_string())? {
            return Err(why);
        }
        Ok(Self {
            work,
            told,
            given: 0,
            done: 0,
            frames: vec![],
            shader: shader.reflection.key,
            surfaces: 0,
            next: TILES,
            drawn: HashMap::new(),
            gone: vec![],
        })
    }

    /// Gives the thread a frame, and gives its number.
    fn give(&mut self, frame: Frame, new: Vec<(u32, [u32; 2])>) -> u64 {
        self.given += 1;
        let number = self.given;
        // The thread runs as long as this holds the other ends of its channels.
        let _ = self.work.send(Work { number, frame, new });
        number
    }

    fn hear(&mut self, told: Told) {
        match told {
            Told::Given(frame) if self.frames.len() < FRAMES => self.frames.push(frame),
            Told::Given(_) => {}
            Told::Done(number, memory) => {
                self.done = number;
                self.drawn.extend(memory);
            }
        }
    }

    /// Takes what the thread has told, and gives the number of the last frame that the GPU has done.
    fn done(&mut self) -> u64 {
        while let Ok(told) = self.told.try_recv() {
            self.hear(told);
        }
        self.done
    }

    /// Waits until the GPU has done all that was given.
    fn finish(&mut self) {
        while self.done < self.given {
            match self.told.recv() {
                Ok(told) => self.hear(told),
                Err(_) => self.done = self.given,
            }
        }
    }

    pub fn surface(&mut self) -> Surface {
        let first = FIRST + self.surfaces * RANGE;
        self.surfaces += 1;
        Surface {
            tiles: Tiles::new(Renderer::new(self.shader, Format::Rgba8Unorm, first)),
            changed: true,
            read: None,
            lowered: None,
            extent: [0; 4],
            asked: HashSet::new(),
            flying: VecDeque::new(),
            layers: vec![],
            parts: vec![],
        }
    }

    /// Lets go of the tiles of a surface that nothing shows any longer.
    pub fn clear(&mut self, surface: &mut Surface) {
        self.free(&surface.tiles.clear());
        (surface.changed, surface.lowered) = (true, None);
    }

    fn free(&mut self, views: &[Handle<TextureView>]) {
        if views.is_empty() {
            return;
        }
        let ends = views.iter().flat_map(|view| {
            self.drawn.remove(&view.index);
            self.gone.push(view.index as i32);
            [
                Command::Destroy(Kind::TextureView, Handle::new(view.index, 1)),
                Command::Destroy(Kind::Texture, Handle::new(view.index, 1)),
            ]
        });
        let ends = Frame {
            commands: ends.collect(),
            bytes: vec![],
        };
        self.give(ends, vec![]);
    }

    /// How many textures are gone since the last call, and those. A texture that is not among them can
    /// be shown again.
    pub fn gone(&mut self) -> Vec<i32> {
        let mut out = vec![self.gone.len() as i32];
        out.append(&mut self.gone);
        out
    }
}

impl Surface {
    /// Plans and draws one refresh. Gives the pictures that it waits for, and whether there is more to
    /// draw though nothing else changes.
    pub fn draw(
        &mut self,
        gpu: &mut Gpu,
        size: Size,
        ground: Option<[u8; 3]>,
        scrolled: impl Fn(u32) -> [i32; 2],
    ) -> (Vec<RasterKey>, bool) {
        let mut plan = self.draw_once(gpu, size, ground, &scrolled);
        if plan.urgent {
            // What the first plan drew shows from the second on. Boxes that move are in their new
            // places in this refresh, so what is around them is too.
            gpu.finish();
            plan = self.draw_once(gpu, size, ground, &scrolled);
        }
        (self.layers, self.parts) = (plan.layers, plan.parts);
        let more = !self.flying.is_empty() || plan.busy || plan.late;
        (plan.wanted, more)
    }

    /// Plans once, and gives the GPU what that has to draw.
    fn draw_once(
        &mut self,
        gpu: &mut Gpu,
        size: Size,
        ground: Option<[u8; 3]>,
        scrolled: impl Fn(u32) -> [i32; 2],
    ) -> Plan {
        let done = gpu.done();
        while let Some((plan, _)) = self.flying.pop_front_if(|(_, by)| *by <= done) {
            self.tiles.done(plan);
        }
        if let Some(frame) = gpu.frames.pop() {
            self.tiles.reuse(frame);
        }
        let mut new = vec![];
        let next = &mut gpu.next;
        let mut plan = self
            .tiles
            .plan(size, ground, scrolled, &mut |sides: [u32; 2]| {
                new.push((*next, sides));
                *next += 1;
                Handle::new(*next - 1, 1)
            });
        if let Some((number, mut frame)) = plan.frame.take() {
            let made = new.clone().into_iter().flat_map(|(at, [width, height])| {
                let texture = Handle::new(at, 1);
                let desc = TextureDesc {
                    size: Size { width, height },
                    format: Format::Rgba8Unorm,
                    usage: TextureUsage::RENDER_ATTACHMENT,
                    samples: SampleCount::One,
                    layers: 0,
                };
                [
                    Command::CreateTexture(texture, desc),
                    Command::CreateTextureView(Handle::new(at, 1), texture),
                ]
            });
            frame.commands.splice(0..0, made);
            self.flying.push_back((number, gpu.give(frame, new)));
        }
        gpu.free(&plan.free);
        plan
    }

    /// Shows nothing at this refresh, because it is far from the screen.
    pub fn skip(&mut self) {
        (self.layers, self.parts) = (vec![], vec![]);
    }

    /// What it shows, the lowest first. The left and top of its node in it, as the bits of floats. How
    /// many boxes in it have surfaces of their own, and for each its node, how far what it is in is
    /// moved, and its [cut](cut).
    ///
    /// Then for each layer:
    /// - how many of those boxes it is over;
    /// - how far its tiles are moved, and its [cut](cut);
    /// - how many tiles it has, and for each its edges, and its colour as 0xAARRGGBB or its texture.
    pub fn shown(&self, corner: [f32; 2]) -> Vec<i32> {
        let mut out = corner.map(|at| at.to_bits() as i32).to_vec();
        out.push(self.parts.len() as i32);
        for part in &self.parts {
            out.push(part.node as i32);
            out.extend(part.offset);
            cut(&mut out, part.clip, part.round);
        }
        for layer in &self.layers {
            out.push(layer.over as i32);
            out.extend(layer.offset);
            cut(&mut out, layer.clip, layer.round);
            out.push(layer.tiles.len() as i32);
            for tile in &layer.tiles {
                out.extend(tile.edges);
                out.push(match tile.shows {
                    Shows::Colour([red, green, blue]) => {
                        i32::from_be_bytes([255, red, green, blue])
                    }
                    Shows::Drawn(view) => view.index as i32,
                });
            }
        }
        out
    }
}

/// The left, top, right and bottom of what shows. Then 1 if a box with round corners cuts it too, with
/// that box's edges and eight radii as the bits of floats, or 0.
fn cut(out: &mut Vec<i32>, clip: [i32; 4], round: Option<Shape>) {
    out.extend(clip);
    out.push(round.is_some().into());
    if let Some(Shape { edges, corners }) = round {
        let radii = (0..4).flat_map(|at| [corners.x[at], corners.y[at]]);
        let floats = edges.into_iter().chain(radii);
        out.extend(floats.map(|float| float.to_bits() as i32));
    }
}
