use crate::{
    Corners, Glyph, Gradient, Group, Image, Item, Outlined, Page, Quad, RasterKey, Shadow, Shape,
    atlas::{Atlas, MaskKey, Place},
    lower::{Placed, UNCLIPPED, placed},
};
use exact_gpu_device::*;
use exact_uniform_text::Mask;
use std::{
    collections::{HashMap, HashSet},
    hash::{DefaultHasher, Hash, Hasher},
    ops::Range,
};

pub const PAGE_WGSL: &str = include_str!("page.wgsl");

const STRIDE: u32 = 108;
/// How many vectors hold the places of a page. Every device's uniform buffers hold this many
/// after the viewport.
const PLACES: usize = 1023;
const UNIFORM: u64 = 16 * (1 + PLACES as u64);
/// How many instances share one test of whether they are on the screen.
const CHUNK: u32 = 64;
/// The atlas's sides in texels. The first holds over a thousand glyphs of a 34-pixel font.
const SIDES: [u32; 3] = [1024, 2048, 4096];
/// Marks an instance that shows no texels, one that shows its own texture's from their first, and
/// one that shows those at its own pixels.
const NO_MASK: u32 = u32::MAX;
const PICTURE: u32 = u32::MAX - 1;
const DRAWN: u32 = u32::MAX - 2;
/// Pictures this many screens away or nearer are wanted, and those this far or nearer kept.
const WANTED: f32 = 1.;
const KEPT: f32 = 2.;

pub fn vertex_layout() -> VertexLayout {
    let format = |location| match location {
        6 => VertexFormat::Unorm8x4,
        7 | 8 => VertexFormat::Uint32,
        _ => VertexFormat::Float32x4,
    };
    VertexLayout {
        stride: u64::from(STRIDE),
        step: VertexStep::Instance,
        attributes: (0..9u32)
            .map(|location| VertexAttribute {
                format: format(location),
                offset: u64::from(location.min(6) * 16 + location.saturating_sub(6) * 4),
                location,
            })
            .collect(),
    }
}

impl Quad {
    /// `mask` is the texel of the atlas that the quad's first pixel shows.
    fn write(&self, mask: u32, out: &mut Vec<u8>) {
        for part in [
            self.outer.edges,
            self.outer.corners.x,
            self.outer.corners.y,
            self.hole.edges,
            self.hole.corners.x,
            self.hole.corners.y,
        ] {
            out.extend(part.iter().flat_map(|value| value.to_le_bytes()));
        }
        out.extend(self.colour);
        out.extend(mask.to_le_bytes());
        out.extend(self.group.to_le_bytes());
    }
}

/// The box of a mask.
fn masked(origin: [i32; 2], group: u32, colour: [u8; 4], place: Place) -> Quad {
    let [x, y] = [0, 1].map(|i| (origin[i] + place.from[i]) as f32);
    let [width, height] = place.size.map(|side| side as f32);
    Quad {
        outer: Shape {
            edges: [x, y, x + width, y + height],
            ..Shape::default()
        },
        hole: Shape::default(),
        group,
        colour,
    }
}

impl Image {
    fn quad(&self) -> Quad {
        Quad {
            outer: self.shape,
            hole: Shape::default(),
            group: self.group,
            colour: [255; 4],
        }
    }
}

impl Gradient {
    /// The line and the ramp's length, which a gradient has in place of a hole's corners.
    fn quad(&self) -> Quad {
        Quad {
            outer: self.shape,
            hole: Shape {
                edges: [0.; 4],
                corners: Corners {
                    x: self.line.map(|part| part as f32),
                    y: [self.ramp.length as f32, 0., 0., 0.],
                },
            },
            group: self.group,
            colour: [255; 4],
        }
    }
}

impl Shadow {
    /// Which cells repeat and how large a cell is are in place of the corners of the mask's box, or
    /// of the hole that a shadow inside its box does not have.
    fn quad(&self) -> Quad {
        let ([column, row], [across, down]) = (self.middle, self.again);
        if self.inset {
            let [x, y, ..] = self.of.edges;
            let [right, down_to] = [
                self.origin[0] - x.floor() as i32,
                self.origin[1] - y.floor() as i32,
            ];
            let [width, height] = self.mask.size;
            return Quad {
                outer: self.of,
                hole: Shape {
                    edges: [0.; 4],
                    corners: Corners {
                        x: [column, row, across, down].map(|cells| cells as f32),
                        y: [
                            self.cell as f32,
                            right as f32,
                            down_to as f32,
                            (width + height * 4096) as f32,
                        ],
                    },
                },
                group: self.group,
                colour: self.colour,
            };
        }
        Quad {
            outer: Shape {
                edges: self.edges(),
                corners: Corners {
                    x: [column, row, across, down].map(|cells| cells as f32),
                    y: [self.cell as f32, 0., 0., 0.],
                },
            },
            hole: self.of,
            group: self.group,
            colour: self.colour,
        }
    }
}

/// The texture that an instance shows a part of.
#[derive(Clone, Copy, PartialEq)]
pub(crate) enum Shows {
    Atlas,
    Picture(RasterKey),
    /// What was drawn of a fade, by its index in the page.
    Fade(usize),
}

/// Consecutive instances of one group in one fade, and the box around them. What does not show
/// the atlas is alone in its own.
pub(crate) struct Chunk {
    pub instances: Range<u32>,
    pub group: usize,
    /// The group that decides which layer this is in. A fade is in one layer, with all in it.
    pub mover: usize,
    pub bounds: [f32; 4],
    pub shows: Shows,
    /// The innermost fade around it.
    pub fade: Option<usize>,
    /// How many of [`Page::apart`] it is over.
    pub over: usize,
}

/// A fade among the instances.
struct Drawn {
    /// The nearest fade around it.
    within: Option<usize>,
    /// The chunk that lays it on what is around it, if it draws anything.
    chunk: Option<usize>,
}

/// An opaque box with square corners. Where one covers the screen, nothing under it shows.
pub(crate) struct Cover {
    /// The instance after it.
    pub end: u32,
    pub group: usize,
    pub edges: [f32; 4],
    pub colour: [u8; 3],
}

/// An instance's edges, and a hash of what it draws there that no place on the atlas changes.
pub(crate) struct Mark {
    pub edges: [f32; 4],
    pub hash: u64,
}

/// The texture that a range of instances shows a part of: by its handle, or by its sheet's index.
#[derive(Clone, Copy, PartialEq)]
pub(crate) enum Texels {
    Atlas,
    Picture(u32),
    Sheet(usize),
}

type Draws = Vec<(Texels, Range<u32>)>;

/// What is drawn into a target: the colour it is cleared to, premultiplied, and ranges of
/// instances.
pub(crate) struct Pass {
    pub clear: [u8; 4],
    pub draws: Draws,
    /// What is drawn before, each into a clear sheet as large as the target. One shows only those
    /// after it, so the last is drawn first.
    pub sheets: Vec<Draws>,
}

impl Chunk {
    pub fn picture(&self) -> Option<RasterKey> {
        match self.shows {
            Shows::Picture(key) => Some(key),
            _ => None,
        }
    }

    /// Where it shows on a screen of this size.
    fn shown(&self, screen: [f32; 2], placed: &[Placed]) -> Option<[f32; 4]> {
        let Placed { offset, clip, .. } = placed[self.group];
        let edges: [f32; 4] = std::array::from_fn(|i| {
            let edge = self.bounds[i] + offset[i % 2];
            match i {
                0 | 1 => edge.max(clip[i]).max(0.),
                _ => edge.min(clip[i]).min(screen[i - 2]),
            }
        });
        (edges[0] < edges[2] && edges[1] < edges[3]).then_some(edges)
    }

    /// How far it is from where it would show, in screens. Zero when it touches there.
    fn away(&self, screen: [f32; 2], placed: &[Placed]) -> f32 {
        let Placed { offset, clip, .. } = placed[self.group];
        let axis = |axis: usize| {
            let start = self.bounds[axis] + offset[axis];
            let end = self.bounds[axis + 2] + offset[axis];
            let gap = |from: f32, to: f32| (from - end).max(start - to).max(0.);
            gap(0., screen[axis]).max(gap(clip[axis], clip[axis + 2])) / screen[axis]
        };
        axis(0).max(axis(1))
    }
}

/// Keeps a page and draws it into a texture view of one format, scrolled or not. It owns the
/// handles of each kind from `first_handle` up, so the host's own are below, and submits
/// nothing: the host submits the frames in order.
pub struct Renderer {
    key: ShaderKey,
    format: Format,
    first_handle: u32,
    /// The instance buffer's handle and how many quads it holds. A larger list takes a new
    /// buffer, because a destroyed handle cannot be used again.
    buffer: Option<(u32, u32)>,
    ready: bool,
    pub(crate) atlas: Atlas,
    /// The handle and side of the atlas's texture. A texture, its view and the bind group that
    /// shows it share one handle.
    texture: Option<(u32, u32)>,
    /// The texture of each picture that is kept, and the pixels to write into a new one.
    pictures: HashMap<RasterKey, (u32, Option<Vec<u8>>)>,
    next_texture: u32,
    pub(crate) groups: Vec<Group>,
    /// The groups that the page draws in, and those with rounded clips that cut them, in the
    /// order of the uniform buffer.
    slots: Vec<usize>,
    rounds: Vec<usize>,
    pub(crate) chunks: Vec<Chunk>,
    pub(crate) covers: Vec<Cover>,
    pub(crate) marks: Vec<Mark>,
    /// The page's fades, each after the one it is in.
    fades: Vec<Drawn>,
    /// The handle and size of each texture that fades are drawn into, and those outgrown.
    sheets: Vec<(u32, [u32; 2])>,
    outgrown: Vec<u32>,
    /// What the next frame writes: masks of the atlas, and the page's instances.
    masks: Vec<(Place, Mask)>,
    instances: Option<Vec<u8>>,
    /// An empty frame that holds memory.
    spare: Frame,
    /// The uniform buffer's bytes as last written.
    uniform: Vec<u8>,
}

/// What an item draws, without the group it is in.
fn hash(item: &Item) -> u64 {
    let mut out = DefaultHasher::new();
    let mut bytes = vec![];
    match item {
        Item::Quad(quad) => Quad { group: 0, ..*quad }.write(NO_MASK, &mut bytes),
        Item::Image(image) => {
            image.key.hash(&mut out);
            Quad {
                group: 0,
                ..image.quad()
            }
            .write(PICTURE, &mut bytes);
        }
        Item::Gradient(gradient) => {
            gradient.ramp.hash(&mut out);
            Quad {
                group: 0,
                ..gradient.quad()
            }
            .write(0, &mut bytes);
        }
        Item::Shadow(shadow) => {
            shadow.mask.hash(&mut out);
            Quad {
                group: 0,
                ..shadow.quad()
            }
            .write(0, &mut bytes);
        }
        Item::Glyph(glyph) => {
            glyph.key.hash(&mut out);
            (glyph.origin, glyph.colour).hash(&mut out);
        }
        Item::Outlined(outlined) => {
            outlined.outline.hash(&mut out);
            (outlined.origin, outlined.colour).hash(&mut out);
        }
    }
    bytes.hash(&mut out);
    out.finish()
}

/// The use of a texture that the CPU writes.
const WRITTEN: TextureUsage =
    TextureUsage(TextureUsage::TEXTURE_BINDING.0 | TextureUsage::COPY_DST.0);

const EMPTY: Frame = Frame {
    commands: vec![],
    bytes: vec![],
};

/// The most bytes of a frame that are kept for the next.
const SPARE: usize = 8 << 20;
/// About as many bytes as a frame writes after its pictures.
const REST: usize = 1 << 16;

fn append(frame: &mut Frame, bytes: &[u8]) -> ByteRange {
    let offset = frame.bytes.len() as u32;
    frame.bytes.extend_from_slice(bytes);
    ByteRange {
        offset,
        length: bytes.len() as u32,
    }
}

/// Whether a group cuts something with these edges.
fn cuts(Group { clip, corners, .. }: &Group, edges: [f32; 4]) -> bool {
    let out = |i: usize, by: f32| match i {
        0 | 1 => edges[i] < clip[i] + by,
        _ => edges[i] > clip[i] - by,
    };
    // Each corner's side in x and in y, in the order of the edges.
    let sides = [[0, 1], [2, 1], [2, 3], [0, 3]];
    (0..4).any(|i| out(i, 0.))
        || (0..4).any(|i| {
            let ([x, y], [rx, ry]) = (sides[i], [corners.x[i], corners.y[i]]);
            rx > 0. && ry > 0. && out(x, rx) && out(y, ry)
        })
}

/// The nearest group around something with these edges that moves it or cuts it, from the one it
/// is in. Most boxes that clip cut nothing, and what is in them can share the group around.
fn clipping(groups: &[Group], mut group: usize, edges: [f32; 4]) -> usize {
    while group != 0 && !groups[group].scrolls && !cuts(&groups[group], edges) {
        group = groups[group].within;
    }
    group
}

/// Ends a texture with its view and bind group.
fn destroy(frame: &mut Frame, index: u32) {
    frame.commands.extend([
        Command::Destroy(Kind::BindGroup, Handle::new(index, 1)),
        Command::Destroy(Kind::TextureView, Handle::new(index, 1)),
        Command::Destroy(Kind::Texture, Handle::new(index, 1)),
    ]);
}

/// The box around both.
fn around(a: [f32; 4], b: [f32; 4]) -> [f32; 4] {
    std::array::from_fn(|i| match i {
        0 | 1 => a[i].min(b[i]),
        _ => a[i].max(b[i]),
    })
}

/// A page's instances while they are made.
struct Instances<'a> {
    page: &'a Page,
    /// Where each group is in `slots`.
    slot: Vec<Option<u32>>,
    slots: Vec<usize>,
    data: Vec<u8>,
    chunks: Vec<Chunk>,
    covers: Vec<Cover>,
    marks: Vec<Mark>,
    fades: Vec<Drawn>,
    /// The fades around the next item, the outermost first: which, its first instance, and the
    /// box around what is in it.
    open: Vec<(usize, u32, Option<[f32; 4]>)>,
    /// How many of [`Page::apart`] are before the next item.
    over: usize,
}

impl<'a> Instances<'a> {
    fn new(page: &'a Page) -> Self {
        Self {
            page,
            slot: vec![None; page.groups.len()],
            slots: vec![],
            data: Vec::with_capacity((page.items.len() + page.fades.len()) * STRIDE as usize),
            chunks: vec![],
            covers: vec![],
            marks: Vec::with_capacity(page.items.len() + page.fades.len()),
            fades: vec![],
            open: vec![],
            over: 0,
        }
    }

    fn next(&self) -> u32 {
        self.data.len() as u32 / STRIDE
    }

    fn open(&mut self, fade: usize) {
        self.fades.push(Drawn {
            within: self.open.last().map(|(fade, ..)| *fade),
            chunk: None,
        });
        self.open.push((fade, self.next(), None));
    }

    /// Whether the innermost open fade ends before this item.
    fn ends(&self, item: usize) -> bool {
        let last = self.open.last();
        last.is_some_and(|(fade, ..)| self.page.fades[*fade].items.end <= item)
    }

    /// Ends the innermost open fade: what was drawn of it is laid on what is around it.
    fn close(&mut self) {
        let Some((nth, first, bounds)) = self.open.pop() else {
            return;
        };
        let Some(edges) = bounds else {
            return;
        };
        let fade = &self.page.fades[nth];
        let quad = Quad {
            outer: Shape {
                edges,
                ..Shape::default()
            },
            hole: Shape::default(),
            group: fade.group,
            colour: [255, 255, 255, fade.opacity],
        };
        let mut hash = DefaultHasher::new();
        (self.next() - first, fade.opacity).hash(&mut hash);
        self.fades[nth].chunk = Some(self.chunks.len());
        self.add(quad, DRAWN, hash.finish(), Shows::Fade(nth));
    }

    fn item(&mut self, item: &Item, place: Option<Option<Place>>) {
        let (quad, mask) = match (item, place) {
            (_, Some(None)) => return,
            (
                Item::Glyph(Glyph {
                    origin,
                    group,
                    colour,
                    ..
                }),
                Some(Some(place)),
            )
            | (
                Item::Outlined(Outlined {
                    origin,
                    group,
                    colour,
                    ..
                }),
                Some(Some(place)),
            ) => (
                masked(*origin, *group, *colour, place),
                place.at[0] | place.at[1] << 16,
            ),
            (Item::Quad(quad), _) => (*quad, NO_MASK),
            (Item::Image(image), _) => (image.quad(), PICTURE),
            (Item::Gradient(gradient), Some(Some(place))) => {
                (gradient.quad(), place.at[0] | place.at[1] << 16)
            }
            (Item::Shadow(shadow), Some(Some(place))) => {
                (shadow.quad(), place.at[0] | place.at[1] << 16)
            }
            (Item::Glyph(_) | Item::Outlined(_) | Item::Gradient(_) | Item::Shadow(_), None) => {
                unreachable!("they have masks")
            }
        };
        let shows = match item {
            Item::Image(image) => Shows::Picture(image.key),
            _ => Shows::Atlas,
        };
        self.add(quad, mask, hash(item), shows);
    }

    fn add(&mut self, mut quad: Quad, mask: u32, hash: u64, shows: Shows) {
        let at = self.next();
        let edges = quad.outer.edges;
        let groups = &self.page.groups;
        self.marks.push(Mark { edges, hash });
        let fade = self.open.last_mut().map(|(fade, _, bounds)| {
            let here = reach(
                groups,
                quad.group as usize,
                self.page.fades[*fade].group,
                edges,
            );
            *bounds = Some(bounds.map_or(here, |bounds| around(bounds, here)));
            *fade
        });
        let group = clipping(groups, quad.group as usize, edges);
        quad.group = *self.slot[group].get_or_insert_with(|| {
            self.slots.push(group);
            self.slots.len() as u32 - 1
        });
        quad.write(mask, &mut self.data);
        if let (NO_MASK, None, [red, green, blue, 255]) = (mask, fade, quad.colour)
            && quad.outer.corners == Corners::default()
            && quad.hole == Shape::default()
        {
            self.covers.push(Cover {
                end: at + 1,
                group,
                edges,
                colour: [red, green, blue],
            });
        }
        let joins = |last: &Chunk| {
            (last.group, last.fade, last.over) == (group, fade, self.over)
                && last.instances.len() < CHUNK as usize
                && (last.shows, shows) == (Shows::Atlas, Shows::Atlas)
        };
        match self.chunks.last_mut() {
            Some(last) if joins(last) => {
                last.instances.end = at + 1;
                last.bounds = around(last.bounds, edges);
            }
            _ => self.chunks.push(Chunk {
                instances: at..at + 1,
                group,
                mover: match self.open.first() {
                    Some((fade, ..)) => self.page.fades[*fade].group as usize,
                    None => group,
                },
                bounds: edges,
                shows,
                fade,
                over: self.over,
            }),
        }
    }
}

/// What a box in `group` can reach, as the group `from` around it places it: its own edges, or
/// the clip that it moves in.
fn reach(groups: &[Group], mut group: usize, from: u32, mut edges: [f32; 4]) -> [f32; 4] {
    while group != from as usize {
        if group == 0 {
            return UNCLIPPED;
        }
        edges = groups[group].clip;
        group = groups[group].within;
    }
    edges
}

impl Renderer {
    /// `key` names [`PAGE_WGSL`] baked for the device.
    pub fn new(key: ShaderKey, format: Format, first_handle: u32) -> Self {
        Self {
            key,
            format,
            first_handle,
            buffer: None,
            ready: false,
            atlas: Atlas::new(SIDES[0]),
            texture: None,
            pictures: HashMap::new(),
            next_texture: first_handle,
            groups: vec![],
            slots: vec![],
            rounds: vec![],
            chunks: vec![],
            covers: vec![],
            marks: vec![],
            fades: vec![],
            sheets: vec![],
            outgrown: vec![],
            masks: vec![],
            instances: None,
            spare: EMPTY,
            uniform: vec![],
        }
    }

    /// Draws `page` from the next frame on. Fails, and then draws no page, when it has too many
    /// groups or its glyphs and vectors are more than the largest atlas holds.
    pub fn show(&mut self, page: &Page) -> Result<(), String> {
        self.chunks.clear();
        self.covers.clear();
        self.marks.clear();
        self.fades.clear();
        self.instances = None;
        self.draw_masks(&page.items)?;
        self.groups.clone_from(&page.groups);
        let mut made = Instances::new(page);
        let mut fades = page.fades.iter().enumerate().peekable();
        let mut apart = page.apart.iter().peekable();
        for (nth, item) in page.items.iter().enumerate() {
            while apart.next_if(|part| part.over <= nth).is_some() {
                made.over += 1;
            }
            while let Some((fade, _)) = fades.next_if(|(_, fade)| fade.items.start <= nth) {
                made.open(fade);
            }
            let place = MaskKey::of(item).map(|key| self.atlas.places[&key]);
            made.item(item, place);
            while made.ends(nth + 1) {
                made.close();
            }
        }
        self.slots = made.slots;
        self.rounds.clear();
        let mut seen = vec![false; page.groups.len()];
        for slot in &self.slots {
            let around = |group: &usize| Some(page.groups[*group].within);
            self.rounds.extend(
                std::iter::successors(Some(*slot), around)
                    .take_while(|group| *group != 0 && !std::mem::replace(&mut seen[*group], true))
                    .filter(|group| page.groups[*group].corners != Corners::default()),
            );
        }
        let (cut, round) = (self.slots.len(), self.rounds.len());
        if 2 * cut + 4 * round > PLACES {
            return Err(format!(
                "the page has {cut} boxes that scroll or cut their content and {round} that are rounded, more than the uniform renderer has room for; fix: draw this page with the platform's renderer",
            ));
        }
        self.chunks = made.chunks;
        self.covers = made.covers;
        self.marks = made.marks;
        self.fades = made.fades;
        self.instances = Some(made.data);
        Ok(())
    }

    /// The pictures near the screen that the renderer has no pixels for, the nearest first. The
    /// host answers each with [`Renderer::give`], from any thread it likes; until then a frame
    /// is drawn without it.
    pub fn wanted(&self, size: Size, scrolled: impl Fn(u32) -> [i32; 2]) -> Vec<RasterKey> {
        let placed = placed(&self.groups, scrolled);
        let screen = [size.width as f32, size.height as f32];
        let mut near: Vec<(f32, RasterKey)> = self
            .chunks
            .iter()
            .filter_map(|chunk| Some((chunk.away(screen, &placed), chunk.picture()?)))
            .filter(|(away, key)| *away <= WANTED && !self.pictures.contains_key(key))
            .collect();
        near.sort_by(|a, b| a.0.total_cmp(&b.0));
        let mut seen = HashSet::new();
        near.retain(|(_, key)| seen.insert(*key));
        near.into_iter().map(|(_, key)| key).collect()
    }

    /// The pixels of a picture, as [`RasterKey::resample`] makes them.
    ///
    /// # Panics
    /// When they are not as many as the key says.
    pub fn give(&mut self, key: RasterKey, pixels: Vec<u8>) {
        assert_eq!(
            pixels.len() as u64,
            key.size.map(u64::from).iter().product::<u64>() * 4
        );
        if !self.pictures.contains_key(&key) {
            self.pictures.insert(key, (self.next_texture, Some(pixels)));
            self.next_texture += 1;
        }
    }

    fn handle<K>(&self) -> Handle<K> {
        Handle::new(self.first_handle, 1)
    }

    /// The frame that clears `target` to `background`, an opaque colour, and draws the page
    /// over it. `scrolled` gives how far, in device pixels, a node's content has moved right
    /// and down. A frame that only scrolls writes the groups that moved and no instance.
    pub fn draw(
        &mut self,
        target: Handle<TextureView>,
        size: Size,
        background: [u8; 3],
        scrolled: impl Fn(u32) -> [i32; 2],
    ) -> Frame {
        let screen = [size.width as f32, size.height as f32];
        let placed = placed(&self.groups, scrolled);
        let near = self.chunks.iter().filter(|chunk| chunk.picture().is_some());
        let near = near.filter(|chunk| chunk.away(screen, &placed) <= KEPT);
        let near = near.filter_map(Chunk::picture).collect();
        let mut frame = self.begin();
        self.forget(&mut frame, &near);
        self.upload(&mut frame);
        let [red, green, blue] = background;
        let pass = self.pass(screen, &placed, 0..u32::MAX, [red, green, blue, 255]);
        self.encode(&mut frame, target, screen, &placed, pass);
        frame
    }

    /// Takes back a frame that was submitted. The next one is made in its memory: a frame that
    /// writes pictures is large, and allocators keep what is freed of that size.
    pub fn reuse(&mut self, mut frame: Frame) {
        let held = self.spare.bytes.capacity()..=SPARE;
        if held.contains(&frame.bytes.capacity()) {
            frame.commands.clear();
            frame.bytes.clear();
            self.spare = frame;
        }
    }

    /// A frame that makes what the renderer keeps and does not have yet.
    pub(crate) fn begin(&mut self) -> Frame {
        let mut frame = std::mem::replace(&mut self.spare, EMPTY);
        if !self.ready {
            self.create(&mut frame);
            self.ready = true;
        }
        if self.fades.is_empty() {
            let unused = self.sheets.drain(..).map(|(index, _)| index);
            self.outgrown.extend(unused);
        }
        for index in std::mem::take(&mut self.outgrown) {
            destroy(&mut frame, index);
        }
        let texture = self.texture(&mut frame);
        for (place, mask) in std::mem::take(&mut self.masks) {
            let bytes = append(&mut frame, &mask.coverage);
            let region = Rect {
                x: place.at[0],
                y: place.at[1],
                width: mask.width,
                height: mask.height,
            };
            let write =
                Command::WriteTexture(Handle::new(texture, 1), region, bytes, mask.width, 0);
            frame.commands.push(write);
        }
        if let Some(data) = self.instances.take().filter(|data| !data.is_empty()) {
            let buffer = self.buffer(&mut frame, data.len() as u32 / STRIDE);
            let bytes = append(&mut frame, &data);
            frame.commands.push(Command::WriteBuffer {
                buffer,
                offset: 0,
                bytes,
            });
        }
        frame
    }

    /// What a pass draws of `instances` on a target of this size, over `behind`, premultiplied.
    /// Clearing to a colour costs a GPU less than blending it over every pixel.
    pub(crate) fn pass(
        &self,
        screen: [f32; 2],
        placed: &[Placed],
        instances: Range<u32>,
        behind: [u8; 4],
    ) -> Pass {
        let cover = self.cover(screen, placed, &instances);
        let (first, clear) = cover.map_or((instances.start, behind), |cover| {
            let [red, green, blue] = cover.colour;
            (cover.end, [red, green, blue, 255])
        });
        let (draws, sheets) = self.visible(screen, placed, first..instances.end);
        Pass {
            clear,
            draws,
            sheets,
        }
    }

    /// Adds a pass to a frame that [`Renderer::begin`] made.
    pub(crate) fn encode(
        &mut self,
        frame: &mut Frame,
        target: Handle<TextureView>,
        screen: [f32; 2],
        placed: &[Placed],
        Pass {
            clear,
            draws,
            sheets,
        }: Pass,
    ) {
        self.place(frame, screen, placed);
        self.make_sheets(frame, sheets.len(), screen.map(|side| side as u32));
        for (sheet, draws) in sheets.into_iter().enumerate().rev() {
            let view = Handle::new(self.sheets[sheet].0, 1);
            self.draw_into(frame, view, [0; 4], Some(screen), draws);
        }
        self.draw_into(frame, target, clear, None, draws);
    }

    /// Makes at least so many sheets that hold a target of this size.
    fn make_sheets(&mut self, frame: &mut Frame, count: usize, size: [u32; 2]) {
        for nth in 0..count {
            let has = self.sheets.get(nth).copied();
            let has = has.filter(|(_, has)| has[0] >= size[0] && has[1] >= size[1]);
            if has.is_some() {
                continue;
            }
            let index = self.next_texture;
            self.next_texture += 1;
            match self.sheets.get_mut(nth) {
                Some(sheet) => {
                    let grown = [0, 1].map(|axis| sheet.1[axis].max(size[axis]));
                    // This frame may have drawn with the one before.
                    self.outgrown.push(sheet.0);
                    *sheet = (index, grown);
                }
                None => self.sheets.push((index, size)),
            }
            let size = self.sheets[nth].1;
            let usage = TextureUsage::TEXTURE_BINDING | TextureUsage::RENDER_ATTACHMENT;
            self.create_texture(frame, index, size, self.format, usage);
        }
    }

    /// One pass. `part` is how much of the target it draws, from the top left, if not all.
    fn draw_into(
        &self,
        frame: &mut Frame,
        target: Handle<TextureView>,
        clear: [u8; 4],
        part: Option<[f32; 2]>,
        draws: Draws,
    ) {
        let atlas = self.texture.map_or(0, |(index, _)| index);
        let draws: Vec<_> = draws
            .into_iter()
            .map(|(texels, range)| match texels {
                Texels::Atlas => (atlas, range),
                Texels::Picture(index) => (index, range),
                Texels::Sheet(sheet) => (self.sheets[sheet].0, range),
            })
            .collect();
        let mut reads: Vec<u32> = draws.iter().map(|(texture, _)| *texture).collect();
        reads.sort_unstable();
        reads.dedup();
        frame.commands.push(Command::BeginRenderPass(PassDesc {
            colors: vec![ColorAttachment {
                view: target,
                resolve: None,
                load: ColorLoad::Clear(clear.map(|part| Scalar::new(f32::from(part) / 255.))),
                store: Store::Store,
            }],
            depth: None,
            reads: reads
                .into_iter()
                .map(|index| Handle::new(index, 1))
                .collect(),
            pass: 0,
        }));
        if let (Some((buffer, _)), false) = (self.buffer, draws.is_empty()) {
            frame.commands.push(Command::SetPipeline(self.handle()));
            if let Some([width, height]) = part {
                let [zero, one, width, height] = [0., 1., width, height].map(Scalar::new);
                frame.commands.push(Command::SetViewport(Viewport {
                    x: zero,
                    y: zero,
                    width,
                    height,
                    min_depth: zero,
                    max_depth: one,
                }));
            }
            let mut bound = None;
            for (texture, Range { start, end }) in draws {
                if bound.replace(texture) != Some(texture) {
                    let group = Handle::new(texture, 1);
                    frame.commands.push(Command::SetBindGroup(0, group));
                }
                // Each range starts the buffer, because not every device draws from an
                // instance other than the first.
                let bytes = [start, end - start].map(|count| u64::from(count * STRIDE));
                frame.commands.extend([
                    Command::SetVertexBuffer(0, Handle::new(buffer, 1), bytes[0], bytes[1]),
                    Command::Draw(
                        Span { start: 0, end: 4 },
                        Span {
                            start: 0,
                            end: end - start,
                        },
                    ),
                ]);
            }
        }
        frame.commands.push(Command::EndRenderPass);
    }

    /// Writes what differs from the uniform buffer's present bytes.
    fn place(&mut self, frame: &mut Frame, screen: [f32; 2], placed: &[Placed]) {
        let mut now = Vec::with_capacity(self.uniform.len());
        let mut write = |values: [f32; 4]| now.extend(values.iter().flat_map(|v| v.to_le_bytes()));
        write([screen[0], screen[1], 0., 0.]);
        let mut starts = vec![0.; placed.len()];
        for (nth, round) in self.rounds.iter().enumerate() {
            starts[*round] = (2 * self.slots.len() + 4 * nth) as f32;
        }
        for slot in &self.slots {
            let Placed {
                offset,
                clip,
                round,
                ..
            } = placed[*slot];
            write([offset[0], offset[1], starts[round], 0.]);
            write(clip);
        }
        for round in &self.rounds {
            let Corners { x, y } = self.groups[*round].corners;
            let Placed { edges, next, .. } = placed[*round];
            for part in [edges, x, y, [starts[next], 0., 0., 0.]] {
                write(part);
            }
        }
        self.uniform.resize(now.len(), 0xff);
        let differs =
            |at: &usize| now[at * 16..at * 16 + 16] != self.uniform[at * 16..at * 16 + 16];
        let vectors = 0..now.len() / 16;
        let Some(first) = vectors.clone().find(differs) else {
            return;
        };
        let last = vectors.rev().find(differs).unwrap_or(first);
        let bytes = append(frame, &now[first * 16..last * 16 + 16]);
        frame.commands.push(Command::WriteBuffer {
            buffer: self.handle(),
            offset: first as u64 * 16,
            bytes,
        });
        self.uniform = now;
    }

    /// The uppermost box among `instances` that covers the screen.
    fn cover(&self, screen: [f32; 2], placed: &[Placed], instances: &Range<u32>) -> Option<&Cover> {
        self.covers.iter().rev().find(|cover| {
            if cover.end <= instances.start || cover.end > instances.end {
                return false;
            }
            let Placed {
                offset,
                clip,
                round,
                ..
            } = placed[cover.group];
            round == 0
                && (0..2).all(|axis| {
                    let [start, end] = [axis, axis + 2].map(|i| cover.edges[i] + offset[axis]);
                    start.max(clip[axis]) <= 0. && end.min(clip[axis + 2]) >= screen[axis]
                })
        })
    }

    /// Those of `among` whose chunks reach the screen, as few ranges as they make: what is drawn
    /// on it, and what is drawn before into each sheet.
    fn visible(
        &self,
        screen: [f32; 2],
        placed: &[Placed],
        among: Range<u32>,
    ) -> (Draws, Vec<Draws>) {
        // The sheet of each fade: the first after those of the fades around it where nothing else
        // is in its place.
        let mut sheet: Vec<Option<usize>> = vec![None; self.fades.len()];
        let mut taken: Vec<Vec<[f32; 4]>> = vec![];
        for (nth, fade) in self.fades.iter().enumerate() {
            let first = match fade.within {
                Some(around) => sheet[around].map(|around| around + 1),
                None => Some(0),
            };
            let chunk = fade.chunk.map(|chunk| &self.chunks[chunk]);
            let chunk = chunk.filter(|chunk| among.contains(&chunk.instances.start));
            let shown = chunk.and_then(|chunk| chunk.shown(screen, placed));
            let (Some(first), Some(shown)) = (first, shown) else {
                continue;
            };
            let shown: [f32; 4] = std::array::from_fn(|i| match i {
                0 | 1 => shown[i].floor(),
                _ => shown[i].ceil(),
            });
            let apart = |other: &[f32; 4]| {
                (0..2).any(|i| shown[i] >= other[i + 2] || other[i] >= shown[i + 2])
            };
            let free = (first..taken.len()).find(|at| taken[*at].iter().all(apart));
            let at = free.unwrap_or(taken.len());
            if at == taken.len() {
                taken.push(vec![]);
            }
            taken[at].push(shown);
            sheet[nth] = Some(at);
        }
        let mut out: Draws = vec![];
        let mut sheets: Vec<Draws> = vec![vec![]; taken.len()];
        for chunk in &self.chunks {
            let instances =
                chunk.instances.start.max(among.start)..chunk.instances.end.min(among.end);
            if instances.is_empty() || chunk.shown(screen, placed).is_none() {
                continue;
            }
            let texels = match chunk.shows {
                Shows::Atlas => Some(Texels::Atlas),
                Shows::Picture(key) => {
                    let known = self.pictures.get(&key);
                    known.map(|(index, _)| Texels::Picture(*index))
                }
                Shows::Fade(fade) => sheet[fade].map(Texels::Sheet),
            };
            let into = match chunk.fade {
                None => Some(&mut out),
                Some(fade) => sheet[fade].map(|sheet| &mut sheets[sheet]),
            };
            let (Some(texels), Some(into)) = (texels, into) else {
                continue;
            };
            match into.last_mut() {
                Some((last, range)) if *last == texels && range.end == instances.start => {
                    range.end = instances.end;
                }
                _ => into.push((texels, instances)),
            }
        }
        (out, sheets)
    }

    /// Gives every mask of `items` a place in the atlas. An atlas that is full starts again,
    /// with twice the side while it can grow, holding these masks alone.
    fn draw_masks(&mut self, items: &[Item]) -> Result<(), String> {
        if let Some(new) = self.atlas.add(items) {
            self.masks.extend(new);
            return Ok(());
        }
        self.masks.clear();
        let next = SIDES[2].min(self.atlas.side * 2);
        for side in SIDES.into_iter().filter(|side| *side >= next) {
            self.atlas = Atlas::new(side);
            if let Some(new) = self.atlas.add(items) {
                self.masks = new;
                return Ok(());
            }
        }
        self.atlas = Atlas::new(next);
        Err("the glyphs and vectors of this page are more than the largest atlas holds; fix: draw this page with the platform's renderer".into())
    }

    /// The handle of the atlas's texture, made again when the atlas has grown.
    fn texture(&mut self, frame: &mut Frame) -> u32 {
        let side = self.atlas.side;
        match self.texture {
            Some((index, made)) if made == side => return index,
            Some((index, _)) => destroy(frame, index),
            None => {}
        }
        let index = self.next_texture;
        self.next_texture += 1;
        self.texture = Some((index, side));
        self.create_texture(frame, index, [side; 2], Format::R8Unorm, WRITTEN);
        index
    }

    /// Lets go of the pictures that are not in `keep`.
    pub(crate) fn forget(&mut self, frame: &mut Frame, keep: &HashSet<RasterKey>) {
        self.pictures.retain(|key, (index, new)| {
            let kept = keep.contains(key);
            if !kept && new.is_none() {
                destroy(frame, *index);
            }
            kept
        });
    }

    pub(crate) fn has(&self, key: &RasterKey) -> bool {
        self.pictures.contains_key(key)
    }

    /// Writes the pictures given since the last frame.
    pub(crate) fn upload(&mut self, frame: &mut Frame) {
        let mut new: Vec<_> = self
            .pictures
            .iter_mut()
            .filter_map(|(key, (index, new))| Some((*index, key.size, new.take()?)))
            .collect();
        new.sort_unstable_by_key(|(index, ..)| *index);
        let bytes: usize = new.iter().map(|(_, _, pixels)| pixels.len()).sum();
        // What the rest of the frame writes fits too, so that the pictures are not copied again.
        frame.bytes.reserve_exact(bytes + REST);
        for (index, [width, height], pixels) in new {
            self.create_texture(frame, index, [width, height], Format::Rgba8Unorm, WRITTEN);
            let bytes = append(frame, &pixels);
            let region = Rect {
                x: 0,
                y: 0,
                width,
                height,
            };
            let write = Command::WriteTexture(Handle::new(index, 1), region, bytes, width * 4, 0);
            frame.commands.push(write);
        }
    }

    /// Makes a texture, its view and the bind group that shows it.
    fn create_texture(
        &self,
        frame: &mut Frame,
        index: u32,
        [width, height]: [u32; 2],
        format: Format,
        usage: TextureUsage,
    ) {
        let view = Handle::new(index, 1);
        frame.commands.extend([
            Command::CreateTexture(
                Handle::new(index, 1),
                TextureDesc {
                    size: Size { width, height },
                    format,
                    usage,
                    samples: SampleCount::One,
                    layers: 0,
                },
            ),
            Command::CreateTextureView(view, Handle::new(index, 1)),
            Command::CreateBindGroup(
                Handle::new(index, 1),
                self.handle(),
                vec![
                    Binding {
                        binding: 0,
                        resource: BindingResource::Buffer(self.handle(), 0, UNIFORM),
                    },
                    Binding {
                        binding: 1,
                        resource: BindingResource::Texture(view),
                    },
                ],
            ),
        ]);
    }

    /// The instance buffer, replaced by one twice as large as needed when it is too small.
    fn buffer(&mut self, frame: &mut Frame, count: u32) -> Handle<Buffer> {
        if let Some((index, holds)) = self.buffer {
            if holds >= count {
                return Handle::new(index, 1);
            }
            frame
                .commands
                .push(Command::Destroy(Kind::Buffer, Handle::new(index, 1)));
        }
        // The uniform buffer has the first handle.
        let index = self.buffer.map_or(self.first_handle, |(index, _)| index) + 1;
        let holds = count.next_power_of_two().max(64);
        self.buffer = Some((index, holds));
        frame.commands.push(Command::CreateBuffer(
            Handle::new(index, 1),
            BufferDesc {
                size: u64::from(holds) * u64::from(STRIDE),
                usage: BufferUsage::VERTEX | BufferUsage::COPY_DST,
            },
        ));
        Handle::new(index, 1)
    }

    fn create(&self, frame: &mut Frame) {
        let vertex_entry = append(frame, b"vs_main");
        let fragment_entry = Some(append(frame, b"fs_main"));
        let over = BlendComponent {
            src: BlendFactor::One,
            dst: BlendFactor::OneMinusSrcAlpha,
            operation: BlendOp::Add,
        };
        frame.commands.extend([
            Command::CreateBuffer(
                self.handle(),
                BufferDesc {
                    size: UNIFORM,
                    usage: BufferUsage::UNIFORM | BufferUsage::COPY_DST,
                },
            ),
            Command::CreateBakedShaderModule(self.handle(), self.key, Capabilities::default()),
            Command::CreateBindGroupLayout(
                self.handle(),
                vec![
                    BindingLayout {
                        binding: 0,
                        visibility: Stages::VertexFragment,
                        kind: BindingKind::Uniform,
                    },
                    BindingLayout {
                        binding: 1,
                        visibility: Stages::Fragment,
                        kind: BindingKind::Texture,
                    },
                ],
            ),
            Command::CreatePipelineLayout(self.handle(), vec![self.handle()]),
            Command::CreateRenderPipeline(
                self.handle(),
                PipelineDesc {
                    layout: self.handle(),
                    shader: self.handle(),
                    vertex_entry,
                    fragment_entry,
                    vertices: vec![vertex_layout()],
                    targets: vec![ColorTarget {
                        format: self.format,
                        blend: Some(BlendState {
                            color: over.clone(),
                            alpha: over,
                        }),
                        write_mask: 15,
                    }],
                    depth: None,
                    topology: Topology::TriangleStrip,
                    strip_index: None,
                    samples: SampleCount::One,
                    cull: Cull::None,
                    front: FrontFace::Ccw,
                },
            ),
        ]);
    }
}
