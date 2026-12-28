//! One view: the scene it is given, and the parts of the page that are drawn of it.
use crate::{
    encoded::Encoded,
    fonts::{Drawn, Fonts, drawn},
    layers::Host,
};
use exact_gpu_device::{Capabilities, Format, Size};
use exact_gpu_metal::MetalDevice;
use exact_painted::{Part, Read};
use exact_scene::{KeyframeAnim, Revision, Snapshot, Transform, exgl};
use exact_uniform::{
    Face, Letter, LetterKey, Page, Pictures, RasterKey, Renderer, Scheme, Tiles, Vectors, Workers,
    lower_rest,
};
use exact_vector::shapes;
use objc2::rc::Retained;
use objc2_quartz_core::CALayer;
use std::collections::{HashMap, HashSet};

/// `QOS_CLASS_USER_INITIATED` of `<sys/qos.h>`, as the host's own decoder has: a person waits for
/// the pictures of a page that opens.
const USER_INITIATED: u32 = 0x19;

unsafe extern "C" {
    safe fn pthread_set_qos_class_self_np(class: u32, relative_priority: i32) -> i32;
}

/// Without it a thread is slower and nothing else changes.
fn wanted_soon() {
    let _ = pthread_set_qos_class_self_np(USER_INITIATED, 0);
}

/// The first handle of the renderer's own textures and buffers.
const FIRST: u32 = 16;

/// The number of the part that is the whole page, but for the parts beside it.
pub const PAGE: u32 = 0;

/// A part of the scene in a layer of its own. The parts share the scene and the pictures.
struct Surface {
    read: Option<Read>,
    tiles: Tiles,
    host: Host,
    /// Where the corner of the part's top is in its layer, in points. None is where the scene has it.
    corner: Option<[f32; 2]>,
    /// Whether the scene changed since `read`, and how the page of it was lowered. None when that
    /// has changed since.
    changed: bool,
    lowered: Option<(Scheme, f32)>,
    /// The parts that views of their own show, in paint order.
    apart: Vec<u32>,
    /// The pictures that it waits for.
    asked: HashSet<RasterKey>,
    /// Whether the host has placed the layers that its own are beside or in since the last refresh.
    placed: bool,
}

/// Where a scroller's content is.
#[derive(Default)]
struct Scroller {
    /// How far it has scrolled, in points.
    by: [f32; 2],
    /// How much farther its view goes than the scene says, to the left, top, right and bottom.
    wider: [f32; 4],
    /// The layer that the view moves its content with.
    layer: Option<Retained<CALayer>>,
}

pub struct View {
    scene: Snapshot,
    vectors: Vectors,
    pictures: Pictures,
    fonts: Option<Fonts>,
    workers: Workers<Encoded>,
    surfaces: HashMap<u32, Surface>,
    scrollers: HashMap<u32, Scroller>,
    /// What the view has said that it does not draw.
    said: HashSet<String>,
}

impl Surface {
    fn open(root: Retained<CALayer>) -> Result<Self, String> {
        let shader = include_bytes!(concat!(env!("OUT_DIR"), "/page.shader"));
        let shader = exact_gpu_manifest::decode_metal_manifest(shader)
            .map_err(|why| format!("{why:?}"))?
            .remove(0);
        let key = shader.reflection.key;
        let mut device = MetalDevice::new(Capabilities::default())?;
        device.register_shaders(vec![shader])?;
        Ok(Self {
            read: None,
            tiles: Tiles::new(Renderer::new(key, Format::Bgra8Unorm, FIRST)),
            host: Host::new(device, root),
            corner: None,
            changed: true,
            lowered: None,
            apart: vec![],
            asked: HashSet::new(),
            placed: false,
        })
    }

    /// How far, in points, the part is from where the scene has it.
    fn shift(&self, scene: &Snapshot, top: u32) -> [f32; 2] {
        let from = scene.window_frame(top);
        let (Some(to), Some((x, y, ..))) = (self.corner, from) else {
            return [0.; 2];
        };
        [to[0] - x, to[1] - y]
    }
}

impl View {
    pub fn open(root: Retained<CALayer>) -> Result<Self, String> {
        Ok(Self {
            scene: Snapshot::default(),
            vectors: Vectors::default(),
            pictures: Pictures::default(),
            fonts: None,
            workers: Workers::start(wanted_soon),
            surfaces: HashMap::from([(PAGE, Surface::open(root)?)]),
            scrollers: HashMap::new(),
            said: HashSet::new(),
        })
    }

    /// Shows the node `top` and what is in it in a layer of its own from now on, and leaves it out
    /// of the part around it. Without a layer, ends that.
    pub fn part(&mut self, top: u32, root: Option<Retained<CALayer>>) -> Result<(), String> {
        self.surfaces.remove(&top);
        if let Some(root) = root {
            let mut surface = Surface::open(root)?;
            surface.host.moves = self.moving().contains(&top);
            self.surfaces.insert(top, surface);
        }
        for surface in self.surfaces.values_mut() {
            (surface.changed, surface.placed) = (true, true);
        }
        Ok(())
    }

    /// The nodes that the platform moves or animates.
    pub fn moving(&self) -> Vec<u32> {
        let moved = self.scene.rows::<Transform>().values();
        let animated = self.scene.rows::<KeyframeAnim>().values();
        let animated = animated.map(|(row, _)| row.node);
        let mut nodes: Vec<u32> = moved.map(|(row, _)| row.node).chain(animated).collect();
        nodes.sort_unstable();
        nodes.dedup();
        nodes
    }

    /// Says where the corner of a part's top is in its layer, in points.
    pub fn place(&mut self, top: u32, corner: [f32; 2]) {
        let Some(surface) = self.surfaces.get_mut(&top) else {
            return;
        };
        surface.placed = true;
        if surface.corner != Some(corner) {
            (surface.corner, surface.lowered) = (Some(corner), None);
        }
    }

    /// Applies a revision of the scene. Fails when it is not based on the scene that is held, and
    /// then takes only a whole one.
    pub fn apply(&mut self, revision: &Revision) -> Result<(), String> {
        for surface in self.surfaces.values_mut() {
            surface.changed = true;
        }
        self.letters(revision);
        self.scene.apply(revision).inspect_err(|why| {
            self.scene = Snapshot::default();
            // The host answers any other failure with a whole scene.
            if revision.header.whole != 0 {
                eprintln!("The uniform renderer cannot read the scene: {why}");
            }
        })
    }

    pub fn fonts(&mut self, fonts: Fonts) {
        self.fonts = Some(fonts);
    }

    /// Takes what the revision's new lines have in the platform's fonts.
    fn letters(&mut self, revision: &Revision) {
        let Some(fonts) = &self.fonts else { return };
        for row in &revision.glyph_lines {
            let start = row.wire_offset as usize;
            let wire = revision.utf8.get(start..start + row.wire_count as usize);
            let wire = wire.and_then(|wire| std::str::from_utf8(wire).ok());
            let Some(wire) = wire.filter(|wire| !wire.is_empty()) else {
                continue;
            };
            let lent = |face| Face::of(face).platform().is_some();
            let mut any = false;
            // Applying the scene reports lines that cannot be read.
            let _ = exgl::visit_run_fonts_base64(wire, |face, _| any |= lent(face));
            let Some(text) = any.then(|| exgl::decode_base64(wire).ok()).flatten() else {
                continue;
            };
            let runs = text.lines.iter().flat_map(|line| &line.runs);
            for run in runs.filter(|run| lent(run.face_index)) {
                let mut font = None;
                for glyph in &run.glyphs {
                    let key = LetterKey {
                        face: run.face_index,
                        size: run.size_bits,
                        glyph: glyph.gid,
                    };
                    if self.pictures.find_letter(&key).is_some() {
                        continue;
                    }
                    if font.is_none() {
                        font = fonts.font(key.face, key.size);
                    }
                    let Some(font) = &font else { break };
                    let letter = match drawn(font, key.glyph) {
                        Drawn::Form(form) => Letter::Form(form.into()),
                        Drawn::Picture(picture, edges) => {
                            let source = format!("letter {key:?}");
                            let number = self.pictures.insert(&source, picture.size());
                            self.workers.insert(number, picture);
                            Letter::Picture(number, edges)
                        }
                    };
                    self.pictures.letter(key, letter);
                }
            }
        }
    }

    /// Lowers the page again at the next refresh.
    fn again(&mut self) {
        for surface in self.surfaces.values_mut() {
            surface.lowered = None;
        }
    }

    /// Gives the app's drawings, as the build encodes them.
    pub fn drawings(&mut self, catalogue: &[u8]) -> Result<(), &'static str> {
        for (site, drawing) in shapes::Drawing::read_catalogue(catalogue)? {
            self.vectors.insert(site, drawing);
        }
        self.again();
        Ok(())
    }

    pub fn picture(&mut self, source: &str, picture: Encoded) {
        let number = self.pictures.insert(source, picture.size());
        self.workers.insert(number, picture);
        self.again();
    }

    pub fn scroll(&mut self, node: u32, to: [f32; 2]) {
        self.scrollers.entry(node).or_default().by = to;
    }

    /// Shows what a scroller holds in the layer that its view moves, which goes `wider` than the
    /// scene says. Without a layer, moves it itself.
    pub fn carry(&mut self, node: u32, layer: Option<Retained<CALayer>>, wider: [f32; 4]) {
        let scroller = self.scrollers.entry(node).or_default();
        scroller.layer = layer;
        self.surfaces.values_mut().for_each(|it| it.placed = true);
        if scroller.wider != wider {
            scroller.wider = wider;
            self.again();
        }
    }

    /// Shows a part of the page as it is now, over `ground` or over what is behind its layer.
    /// Whether to call this again for the next refresh, though nothing else changes.
    pub fn refresh(
        &mut self,
        top: u32,
        size: Size,
        scale: f32,
        scheme: Scheme,
        ground: Option<[u8; 3]>,
    ) -> bool {
        // The host can show its view before the first scene.
        if self.scene.header.revision == 0 {
            return false;
        }
        let Some(mut surface) = self.surfaces.remove(&top) else {
            return false;
        };
        if surface.changed {
            let apart: Vec<u32> = self.surfaces.keys().copied().collect();
            let part = Part {
                top: (top != PAGE).then_some(top),
                apart: &apart,
            };
            match exact_painted::read_part(&self.scene, part) {
                Ok(read) => surface.read = Some(read),
                Err(why) => self.say(why),
            }
            (surface.changed, surface.lowered) = (false, None);
        }
        let shift = surface.shift(&self.scene, top);
        if surface.lowered != Some((scheme, scale)) {
            let read = surface.read.as_ref();
            let (page, refused) =
                read.map_or((None, vec![]), |read| self.page(read, shift, scheme, scale));
            let shown = page.map(|page| {
                surface.apart = page.apart.iter().map(|part| part.node).collect();
                surface.tiles.show(&page)
            });
            refused.into_iter().for_each(|why| self.say(why));
            if let Some(Err(why)) = shown {
                self.say(why);
            }
            surface.lowered = Some((scheme, scale));
        }
        self.surfaces.insert(top, surface);
        let surfaces = &mut self.surfaces;
        self.workers.give(|key, pixels| {
            let mut asked: Vec<_> = surfaces
                .values_mut()
                .filter_map(|surface| surface.asked.remove(&key).then_some(surface))
                .collect();
            let last = asked.pop();
            for surface in asked {
                surface.tiles.give(key, pixels.clone());
            }
            if let Some(surface) = last {
                surface.tiles.give(key, pixels);
            }
        });
        let (scrollers, scene) = (&self.scrollers, &self.scene);
        let scrolled = |node: u32| match scrollers.get(&node) {
            Some(Scroller { by, wider, .. }) => {
                std::array::from_fn(|i| -((by[i] + wider[i]) * scale).round() as i32)
            }
            None => [0, 0],
        };
        let surface = &surfaces[&top];
        if !surface.placed && surface.host.rests() && surface.tiles.rests(size, ground, scrolled) {
            return false;
        }
        let carrier = |node: u32| {
            let layer = scrollers.get(&node)?.layer.clone()?;
            let (x, y, ..) = scene.window_frame(node)?;
            Some((layer, [x + shift[0], y + shift[1]].map(f64::from)))
        };
        let root = |node| surfaces.get(node).map(|part| part.host.root());
        let parts: Vec<_> = surfaces[&top].apart.iter().map(root).collect();
        let surface = surfaces.get_mut(&top).expect("a part that is shown");
        surface.placed = false;
        surface.host.fit(size, scale.into());
        let tiles = &mut surface.tiles;
        let plan = surface
            .host
            .refresh(tiles, ground, scrolled, carrier, &parts);
        surface.asked.extend(&plan.wanted);
        let waits = !surface.asked.is_empty();
        let busy = plan.busy || plan.late || waits || surface.host.is_drawing();
        self.workers.ask(plan.wanted);
        busy
    }

    /// The page without what this renderer does not draw, and why.
    fn page(
        &self,
        read: &Read,
        by: [f32; 2],
        scheme: Scheme,
        scale: f32,
    ) -> (Option<Page>, Vec<String>) {
        let (pictures, vectors) = (&self.pictures, &self.vectors);
        let mut clippers = read.clippers.clone();
        for clipper in &mut clippers {
            let scroller = self.scrollers.get(&clipper.node);
            let [left, top, right, bottom] = scroller.map_or([0.; 4], |it| it.wider);
            let (x, y, width, height) = clipper.clip;
            clipper.clip = (
                x + by[0] - left,
                y + by[1] - top,
                width + left + right,
                height + top + bottom,
            );
        }
        let mut drawn = read.display.clone();
        for drawing in &mut drawn {
            drawing.rectangle.0 += by[0];
            drawing.rectangle.1 += by[1];
        }
        lower_rest(drawn, &clippers, pictures, vectors, scheme, scale)
    }

    fn say(&mut self, why: String) {
        if !self.said.contains(&why) {
            eprintln!("The uniform renderer leaves this out: {why}");
            self.said.insert(why);
        }
    }
}
