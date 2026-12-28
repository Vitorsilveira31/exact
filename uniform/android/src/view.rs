//! One view: the scene it is given, and what is drawn of it.
use crate::{
    bitmap::Bitmap,
    letters::{Drawn, Font},
    surface::{Gpu, Look, Surface},
};
use exact_gpu_device::Size;
use exact_gpu_vulkan::LayerMemory;
use exact_painted::{APART, Part};
use exact_scene::{KeyframeAnim, Kind, Revision, Snapshot, Transform, exgl};
use exact_uniform::{
    Encoded, Face, Letter, LetterKey, Picture, Pictures, Scheme, Vectors, Workers, lower_rest,
};
use exact_vector::shapes;
use std::{
    collections::{HashMap, HashSet},
    ffi::{CString, c_char, c_int},
    sync::Arc,
};

/// The number of the page among what a view shows.
const PAGE: u32 = 0;
/// How many boxes can move at once.
const MOST: usize = 1000;
/// What the host shows with a view of its own beneath the canvas.
const BENEATH: [u32; 3] = [
    Kind::Video as u32,
    Kind::WebView as u32,
    Kind::NativeView as u32,
];
/// How many surfaces keep their tiles when what they show ends, for when it comes back.
const ENDED: usize = 4;

unsafe extern "C" {
    fn __android_log_write(priority: c_int, tag: *const c_char, text: *const c_char) -> c_int;
}

pub fn log(text: &str) {
    let text = CString::new(text.replace('\0', " ")).unwrap();
    // SAFETY: Both strings end with a zero, and the log copies them.
    unsafe { __android_log_write(5, c"Exact".as_ptr(), text.as_ptr()) };
}

enum Kept {
    Bitmap(Bitmap),
    /// A PNG of this size.
    Png([u32; 2], Vec<u8>),
}

impl Encoded for Kept {
    fn decode(&self) -> Picture {
        match self {
            Self::Bitmap(bitmap) => Picture::from_premultiplied(bitmap.size, bitmap.pixels()),
            Self::Png(size, file) => Picture {
                size: *size,
                pixels: png(file).unwrap_or_else(|| vec![0; (size[0] * size[1] * 4) as usize]),
            },
        }
    }
}

/// Rows of red, green, blue and alpha.
fn png(file: &[u8]) -> Option<Vec<u8>> {
    let mut decoder = png::Decoder::new(std::io::Cursor::new(file));
    decoder.set_transformations(png::Transformations::ALPHA | png::Transformations::STRIP_16);
    let mut reader = decoder.read_info().ok()?;
    let mut pixels = vec![0; reader.output_buffer_size()?];
    let frame = reader.next_frame(&mut pixels).ok()?;
    match frame.color_type {
        png::ColorType::Rgba => Some(pixels),
        png::ColorType::GrayscaleAlpha => {
            let pairs = pixels.as_chunks::<2>().0.iter();
            Some(
                pairs
                    .flat_map(|&[grey, alpha]| [grey, grey, grey, alpha])
                    .collect(),
            )
        }
        _ => None,
    }
}

/// A box that the host moves.
#[derive(Clone, Copy)]
pub struct Moved {
    pub node: u32,
    /// How far right and down, in device pixels.
    pub by: [i32; 2],
    /// Its colour now, as 0xRRGGBBAA. A press can change it.
    pub fill: u32,
}

pub struct View {
    scene: Snapshot,
    vectors: Vectors,
    pictures: Pictures,
    workers: Workers<Kept>,
    /// The engine's faces of Android's fonts, by their index, and those that were opened.
    faces: Vec<String>,
    fonts: HashMap<u32, Option<Font>>,
    /// The app's own fonts by the names of their faces, and those that it does not have.
    own: HashMap<String, Option<Font>>,
    /// The letters that the host is to draw, and the one that it draws.
    wanted: Vec<LetterKey>,
    drawing: Option<LetterKey>,
    /// How far each scroller has scrolled, in CSS pixels.
    scrolled: HashMap<u32, [f32; 2]>,
    gpu: Gpu,
    /// The page, by [`PAGE`], and each dialog, sheet or box that moves, by its node.
    surfaces: HashMap<u32, Surface>,
    /// The surfaces of what ended, the latest last, each with the node it was for.
    ended: Vec<(u32, Surface)>,
    /// The page and each dialog or sheet, with the boxes that the host moves in it.
    roots: HashMap<u32, Vec<Moved>>,
    /// The translucent boxes around those that move. What fades together is one picture, so what
    /// moves in it needs one of its own too.
    faded: HashSet<u32>,
    /// The videos, web pages and native views, which are beneath the canvas. The host cuts a hole for
    /// each in its place among what is drawn, as it moves a box in its place.
    beneath: HashSet<u32>,
    /// What the view has said that it does not draw.
    said: HashSet<String>,
}

impl View {
    pub fn open() -> Result<Self, String> {
        Ok(Self {
            scene: Snapshot::default(),
            vectors: Vectors::default(),
            pictures: Pictures::default(),
            workers: Workers::start(|| ()),
            faces: vec![],
            fonts: HashMap::new(),
            own: HashMap::new(),
            wanted: vec![],
            drawing: None,
            scrolled: HashMap::new(),
            gpu: Gpu::open()?,
            surfaces: HashMap::new(),
            ended: vec![],
            roots: HashMap::new(),
            faded: HashSet::new(),
            beneath: HashSet::new(),
            said: HashSet::new(),
        })
    }

    /// The first of these faces that is in the app and that the host has not given.
    pub fn face<'a>(&self, faces: impl IntoIterator<Item = &'a String>) -> Option<&'a String> {
        let lacks = |face: &&String| Font::is_app(face) && !self.own.contains_key(*face);
        faces.into_iter().find(lacks)
    }

    /// Gives a font of the app, by the name of its face: its file, its number in it and its axes.
    pub fn font(&mut self, face: String, file: Option<Vec<u8>>, index: u32, axes: &str) {
        let font = file.map(|file| Font::of(Arc::new(file), index, axes));
        let font = font.unwrap_or_else(|| Err("the app has no such file".into()));
        let font = font.map_err(|why| self.say(format!("the font {face}: {why}")));
        self.own.insert(face, font.ok());
    }

    /// Takes the engine's faces from now on.
    pub fn faces(&mut self, faces: Vec<String>) {
        if !faces.starts_with(&self.faces) {
            self.fonts.clear();
            self.pictures.forget_letters();
            self.wanted.clear();
        }
        self.faces = faces;
    }

    /// Takes what the revision's new lines have in Android's fonts.
    fn letters(&mut self, revision: &Revision) {
        let mut wanted = vec![];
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
                let (face, size) = (run.face_index, run.size_bits);
                let glyphs = run.glyphs.iter().map(|glyph| glyph.gid);
                wanted.extend(glyphs.map(|glyph| LetterKey { face, size, glyph }));
            }
        }
        for key in wanted {
            if self.pictures.find_letter(&key).is_none() {
                self.letter(key);
            }
        }
    }

    fn letter(&mut self, key: LetterKey) {
        let face = Face::of(key.face).platform().expect("a face of Android");
        if !self.fonts.contains_key(&face) {
            let name = self.faces.get(face as usize);
            let font = match name.map(|name| (name, self.own.get(name))) {
                Some((_, Some(own))) => own.clone(),
                Some((name, None)) => Font::open(name).map_err(|why| self.say(why)).ok(),
                None => {
                    self.say("a font without a name".into());
                    None
                }
            };
            self.fonts.insert(face, font);
        }
        let Some(Some(font)) = self.fonts.get(&face) else {
            return;
        };
        let letter = match font.draw(key.glyph, f32::from_bits(key.size)) {
            Drawn::Form(form) => Letter::Form(form.into()),
            Drawn::Picture(file, size, edges) => {
                let number = self.pictures.insert(&format!("letter {key:?}"), size);
                self.workers.insert(number, Kept::Png(size, file));
                Letter::Picture(number, edges)
            }
            Drawn::Layers => {
                self.wanted.push(key);
                // Nothing, until the host gives it.
                Letter::Form([].into())
            }
        };
        self.pictures.letter(key, letter);
    }

    /// The glyph, the size in CSS pixels and the face of a letter that the host is to draw now.
    pub fn wanted(&mut self) -> Option<String> {
        self.drawing = self.wanted.pop();
        let key = self.drawing?;
        let face = Face::of(key.face).platform()?;
        let (size, name) = (f32::from_bits(key.size), self.faces.get(face as usize)?);
        Some(format!("{} {size} {name}", key.glyph))
    }

    /// Gives that letter: a picture of it, and its edges in CSS pixels right and down from the pen.
    pub fn draw(&mut self, bitmap: Bitmap, edges: [f32; 4]) {
        let Some(key) = self.drawing.take() else {
            return;
        };
        let source = format!("letter {key:?}");
        let number = self.pictures.insert(&source, bitmap.size);
        self.workers.insert(number, Kept::Bitmap(bitmap));
        self.pictures.letter(key, Letter::Picture(number, edges));
        self.again();
    }

    pub fn apply(&mut self, revision: &Revision) {
        self.letters(revision);
        if let Err(why) = self.scene.apply(revision) {
            self.scene = Snapshot::default();
            self.faded.clear();
            log(&format!(
                "The uniform renderer cannot read the scene: {why}"
            ));
        }
        let items = (0..self.scene.node_count()).filter_map(|at| self.scene.item_at(at));
        let beneath = items.filter(|item| BENEATH.contains(&item.node.kind));
        self.beneath = beneath.map(|item| item.node.node).collect();
        self.changed();
    }

    /// Gives the app's vector drawings, as the build encodes them for Android.
    pub fn drawings(&mut self, catalogue: &[u8]) {
        match shapes::Drawing::read_catalogue(catalogue) {
            Ok(drawings) => {
                for (site, drawing) in drawings {
                    self.vectors.insert(site, drawing);
                }
            }
            Err(why) => self.say(why.into()),
        }
        self.again();
    }

    /// Gives the picture that the scene names by `source`, or a new one of it.
    pub fn picture(&mut self, source: &str, bitmap: Bitmap) {
        self.forget(source);
        let number = self.pictures.insert(source, bitmap.size);
        self.workers.insert(number, Kept::Bitmap(bitmap));
        self.again();
    }

    /// Forgets a picture that the scene names no more.
    pub fn forget(&mut self, source: &str) {
        if let Some(number) = self.pictures.remove(source) {
            self.workers.remove(number);
        }
    }

    pub fn scroll(&mut self, node: u32, to: [f32; 2]) {
        self.scrolled.insert(node, to);
    }

    /// Shows the page for 0, or the dialog or sheet `top`, over `ground` or over what is behind it.
    /// `moves` has the boxes in it that the host moves now, or may move soon. Whether to call this
    /// again for the next refresh, though nothing else changes.
    pub fn refresh(
        &mut self,
        top: u32,
        size: Size,
        scale: f32,
        scheme: Scheme,
        ground: Option<[u8; 3]>,
        moves: Vec<Moved>,
    ) -> bool {
        // The host can show its view before the first scene.
        if self.scene.header.revision == 0 {
            return false;
        }
        if self.roots.insert(top, moves).is_none() {
            self.begin(top);
            self.changed();
        }
        self.split();
        self.take();
        let by = match self.scene.window_frame(top) {
            Some((x, y, ..)) if top != PAGE => [-x, -y],
            _ => [0.; 2],
        };
        let look = Look {
            scheme,
            scale,
            by,
            fill: None,
        };
        loop {
            let busy = self.show(top, [0; 2], size, ground, look);
            // Drawing can find a translucent box around one that moves.
            if !self.split() {
                return busy || !self.wanted.is_empty();
            }
        }
    }

    /// Draws a box as the scene has it now, though the host may be about to take it away. Then
    /// [`Self::shown`] has it until the next refresh.
    pub fn still(&mut self, node: u32, size: Size) {
        let looks = self.surfaces.values().find_map(|surface| surface.lowered);
        let (Some(look), Some((x, y, ..))) = (looks, self.scene.window_frame(node)) else {
            return;
        };
        if self.surfaces.contains_key(&node) {
            return;
        }
        self.begin(node);
        let at = [x + look.by[0], y + look.by[1]].map(|at| -(at * look.scale) as i32);
        let look = Look { fill: None, ..look };
        // The pictures in it are at most this far away.
        for _ in 0..30 {
            self.take();
            if !self.show(node, at, size, None, look) {
                break;
            }
            std::thread::sleep(std::time::Duration::from_millis(1));
        }
    }

    /// Takes the pictures that the workers have made.
    fn take(&mut self) {
        let surfaces = &mut self.surfaces;
        self.workers.give(|key, pixels| {
            let asked = surfaces.values_mut();
            let mut asked = asked.filter_map(|it| it.asked.remove(&key).then_some(&mut it.tiles));
            let Some(first) = asked.next() else { return };
            asked.for_each(|tiles| tiles.give(key, pixels.clone()));
            first.give(key, pixels);
        });
    }

    /// Gives a surface of its own to each box that moves, and to no other. Whether that changed any.
    fn split(&mut self) -> bool {
        let moved = self.scene.rows::<Transform>().values();
        let animated = self.scene.rows::<KeyframeAnim>().values();
        let hosts = self.roots.values().flatten().map(|moved| moved.node);
        let mut parts: HashSet<u32> = moved
            .map(|(row, _)| row.node)
            .chain(animated.map(|(row, _)| row.node))
            .chain(hosts)
            .chain(self.faded.iter().copied())
            .chain(self.beneath.iter().copied())
            .collect();
        parts.retain(|node| {
            !self.roots.contains_key(node) && self.scene.window_frame(*node).is_some()
        });
        if parts.len() > MOST {
            self.say(format!("more than {MOST} boxes that move"));
            parts = parts.into_iter().take(MOST).collect();
        }
        let shown = |node: &&u32| !self.roots.contains_key(node);
        let shown: HashSet<u32> = self.surfaces.keys().filter(shown).copied().collect();
        if shown == parts {
            return false;
        }
        shown.difference(&parts).for_each(|node| self.finish(*node));
        parts.difference(&shown).for_each(|node| self.begin(*node));
        self.changed();
        true
    }

    fn begin(&mut self, node: u32) {
        let same = self.ended.iter().position(|(was, _)| *was == node);
        let at = same.or((self.ended.len() > ENDED).then_some(0));
        let surface = match at {
            Some(at) => self.ended.remove(at).1,
            None => self.gpu.surface(),
        };
        self.surfaces.insert(node, surface);
    }

    fn finish(&mut self, node: u32) {
        let Some(surface) = self.surfaces.remove(&node) else {
            return;
        };
        self.ended.push((node, surface));
        if let Some(at) = self.ended.len().checked_sub(ENDED + 1) {
            self.gpu.clear(&mut self.ended[at].1);
        }
    }

    /// Draws what a surface shows, and the boxes in it that move. `at` is how far it is moved, in
    /// device pixels, but for turns and scales.
    fn show(
        &mut self,
        node: u32,
        at: [i32; 2],
        size: Size,
        ground: Option<[u8; 3]>,
        look: Look,
    ) -> bool {
        let Some(mut surface) = self.surfaces.remove(&node) else {
            return false;
        };
        if surface.changed {
            let others = self.surfaces.keys().copied().filter(|&other| other != PAGE);
            let part = Part {
                top: (node != PAGE).then_some(node),
                apart: &others.collect::<Vec<_>>(),
            };
            match exact_painted::read_part(&self.scene, part) {
                Ok(read) => surface.read = Some(read),
                Err(why) => self.say(why),
            }
            (surface.changed, surface.lowered) = (false, None);
        }
        if surface.lowered != Some(look) {
            self.lower(node, &mut surface, look);
        }
        let scrolled = |node: u32| match self.scrolled.get(&node) {
            Some(by) => by.map(|by| -(by * look.scale).round() as i32),
            None => [0, 0],
        };
        let mut busy = false;
        if self.roots.contains_key(&node) || reaches(surface.extent, at, size) {
            if !self.roots.contains_key(&node) {
                surface.tiles.look_at(window(surface.extent, at, size));
            }
            let (wanted, more) = surface.draw(&mut self.gpu, size, ground, scrolled);
            surface.asked.extend(&wanted);
            self.workers.ask(wanted);
            busy = more || !surface.asked.is_empty();
        } else {
            surface.skip();
        }
        let parts = surface.parts.clone();
        self.surfaces.insert(node, surface);
        for part in parts {
            let mut moves = self.roots.values().flatten();
            let moved = moves.find(|moved| moved.node == part.node);
            let by = moved.map_or([0; 2], |moved| moved.by);
            let fill = moved.map(|moved| moved.fill);
            let at = std::array::from_fn(|i| at[i] + part.offset[i] + by[i]);
            busy |= self.show(part.node, at, size, None, Look { fill, ..look });
        }
        busy
    }

    fn lower(&mut self, node: u32, surface: &mut Surface, look: Look) {
        surface.lowered = Some(look);
        let Some(read) = &surface.read else {
            return;
        };
        let (mut display, mut clippers) = (read.display.clone(), read.clippers.clone());
        for drawing in &mut display {
            drawing.rectangle.0 += look.by[0];
            drawing.rectangle.1 += look.by[1];
            if let Some(fill) = look.fill.filter(|_| drawing.node == node) {
                let paint = drawing.paint.get_or_insert_default();
                (paint.background_light, paint.background_dark) = (fill, fill);
            }
            if drawing.unread == Some(APART) {
                let around = drawing.faded.as_deref();
                let faded = std::iter::successors(around, |faded| faded.around.as_deref());
                self.faded.extend(faded.map(|faded| faded.node));
            }
        }
        for clipper in &mut clippers {
            clipper.clip.0 += look.by[0];
            clipper.clip.1 += look.by[1];
        }
        let (pictures, vectors) = (&self.pictures, &self.vectors);
        let (page, refused) = lower_rest(
            display,
            &clippers,
            pictures,
            vectors,
            look.scheme,
            look.scale,
        );
        refused.into_iter().for_each(|why| self.say(why));
        if let Some(Err(why)) = page.map(|page| surface.tiles.show(&page)) {
            self.say(why);
        }
        surface.extent = surface.tiles.extent();
    }

    /// What the last refresh shows of the page for 0, of a dialog, or of a box that moves in one, as
    /// [`Surface::shown`] writes it.
    pub fn shown(&self, node: u32) -> Vec<i32> {
        let surface = self.surfaces.get(&node);
        let Some((surface, look)) = surface.and_then(|it| Some((it, it.lowered?))) else {
            return vec![0; 3];
        };
        let (x, y, ..) = self.scene.window_frame(node).unwrap_or_default();
        surface.shown([(x + look.by[0]) * look.scale, (y + look.by[1]) * look.scale])
    }

    /// The textures that are gone, as [`Gpu::gone`] writes them.
    pub fn gone(&mut self) -> Vec<i32> {
        self.gpu.gone()
    }

    /// Takes the memory of a tile's texture, once.
    pub fn tile(&mut self, texture: u32) -> Option<LayerMemory> {
        self.gpu.drawn.remove(&texture)
    }

    /// Forgets the page or a dialog, whose view is gone.
    pub fn end(&mut self, top: u32) {
        self.roots.remove(&top);
        self.finish(top);
        self.changed();
    }

    /// Reads the scene again for what is shown at its next refresh.
    fn changed(&mut self) {
        for surface in self.surfaces.values_mut() {
            surface.changed = true;
        }
    }

    /// Lowers what is shown again at its next refresh.
    fn again(&mut self) {
        for surface in self.surfaces.values_mut() {
            surface.lowered = None;
        }
    }

    fn say(&mut self, why: String) {
        if !self.said.contains(&why) {
            log(&format!("The uniform renderer leaves this out: {why}"));
            self.said.insert(why);
        }
    }
}

/// Whether a box that is moved is on the screen or less than one from it. A turn or a scale can take
/// it as far as its own size beyond its edges.
fn reaches(extent: [i32; 4], at: [i32; 2], size: Size) -> bool {
    let sides = [size.width, size.height].map(|side| side as i32);
    (0..2).all(|i| {
        let (from, to) = (extent[i] + at[i], extent[i + 2] + at[i]);
        let long = to - from;
        long > 0 && to + long > -sides[i] && from - long < 2 * sides[i]
    })
}

/// The left top of the screen in a surface that is moved, or of what the surface shows where that is
/// nearer.
fn window(extent: [i32; 4], at: [i32; 2], size: Size) -> [i32; 2] {
    let sides = [size.width, size.height].map(|side| side as i32);
    std::array::from_fn(|i| (-at[i]).clamp(extent[i], extent[i].max(extent[i + 2] - sides[i])))
}
