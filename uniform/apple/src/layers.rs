//! Shows tiles in Core Animation's layers.
use crate::display::{self, Display};
use exact_gpu_device::*;
use exact_gpu_metal::{LayerMemory, MetalDevice};
use exact_uniform::{Layer, LayerKey, Memory, Plan, Shape, Shows, Tile, Tiles};
use objc2::rc::Retained;
use objc2_core_foundation::{CFRetained, CGPoint, CGRect, CGSize};
use objc2_core_graphics::CGColorSpace;
use objc2_quartz_core::{
    CACornerMask, CAEdgeAntialiasingMask, CALayer, CATransaction, kCAFilterLinear, kCAFilterNearest,
};
use std::{
    collections::{HashMap, VecDeque},
    time::{Duration, Instant},
};

/// Textures of the renderer have the handles below, and tiles those from here on.
const FIRST: u32 = 1 << 20;
/// How many textures wait to be drawn into again.
const IDLE: usize = 3;
/// How long the window system can read a texture after the last layer showed it. It says for up to
/// two seconds more that it uses one, as it keeps those that it has read.
const READS: Duration = Duration::from_millis(250);

/// The memory that tiles are drawn into, by the number of the texture.
struct Textures {
    held: HashMap<u32, Held>,
    idle: Vec<u32>,
    next: u32,
    /// Those whose memory the system may take once the window system no longer reads them, and when
    /// no layer showed them any more.
    leaving: Vec<(u32, Instant)>,
}

struct Held {
    memory: LayerMemory,
    size: [u32; 2],
    /// Whether its colours are those that tiles are drawn in now.
    current: bool,
    /// Whether the system may take it now.
    lent: bool,
}

impl Held {
    /// Whether it has the pixels that were drawn into it.
    fn hold(&mut self) -> bool {
        !std::mem::take(&mut self.lent) || self.memory.hold()
    }
}

impl Textures {
    /// Lets the system take what nothing reads any longer. Whether to look again later.
    fn let_go(&mut self) -> bool {
        let mut again = false;
        self.leaving.retain(|(at, since)| {
            let Some(held) = self.held.get_mut(at) else {
                return false;
            };
            if held.memory.is_in_use() && since.elapsed() < READS {
                again = true;
                return true;
            }
            held.lent = held.memory.let_go();
            false
        });
        again
    }
}

/// The textures during a plan, and what makes the new ones.
struct Planning<'a> {
    textures: &'a mut Textures,
    device: &'a mut MetalDevice,
    /// What says which colours a tile has. It is read again each time that a tile is shown, and a
    /// display's own take long to read.
    label: Option<CFRetained<CGColorSpace>>,
    made: Vec<Command>,
}

impl Memory for Planning<'_> {
    fn target(&mut self, size: [u32; 2]) -> Handle<TextureView> {
        let textures = &mut *self.textures;
        let ready = |at: &u32| {
            let held = &textures.held[at];
            held.size == size && held.current && !held.memory.is_in_use()
        };
        if let Some(at) = textures.idle.iter().position(ready) {
            let view = Handle::new(textures.idle.remove(at), 1);
            self.back(view);
            return view;
        }
        let at = textures.next;
        textures.next += 1;
        let memory = LayerMemory::new(size).unwrap();
        if let Some(space) = &self.label {
            memory.label(space).unwrap();
        }
        self.device.draw_into(Handle::new(at, 1), &memory);
        let held = Held {
            memory,
            size,
            current: true,
            lent: false,
        };
        textures.held.insert(at, held);
        let desc = TextureDesc {
            size: Size {
                width: size[0],
                height: size[1],
            },
            format: Format::Bgra8Unorm,
            usage: TextureUsage::RENDER_ATTACHMENT,
            samples: SampleCount::One,
            layers: 0,
        };
        self.made.extend([
            Command::CreateTexture(Handle::new(at, 1), desc),
            Command::CreateTextureView(Handle::new(at, 1), Handle::new(at, 1)),
        ]);
        Handle::new(at, 1)
    }

    fn aside(&mut self, view: Handle<TextureView>) {
        self.textures.leaving.push((view.index, Instant::now()));
    }

    fn back(&mut self, view: Handle<TextureView>) -> bool {
        self.textures.leaving.retain(|(at, _)| *at != view.index);
        let held = self.textures.held.get_mut(&view.index);
        held.expect("a texture of a tile").hold()
    }
}

/// The layers that show one layer of the page: `body` in `round` in `clip`, which is `beside` one
/// of the host's or in the root.
struct Panel {
    clip: Retained<CALayer>,
    round: Retained<CALayer>,
    body: Retained<CALayer>,
    beside: Option<Beside>,
    at: Option<([i32; 2], [i32; 4], Option<Shape>)>,
    tiles: HashMap<[i32; 2], (Retained<CALayer>, Tile)>,
}

/// A layer of a view of the host's, by which the page's own are placed.
#[derive(Clone, PartialEq)]
enum Beside {
    /// Below all that a scroller's view holds, and moved with it.
    In(Retained<CALayer>),
    /// Over a view that is in the same one as the root, or over a layer that is.
    Over(Retained<CALayer>),
}

/// Whether a layer is after another in the layer that holds both.
fn is_over(layer: &CALayer, under: &CALayer) -> bool {
    let around = layer.superlayer();
    if around.is_none() || around != under.superlayer() {
        return false;
    }
    let layers = unsafe { around.and_then(|around| around.sublayers()) };
    let mut layers = layers.iter().flatten();
    // The first of the two is the one under.
    layers
        .find(|it| &**it == layer || &**it == under)
        .as_deref()
        == Some(under)
}

/// Below every layer of the host's.
const BELOW: f64 = -((1 << 20) as f64);

/// Shows a page's tiles in layers.
pub struct Host {
    pub device: MetalDevice,
    /// Whether the platform turns or scales the root, so that its pixels are not the screen's.
    pub moves: bool,
    submissions: Submissions,
    display: Display,
    root: Retained<CALayer>,
    size: Size,
    scale: f64,
    panels: HashMap<LayerKey, Panel>,
    textures: Textures,
    /// The plans whose frames the GPU has not done, the oldest first.
    flying: VecDeque<u64>,
    waits: bool,
    /// Whether it has submitted anything since the last call of [`Self::tidy`].
    drew: bool,
}

fn layer() -> Retained<CALayer> {
    let layer = CALayer::new();
    layer.setAnchorPoint(CGPoint::ZERO);
    // SAFETY: Core Animation's names for its filters live as long as the process.
    unsafe {
        layer.setMagnificationFilter(kCAFilterNearest);
        layer.setMinificationFilter(kCAFilterNearest);
    }
    layer
}

/// Shows a tile that is turned or scaled without steps, and without a line to the next tile.
fn smooth(tile: &CALayer) {
    // SAFETY: Core Animation's names for its filters live as long as the process.
    unsafe {
        tile.setMagnificationFilter(kCAFilterLinear);
        tile.setMinificationFilter(kCAFilterLinear);
    }
    tile.setEdgeAntialiasingMask(CAEdgeAntialiasingMask::empty());
}

impl Host {
    /// Shows a page in `root`, whose sublayers nothing else changes. Its y axis runs down.
    pub fn new(device: MetalDevice, root: Retained<CALayer>) -> Self {
        root.setMasksToBounds(true);
        Self {
            device,
            moves: false,
            submissions: Submissions::default(),
            display: Display::new(FIRST),
            root,
            size: Size {
                width: 0,
                height: 0,
            },
            scale: 1.,
            panels: HashMap::new(),
            textures: Textures {
                held: HashMap::new(),
                idle: vec![],
                next: FIRST,
                leaving: vec![],
            },
            flying: VecDeque::new(),
            waits: false,
            drew: false,
        }
    }

    /// Shows a screen of `size` device pixels from the next refresh on, `scale` of them to a point.
    pub fn fit(&mut self, size: Size, scale: f64) {
        self.size = size;
        if self.scale != scale {
            self.scale = scale;
            for (_, panel) in self.panels.drain() {
                panel.clip.removeFromSuperlayer();
            }
        }
    }

    /// Draws tiles in the colours of the window from now on, which its display shows as they are.
    /// `shader` names [`DISPLAY_WGSL`](display::DISPLAY_WGSL) baked for the device.
    pub fn show_on(&mut self, display: &CGColorSpace, shader: ShaderKey) {
        let (before, bare) = self.display.space();
        let Some(ended) = self.display.set(display, shader) else {
            return;
        };
        for held in self.textures.held.values_mut() {
            if std::mem::take(&mut held.current) && bare {
                held.memory.label(&before).unwrap();
            }
        }
        // A layer reads the label with its contents.
        let tiles = self.panels.values().flat_map(|panel| panel.tiles.values());
        for (layer, tile) in tiles {
            if let Shows::Drawn(view) = tile.shows {
                // SAFETY: A layer may have no contents.
                unsafe { layer.setContents(None) };
                self.textures.held[&view.index].memory.show_in(layer);
            }
        }
        self.submit(ended);
    }

    fn submit(&mut self, commands: Vec<Command>) {
        if !commands.is_empty() {
            let bytes = vec![];
            self.draw(&Frame { commands, bytes });
        }
    }

    fn draw(&mut self, frame: &Frame) {
        self.submissions.submit(&mut self.device, frame);
        self.drew = true;
    }

    pub fn root(&self) -> Retained<CALayer> {
        self.root.clone()
    }

    /// Whether the GPU has not done all that it was given.
    pub fn is_drawing(&self) -> bool {
        !self.flying.is_empty()
    }

    fn place(&self, layer: &CALayer, edges: [i32; 4]) {
        let [left, top, right, bottom] = edges.map(|edge| f64::from(edge) / self.scale);
        layer.setPosition(CGPoint::new(left, top));
        layer.setBounds(CGRect::new(
            CGPoint::ZERO,
            CGSize::new(right - left, bottom - top),
        ));
    }

    /// Plans a refresh over `ground`, draws what it asks for and shows what is drawn.
    /// Gives the plan, whose layers are those shown. `carrier` gives the layer that a scroller's view
    /// moves and clips its content with, if any, and where that content begins in the root, in points.
    /// `parts` has the root of each of [`Page::apart`](exact_uniform::Page) that is shown.
    pub fn refresh(
        &mut self,
        tiles: &mut Tiles,
        ground: Option<[u8; 3]>,
        scrolled: impl Fn(u32) -> [i32; 2],
        carrier: impl Fn(u32) -> Option<(Retained<CALayer>, [f64; 2])>,
        parts: &[Option<Retained<CALayer>>],
    ) -> Plan {
        for reply in self.device.poll() {
            match reply.body {
                ReplyBody::Committed | ReplyBody::PassTime { .. } | ReplyBody::PipelineReady(_) => {
                }
                other => panic!("{other:?}"),
            }
        }
        while self.flying.len() > self.device.commands_in_flight() {
            tiles.done(self.flying.pop_front().unwrap());
        }
        while let Some(frame) = tiles.feed() {
            self.draw(&frame);
            tiles.reuse(frame);
        }
        let mut memory = Planning {
            textures: &mut self.textures,
            device: &mut self.device,
            label: match self.display.space() {
                (_, true) => None,
                (space, false) => Some(space),
            },
            made: vec![],
        };
        let mut plan = tiles.plan(self.size, ground, scrolled, &mut memory);
        let made = memory.made;
        if let Some((number, mut frame)) = plan.frame.take() {
            let draws = frame.commands.contains(&Command::EndRenderPass);
            let Textures { held, next, .. } = &mut self.textures;
            let size = |at| held.get(&at).map(|held: &Held| held.size);
            self.display.convert(&mut frame, size, || {
                *next += 1;
                *next - 1
            });
            frame.commands.splice(0..0, made);
            self.draw(&frame);
            if draws {
                self.flying.push_back(number);
            }
            tiles.reuse(frame);
        }
        self.show(&plan.layers, ground, carrier, parts);
        for view in &plan.free {
            self.textures.idle.push(view.index);
            self.textures.leaving.push((view.index, Instant::now()));
        }
        self.trim();
        self.waits = self.textures.let_go() || self.display.waits() || self.drew;
        plan
    }

    /// Lets the system have the memory that nothing on the screen needs. Whether to call it again
    /// a little later.
    pub fn tidy(&mut self, tiles: &mut Tiles) -> bool {
        let drew = std::mem::take(&mut self.drew);
        if self.flying.is_empty() {
            let ended = self.display.rest();
            self.submit(ended);
        }
        self.waits = self.textures.let_go() || self.display.waits() || drew;
        if !self.waits {
            self.rest(tiles);
        }
        self.waits
    }

    /// Lets go of the memory that the next frame would be made in.
    fn rest(&mut self, tiles: &mut Tiles) {
        tiles.trim();
        self.device.trim();
    }

    /// Lets the system have the memory of every tile, while none is on a screen. Uses no GPU.
    pub fn hide(&mut self, tiles: &mut Tiles) {
        tiles.hide(&mut Planning {
            textures: &mut self.textures,
            device: &mut self.device,
            label: None,
            made: vec![],
        });
        self.rest(tiles);
        // The window system reads none of them either.
        for (at, _) in self.textures.leaving.drain(..) {
            if let Some(held) = self.textures.held.get_mut(&at) {
                held.lent = held.memory.let_go();
            }
        }
        self.waits = self.display.waits();
    }

    /// Whether there is memory left that [`Self::tidy`] can let the system have.
    pub fn waits(&self) -> bool {
        self.waits
    }

    /// The view beside the root that a layer of the host's is in.
    fn sibling(&self, mut layer: Retained<CALayer>) -> Option<Retained<CALayer>> {
        let around = self.root.superlayer()?;
        loop {
            let parent = layer.superlayer()?;
            if parent == around {
                return Some(layer);
            }
            layer = parent;
        }
    }

    fn put(&self, panel: &mut Panel, beside: Option<Beside>) {
        // The host reorders its views, which can bring one over a layer that was above it.
        let stays = match &beside {
            Some(Beside::Over(layer)) => is_over(&panel.clip, layer),
            _ => panel.clip.superlayer().is_some(),
        };
        if panel.beside == beside && stays {
            return;
        }
        match &beside {
            None => self.root.addSublayer(&panel.clip),
            Some(Beside::In(layer)) => layer.addSublayer(&panel.clip),
            Some(Beside::Over(layer)) => {
                if let Some(around) = layer.superlayer() {
                    around.insertSublayer_above(&panel.clip, Some(layer));
                }
            }
        }
        (panel.beside, panel.at) = (beside, None);
    }

    fn show(
        &mut self,
        layers: &[Layer],
        ground: Option<[u8; 3]>,
        carrier: impl Fn(u32) -> Option<(Retained<CALayer>, [f64; 2])>,
        parts: &[Option<Retained<CALayer>>],
    ) {
        CATransaction::begin();
        CATransaction::setDisableActions(true);
        self.panels.retain(|key, panel| {
            let stays = layers.iter().any(|layer| layer.key == *key);
            if !stays {
                panel.clip.removeFromSuperlayer();
            }
            stays
        });
        // The view that the next layer is over, and how many parts were before the layer before it.
        let mut last: Option<Retained<CALayer>> = None;
        let mut over = 0;
        for (order, page) in layers.iter().enumerate() {
            let mut panel = self.panels.remove(&page.key).unwrap_or_else(|| {
                let (clip, round, body) = (layer(), layer(), layer());
                clip.addSublayer(&round);
                round.addSublayer(&body);
                Panel {
                    clip,
                    round,
                    body,
                    beside: None,
                    at: None,
                    tiles: HashMap::new(),
                }
            });
            if page.over != over {
                over = page.over;
                // A page that UIKit has not begun to push is in no window yet.
                let mut views = parts[..over].iter().rev().flatten();
                last = views.find_map(|root| self.sibling(root.clone())).or(last);
            }
            let carrier = carrier(page.key.node);
            let (beside, z) = match (&carrier, &last) {
                (Some((layer, _)), _) => (Some(Beside::In(layer.clone())), BELOW + order as f64),
                (None, Some(view)) => (Some(Beside::Over(view.clone())), view.zPosition()),
                (None, None) => (None, order as f64),
            };
            self.put(&mut panel, beside);
            if carrier.is_none() && last.is_some() {
                last = Some(panel.clip.clone());
            }
            panel.clip.setZPosition(z);
            // The view clips what it moves.
            let mut page = page.clone();
            if (order, page.over) == (0, 0) {
                // Only the ground is behind these, and it shows the same.
                let ground = ground.map(Shows::Colour);
                page.tiles.retain(|tile| Some(tile.shows) != ground);
            }
            if let Some((layer, begins)) = carrier {
                last = self.sibling(layer).or(last);
                page.offset = [0, 0];
                let [x, y] = begins.map(|edge| -(edge * self.scale).round() as i32);
                (page.clip, page.round) = ([x, y, x, y], None);
            }
            panel.clip.setMasksToBounds(page.clip[0] < page.clip[2]);
            let at = Some((page.offset, page.clip, page.round));
            if panel.at != at {
                let clip = page.clip;
                let round = page
                    .round
                    .map_or(clip, |it| it.edges.map(|edge| edge as i32));
                self.place(&panel.clip, clip);
                self.place(
                    &panel.round,
                    std::array::from_fn(|i| round[i] - clip[i % 2]),
                );
                let corners = page.round.unwrap_or_default().corners.x;
                let radius = corners.into_iter().fold(0., f32::max);
                let masks = [
                    CACornerMask::LayerMinXMinYCorner,
                    CACornerMask::LayerMaxXMinYCorner,
                    CACornerMask::LayerMaxXMaxYCorner,
                    CACornerMask::LayerMinXMaxYCorner,
                ];
                let round_ones = masks.into_iter().zip(corners).filter(|(_, by)| *by > 0.);
                panel.round.setMasksToBounds(radius > 0.);
                panel.round.setCornerRadius(f64::from(radius) / self.scale);
                panel
                    .round
                    .setMaskedCorners(round_ones.map(|(corner, _)| corner).collect());
                // A carried body has its place in `clip` already.
                let from = if clip[0] < clip[2] { round } else { [0; 4] };
                let by = [0, 1].map(|i| f64::from(page.offset[i] - from[i]) / self.scale);
                panel.body.setPosition(CGPoint::new(by[0], by[1]));
                panel.at = at;
            }
            panel.tiles.retain(|at, (layer, _)| {
                let stays = page.tiles.iter().any(|tile| tile.at == *at);
                if !stays {
                    layer.removeFromSuperlayer();
                }
                stays
            });
            for tile in &page.tiles {
                let held = panel.tiles.get(&tile.at);
                if held.is_some_and(|(_, held)| held == tile) {
                    continue;
                }
                let layer = held.map_or_else(
                    || {
                        let layer = layer();
                        if self.moves {
                            smooth(&layer);
                        }
                        panel.body.addSublayer(&layer);
                        layer
                    },
                    |(layer, _)| layer.clone(),
                );
                self.place(&layer, tile.edges);
                layer.setOpaque(tile.opaque);
                match tile.shows {
                    Shows::Drawn(view) => {
                        self.textures.held[&view.index].memory.show_in(&layer);
                    }
                    Shows::Colour(colour) => {
                        layer.setBackgroundColor(Some(&self.display.colour(colour)));
                        // SAFETY: A layer may have no contents.
                        unsafe { layer.setContents(None) };
                    }
                }
                panel.tiles.insert(tile.at, (layer, tile.clone()));
            }
            self.panels.insert(page.key, panel);
        }
        CATransaction::commit();
    }

    /// Ends the textures that have waited longest, past the few that a scroll takes up again.
    fn trim(&mut self) {
        let over = self.textures.idle.len().saturating_sub(IDLE);
        let commands = self.textures.idle.drain(..over).flat_map(|at| {
            self.textures.held.remove(&at);
            display::end(at)
        });
        let commands = commands.collect();
        self.submit(commands);
    }
}
