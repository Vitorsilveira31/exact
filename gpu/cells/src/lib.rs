//! A grid of text cells for a canvas that an app draws with the GPU (LLP 1009).
//!
//! A [`Surface`](exact_gpu_surface::Surface) puts [`PIPELINES`] in its own list, keeps a
//! [`Grid`], calls [`Grid::upload`] in `draw` and [`Grid::paint`] in its pass.
#![forbid(unsafe_code)]

mod atlas;
mod shapes;
mod text;

use atlas::Atlas;
use exact_gpu_surface::device::{BufferDesc, BufferUsage, Kind};
use exact_gpu_surface::{
    BindGroup, BindGroupLayout, Binding, BindingKind, BindingLayout, BindingResource, Bitmap,
    Blend, Buffer, Command, Font, Format, Glyphs, Gpu, Handle, Next, Pass, Pipeline, Pixels,
    Refusal, Stages, Topology, VertexBuffer, VertexFormat, View, wgsl,
};
use std::collections::HashMap;
use std::time::Duration;

/// Backgrounds, then glyphs. They must stay next to each other in the surface's list.
pub const PIPELINES: [Pipeline; 2] = [
    pipeline("ground", "fill", &[UNIFORM]),
    pipeline("glyph", "print", &[UNIFORM, texture(1), texture(2)]),
];
const UNIFORM: BindingLayout = BindingLayout {
    binding: 0,
    visibility: Stages::VertexFragment,
    kind: BindingKind::Uniform,
};
const fn texture(binding: u32) -> BindingLayout {
    BindingLayout {
        binding,
        visibility: Stages::Fragment,
        kind: BindingKind::Texture,
    }
}
const fn pipeline(
    vertex: &'static str,
    fragment: &'static str,
    bindings: &'static [BindingLayout],
) -> Pipeline {
    Pipeline {
        wgsl: wgsl!("cells.wgsl"),
        vertex,
        fragment,
        instance: &[
            VertexFormat::Uint32,
            VertexFormat::Unorm8x4,
            VertexFormat::Unorm8x4,
            VertexFormat::Uint32,
        ],
        bindings,
        topology: Topology::TriangleStrip,
        blend: Blend::Over,
    }
}

/// The bits of [`Cell::flags`]. Those that LLP 1211.002's packed cell has too are the same.
pub mod cell_flag {
    pub const BOLD: u32 = 1 << 2;
    pub const FAINT: u32 = 1 << 3;
    pub const ITALIC: u32 = 1 << 4;
    pub const UNDERLINE: u32 = 1 << 5;
    /// Exchanges the two colours.
    pub const REVERSE: u32 = 1 << 6;
    pub const STRIKE: u32 = 1 << 7;
    /// The character also covers the next cell, whatever that cell holds.
    pub const WIDE: u32 = 1 << 8;
}
use cell_flag::{BOLD, ITALIC, WIDE};
/// Marks the second half of a wide character in an uploaded cell.
const RIGHT: u32 = 1 << 31;
const CELL_BYTES: usize = 16;
const UNIFORM_BYTES: usize = 128;
/// Glyph numbers from here on are clusters, above every character.
const CLUSTERS: u32 = 0x11_0000;
const MAX_CLUSTERS: usize = 65_536;
/// How long a blinking cursor shows, and then hides.
const BLINK: Duration = Duration::from_millis(500);

/// One character with its colours, which are red, green, blue and alpha.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
#[repr(C)]
pub struct Cell {
    /// A `char` as a number, or what [`Grid::cluster`] gave. 0 is blank.
    pub glyph: u32,
    pub foreground: [u8; 4],
    /// Alpha 0 shows what the pass has under the grid.
    pub background: [u8; 4],
    /// Bits of [`cell_flag`].
    pub flags: u32,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Shape {
    /// Fills the cell and draws its character in the background's colour.
    Block,
    /// At the cell's left edge.
    Bar,
    Underline,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Cursor {
    pub row: usize,
    pub column: usize,
    pub shape: Shape,
    /// Goes on and off twice a second while the surface has focus. Each change is a `draw`.
    pub blinks: bool,
    pub color: [u8; 4],
}

/// The cells from `start` up to, but not including, `end`, in reading order.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Selection {
    /// Row, then column.
    pub start: [usize; 2],
    pub end: [usize; 2],
    /// Drawn over the backgrounds and under the text.
    pub color: [u8; 4],
}

/// Rows of cells. Row 0 is at the top. The public fields take effect at the next
/// [`Grid::upload`].
pub struct Grid {
    /// Where [`PIPELINES`] begins in the surface's own list.
    pub first: usize,
    /// A CSS family name.
    pub family: String,
    /// Points for each em.
    pub size: f32,
    /// The weight of text that is not bold, from 100 to 900.
    pub weight: u16,
    /// How many pixels the rows are moved up, for smooth scrolling. Give the grid one row more
    /// than fits, so that the last one can come into view.
    pub offset: f32,
    pub cursor: Option<Cursor>,
    pub selection: Option<Selection>,
    /// What the pass has under the grid. Text in a reversed cell without a background has
    /// this colour.
    pub background: [u8; 4],
    columns: usize,
    rows: usize,
    /// The rows are a ring, here and in the vertex buffer: row 0 of the screen is row `top`.
    top: usize,
    cells: Vec<Cell>,
    changed: Vec<bool>,
    retry: Vec<Retry>,
    /// The atlas and place that each uploaded cell shows.
    held: Vec<Place>,
    clusters: Vec<String>,
    numbers: HashMap<String, u32>,
    face: Option<Face>,
    made: Option<Made>,
    /// The cursor of the last upload, and since when it has been so.
    seen: (Option<Cursor>, Duration),
    told: text::Told,
}

#[derive(Clone, Copy, Default)]
struct Retry {
    /// An atlas was full. Retry only after cells change and may release places.
    full: bool,
    /// The row has a miss left for the next frame.
    pending: bool,
}

#[derive(Clone, Copy, Default)]
enum Place {
    #[default]
    Blank,
    Pending,
    Atlas(usize, u32),
}

/// The measures of the font at the display's scale, with the glyphs drawn so far.
struct Face {
    family: String,
    /// The size in pixels.
    size: f32,
    weight: u16,
    cell: [u32; 2],
    baseline: i32,
    /// How far a glyph may reach past each side of its cell.
    margin: u32,
    /// Coverage, then colour.
    atlases: [Atlas; 2],
}
impl Face {
    fn slot(&self) -> [u32; 2] {
        [self.cell[0] + 2 * self.margin, self.cell[1]]
    }
    /// The width of an underline and of a light box line.
    fn lines(&self) -> [u32; 2] {
        [(self.cell[1] + 8) / 16, (self.cell[0] + 4) / 8].map(|n| n.max(1))
    }
    /// The part of `bitmap` that one cell shows, in a slot of its own.
    fn part(&self, bitmap: &Bitmap, flags: u32) -> (usize, Vec<u8>) {
        let (atlas, bytes, pixels) = match &bitmap.pixels {
            Pixels::Alpha(pixels) => (0, 1, pixels),
            Pixels::Color(pixels) => (1, 4, pixels),
        };
        let [width, height] = self.slot().map(|n| n as usize);
        let (cell, margin) = (self.cell[0] as i32, self.margin as i32);
        // The halves of a wide character do not reach into each other.
        let (start, end) = match (flags & RIGHT != 0, flags & WIDE != 0) {
            (true, _) => (margin, width as i32),
            (_, true) => (0, margin + cell),
            _ => (0, width as i32),
        };
        let left = bitmap.left + margin - if flags & RIGHT != 0 { cell } else { 0 };
        let top = self.baseline - bitmap.top;
        let mut slot = vec![0; width * height * bytes];
        for (y, row) in pixels
            .chunks_exact(bitmap.size[0].max(1) as usize * bytes)
            .enumerate()
        {
            let y = top + y as i32;
            if y < 0 || y >= height as i32 {
                continue;
            }
            for (x, pixel) in row.chunks_exact(bytes).enumerate() {
                let x = left + x as i32;
                if x >= start && x < end {
                    let at = (y as usize * width + x as usize) * bytes;
                    slot[at..at + bytes].copy_from_slice(pixel);
                }
            }
        }
        (atlas, slot)
    }
}

/// What the grid made on one device.
struct Made {
    /// The pipelines' layouts. A new device has others.
    layouts: [Handle<BindGroupLayout>; 2],
    uniform: Handle<Buffer>,
    written: Vec<u8>,
    ground: Handle<BindGroup>,
    cells: Option<VertexBuffer>,
    /// The glyph pipeline's group, with the texture views that it binds.
    glyphs: Option<(Handle<BindGroup>, [BindingResource; 2])>,
}

impl Grid {
    /// A blank grid in the system's monospaced font at 13 points.
    pub fn new(columns: usize, rows: usize) -> Self {
        let mut grid = Self {
            first: 0,
            family: "ui-monospace".into(),
            size: 13.0,
            weight: 400,
            offset: 0.0,
            cursor: None,
            selection: None,
            background: [0, 0, 0, 255],
            columns: 0,
            rows: 0,
            top: 0,
            cells: Vec::new(),
            changed: Vec::new(),
            retry: Vec::new(),
            held: Vec::new(),
            clusters: Vec::new(),
            numbers: HashMap::new(),
            face: None,
            made: None,
            seen: (None, Duration::ZERO),
            told: text::Told::default(),
        };
        grid.resize(columns, rows);
        grid
    }
    /// Makes every cell blank in a grid of another size, of at least one cell.
    pub fn resize(&mut self, columns: usize, rows: usize) {
        (self.columns, self.rows) = (columns.max(1), rows.max(1));
        self.top = 0;
        self.cells = vec![Cell::default(); self.columns * self.rows];
        self.changed = vec![true; self.rows];
        self.retry = vec![Retry::default(); self.rows];
        // The places stay held until the next upload lets them go.
        self.held
            .resize(self.held.len().max(self.cells.len()), Place::Blank);
    }
    pub fn columns(&self) -> usize {
        self.columns
    }
    pub fn rows(&self) -> usize {
        self.rows
    }
    /// Width and height of a cell in pixels, once an upload has measured the font.
    pub fn cell(&self) -> Option<[u32; 2]> {
        self.face.as_ref().map(|face| face.cell)
    }
    /// The number to put in [`Cell::glyph`] for what a reader sees as one character. After
    /// 65,536 different ones a new one gives its first `char`.
    pub fn cluster(&mut self, text: &str) -> u32 {
        let mut chars = text.chars();
        let first = chars.next().map_or(0, u32::from);
        if chars.next().is_none() {
            return first;
        }
        if let Some(number) = self.numbers.get(text) {
            return *number;
        }
        if self.clusters.len() == MAX_CLUSTERS {
            return first;
        }
        let number = CLUSTERS + self.clusters.len() as u32;
        self.clusters.push(text.into());
        self.numbers.insert(text.into(), number);
        number
    }
    /// Replaces the cells of `row` from `column` on. Cells outside the grid are left out, and
    /// a row that does not change is not uploaded.
    pub fn set(&mut self, row: usize, column: usize, cells: &[Cell]) {
        if row >= self.rows || column >= self.columns {
            return;
        }
        let row = (self.top + row) % self.rows;
        let count = cells.len().min(self.columns - column);
        let old = &mut self.cells[row * self.columns + column..][..count];
        if old != &cells[..count] {
            old.copy_from_slice(&cells[..count]);
            self.changed[row] = true;
        }
    }
    /// Moves the rows up by `lines`, or down if it is negative. The rows that come in are
    /// blank. The cursor and the selection stay where they are on the screen.
    pub fn scroll(&mut self, lines: isize) {
        let count = lines.unsigned_abs().min(self.rows);
        let up = lines >= 0;
        if !up {
            self.top = (self.top + self.rows - count) % self.rows;
        }
        // The rows that leave are the ones that come in.
        for row in (0..count).map(|row| (self.top + row) % self.rows) {
            self.cells[row * self.columns..][..self.columns].fill(Cell::default());
            self.changed[row] = true;
        }
        if up {
            self.top = (self.top + count) % self.rows;
        }
    }

    /// Uploads what changed since the last call. Call it in `draw`, before the pass, and
    /// return the answer from `draw` unless the surface must draw sooner. While a screen reader
    /// reads the canvas it also describes the rows, once a second at most.
    pub fn upload(
        &mut self,
        view: &View,
        gpu: &mut Gpu<'_>,
        glyphs: &mut dyn Glyphs,
    ) -> Result<Next, Refusal> {
        let layouts = [gpu.layout(self.first)?, gpu.layout(self.first + 1)?];
        if self.made.as_ref().is_none_or(|m| m.layouts != layouts) {
            // Every handle of the old device is dead.
            self.face = None;
            self.made = Some(make(gpu, layouts));
        }
        self.measure(view.scale, gpu, glyphs);
        let changed = view.read && self.changed.contains(&true);
        let pending = self.write_rows(gpu, glyphs)?;
        let (shown, blink) = self.blink(view);
        self.write_uniform(view, shown, gpu)?;
        self.bind(gpu);
        let description = self.tell(view, changed, gpu);
        if pending {
            return Ok(Next::Frame);
        }
        Ok(match (blink, description) {
            (Next::At(one), Next::At(other)) => Next::At(one.min(other)),
            (Next::Rest, next) | (next, _) => next,
        })
    }
    /// Draws the grid from the top left corner of the canvas.
    pub fn paint(&self, pass: &mut Pass<'_>) {
        let Some(made) = &self.made else { return };
        let (Some(cells), Some((glyphs, _))) = (made.cells, &made.glyphs) else {
            return;
        };
        for (index, group) in [made.ground, *glyphs].into_iter().enumerate() {
            pass.pipeline(self.first + index);
            pass.bind(group);
            pass.vertices(cells);
            pass.draw(4, self.cells.len() as u32);
        }
    }

    fn measure(&mut self, scale: f32, gpu: &mut Gpu<'_>, glyphs: &mut dyn Glyphs) {
        let (size, weight) = (self.size * scale, self.weight);
        let same = |f: &Face| (&f.family, f.size, f.weight) == (&self.family, size, weight);
        if self.face.as_ref().is_some_and(same) {
            return;
        }
        if let Some(face) = self.face.take() {
            for atlas in face.atlases {
                atlas.end(gpu);
            }
        }
        let metrics = glyphs.metrics(&Font {
            family: &self.family,
            weight,
            italic: false,
            size,
        });
        let baseline = metrics.ascent.ceil().max(1.0);
        let cell = [
            metrics.advance.round().max(1.0) as u32,
            (baseline + metrics.descent.ceil().max(0.0)) as u32,
        ];
        let margin = cell[0] / 4;
        let slot = [cell[0] + 2 * margin, cell[1]];
        self.face = Some(Face {
            family: self.family.clone(),
            size,
            weight,
            cell,
            baseline: baseline as i32,
            margin,
            atlases: [
                Atlas::new(Format::R8Unorm, 2048, slot),
                Atlas::new(Format::Rgba8Unorm, 1024, slot),
            ],
        });
        self.held.fill(Place::Blank);
        self.changed.fill(true);
    }

    fn write_rows(&mut self, gpu: &mut Gpu<'_>, glyphs: &mut dyn Glyphs) -> Result<bool, Refusal> {
        let made = self.made.as_mut().expect("upload made it");
        let bytes = self.cells.len() * CELL_BYTES;
        if made.cells.is_none_or(|cells| cells.size != bytes as u64) {
            if let Some(VertexBuffer { handle, .. }) = made.cells.take() {
                let old = Handle::new(handle.index, handle.generation);
                gpu.frame()
                    .commands
                    .push(Command::Destroy(Kind::Buffer, old));
            }
            made.cells = Some(gpu.vertex_buffer(bytes as u64)?);
            self.changed.fill(true);
        }
        let buffer = made.cells.expect("made above");
        let face = self.face.as_mut().expect("upload measured it");
        if self.changed.contains(&true) {
            for row in 0..self.rows {
                self.changed[row] |= self.retry[row].full;
            }
        } else if !self.retry.iter().any(|r| r.pending) {
            return Ok(false);
        }
        // A cold Android screen crosses JNI once per new cluster.
        let mut left = if cfg!(any(target_os = "android", test)) {
            64
        } else {
            usize::MAX
        };
        let mut pending = false;
        let all = self.changed.iter().all(|changed| *changed);
        for (at, held) in self.held.iter_mut().enumerate() {
            if (all || self.changed[at / self.columns])
                && let Place::Atlas(atlas, place) = std::mem::take(held)
            {
                face.atlases[atlas].release(place);
            }
        }
        self.held.truncate(self.cells.len());
        let mut packed = Vec::with_capacity(self.columns * CELL_BYTES);
        for row in 0..self.rows {
            let retry = &mut self.retry[row];
            let changed = std::mem::take(&mut self.changed[row]);
            if changed {
                *retry = Retry::default();
            } else if !retry.pending || left == 0 {
                pending |= retry.pending;
                continue;
            }
            retry.pending = false;
            packed.clear();
            let start = row * self.columns;
            // The wide character whose second half comes next, with its bitmap if it is new.
            let mut wide: Option<(Cell, Option<Bitmap>)> = None;
            for at in start..start + self.columns {
                let (cell, mut bitmap) = match wide.take() {
                    Some((cell, bitmap)) => (
                        Cell {
                            flags: cell.flags | RIGHT,
                            ..cell
                        },
                        bitmap,
                    ),
                    None => {
                        let mut cell = self.cells[at];
                        cell.flags &= !RIGHT;
                        (cell, None)
                    }
                };
                let mut place = 0;
                if !matches!(cell.glyph, 0 | 0x20) {
                    if changed || matches!(self.held[at], Place::Pending) {
                        self.held[at] = hold(
                            face,
                            &self.clusters,
                            gpu,
                            glyphs,
                            cell,
                            &mut bitmap,
                            &mut left,
                        )?;
                    }
                    match self.held[at] {
                        Place::Blank => retry.full = true,
                        Place::Pending => {
                            retry.pending = true;
                            pending = true;
                        }
                        Place::Atlas(atlas, id) => {
                            let [x, y] = face.atlases[atlas].at(id);
                            place = x | y << 12 | (atlas as u32 + 1) << 24;
                        }
                    }
                }
                packed.extend(place.to_le_bytes());
                packed.extend(cell.foreground);
                packed.extend(cell.background);
                packed.extend(cell.flags.to_le_bytes());
                if cell.flags & (WIDE | RIGHT) == WIDE {
                    wide = Some((cell, bitmap));
                }
            }
            gpu.write(buffer, (start * CELL_BYTES) as u64, &packed)?;
        }
        Ok(pending)
    }

    /// The cursor, if it is on one of the cells.
    fn placed_cursor(&self) -> Option<Cursor> {
        self.cursor
            .filter(|c| c.row < self.rows && c.column < self.columns)
    }

    /// Whether the cursor shows now, and when that changes.
    fn blink(&mut self, view: &View) -> (bool, Next) {
        if self.seen.0 != self.cursor {
            self.seen = (self.cursor, view.time);
        }
        if !self.placed_cursor().is_some_and(|cursor| cursor.blinks) || !view.focused {
            return (true, Next::Rest);
        }
        let since = self.seen.1;
        let turns = (view.time.saturating_sub(since).as_millis() / BLINK.as_millis()) as u32;
        (
            turns.is_multiple_of(2),
            Next::At(since + BLINK * (turns + 1)),
        )
    }

    fn write_uniform(
        &mut self,
        view: &View,
        shown: bool,
        gpu: &mut Gpu<'_>,
    ) -> Result<(), Refusal> {
        let cursor = self.placed_cursor().filter(|_| shown);
        let made = self.made.as_mut().expect("upload made it");
        let face = self.face.as_ref().expect("upload measured it");
        let index = |row: usize, column: usize| (row * self.columns + column) as u32;
        let at = cursor.map_or(u32::MAX, |c| index(c.row, c.column));
        let shape = cursor.map_or(0, |c| c.shape as u32);
        let selected = self.selection.map_or([0; 2], |s| {
            [s.start, s.end]
                .map(|[row, column]| index(row.min(self.rows), column.min(self.columns)))
        });
        let [cell, slot] = [face.cell, face.slot()].map(|pair| pair.map(|n| n as f32));
        let [line, _] = face.lines();
        let baseline = face.baseline as u32;
        let underline = (baseline + line).min(face.cell[1] - line.min(face.cell[1]));
        let mut bytes = Vec::with_capacity(UNIFORM_BYTES);
        let mut put = |values: &[f32]| values.iter().for_each(|v| bytes.extend(v.to_le_bytes()));
        put(&view.size.map(|n| n as f32));
        put(&cell);
        put(&slot);
        put(&[face.margin as f32, self.offset.round()]);
        for value in [self.columns, self.rows, self.top] {
            bytes.extend((value as u32).to_le_bytes());
        }
        for value in [line, underline, baseline * 3 / 4] {
            bytes.extend((value as f32).to_le_bytes());
        }
        for value in [at, shape, selected[0], selected[1]] {
            bytes.extend(value.to_le_bytes());
        }
        // A `vec4f` starts at a multiple of 16 bytes.
        bytes.resize(bytes.len().next_multiple_of(16), 0);
        for color in [
            self.background,
            cursor.map_or([0; 4], |c| c.color),
            self.selection.map_or([0; 4], |s| s.color),
        ] {
            for channel in color {
                bytes.extend((f32::from(channel) / 255.0).to_le_bytes());
            }
        }
        if made.written != bytes {
            gpu.write(made.uniform, 0, &bytes)?;
            made.written = bytes;
        }
        Ok(())
    }

    /// Binds the atlases again after one of them has grown.
    fn bind(&mut self, gpu: &mut Gpu<'_>) {
        let made = self.made.as_mut().expect("upload made it");
        let face = self.face.as_mut().expect("upload measured it");
        let views = face
            .atlases
            .each_mut()
            .map(|a| BindingResource::Texture(a.view(gpu)));
        if let Some((old, bound)) = &made.glyphs {
            if *bound == views {
                return;
            }
            let old = Handle::new(old.index, old.generation);
            gpu.frame()
                .commands
                .push(Command::Destroy(Kind::BindGroup, old));
        }
        let [alpha, color] = views.clone();
        let resources = [whole(made.uniform), alpha, color];
        made.glyphs = Some((group(gpu, made.layouts[1], resources), views));
    }
}

/// Finds or draws the glyph of one cell. A full atlas leaves it blank.
fn hold(
    face: &mut Face,
    clusters: &[String],
    gpu: &mut Gpu<'_>,
    glyphs: &mut dyn Glyphs,
    cell: Cell,
    bitmap: &mut Option<Bitmap>,
    left: &mut usize,
) -> Result<Place, Refusal> {
    let key = (cell.glyph, cell.flags & (BOLD | ITALIC | WIDE | RIGHT));
    for (index, atlas) in face.atlases.iter_mut().enumerate() {
        if let Some(place) = atlas.find(key) {
            return Ok(Place::Atlas(index, place));
        }
    }
    if bitmap.is_none() {
        if *left == 0 {
            // Only rasterization tells us which atlas a miss needs. When one
            // fills, wait for a cell change before spending another frame.
            return Ok(if face.atlases.iter().any(|atlas| atlas.full()) {
                Place::Blank
            } else {
                Place::Pending
            });
        }
        *left -= 1;
        *bitmap = Some(draw(face, clusters, glyphs, cell));
    }
    let (atlas, pixels) = face.part(bitmap.as_ref().expect("drawn above"), cell.flags);
    let place = face.atlases[atlas].insert(gpu, key, &pixels)?;
    Ok(place.map_or(Place::Blank, |id| Place::Atlas(atlas, id)))
}

/// A character that no font has comes out blank.
fn draw(face: &Face, clusters: &[String], glyphs: &mut dyn Glyphs, cell: Cell) -> Bitmap {
    let width = face.cell[0] * if cell.flags & WIDE == 0 { 1 } else { 2 };
    let size = [width, face.cell[1]];
    if let Some(pixels) = shapes::draw(cell.glyph, size, face.lines()[1]) {
        return Bitmap {
            size,
            left: 0,
            top: face.baseline,
            pixels: Pixels::Alpha(pixels),
        };
    }
    let font = Font {
        family: &face.family,
        weight: match cell.flags & BOLD {
            0 => face.weight,
            _ => (face.weight + 300).min(900),
        },
        italic: cell.flags & ITALIC != 0,
        size: face.size,
    };
    let mut one = [0; 4];
    let cluster = match cell.glyph.checked_sub(CLUSTERS) {
        Some(index) => clusters.get(index as usize).map(String::as_str),
        None => char::from_u32(cell.glyph).map(|c| &*c.encode_utf8(&mut one)),
    };
    let bitmap = cluster.and_then(|cluster| glyphs.rasterize(cluster, &font));
    bitmap.unwrap_or(Bitmap {
        size: [0; 2],
        left: 0,
        top: 0,
        pixels: Pixels::Alpha(Vec::new()),
    })
}

fn make(gpu: &mut Gpu<'_>, layouts: [Handle<BindGroupLayout>; 2]) -> Made {
    let uniform = gpu.handle();
    let desc = BufferDesc {
        size: UNIFORM_BYTES as u64,
        usage: BufferUsage::UNIFORM | BufferUsage::COPY_DST,
    };
    gpu.frame()
        .commands
        .push(Command::CreateBuffer(uniform, desc));
    Made {
        layouts,
        uniform,
        written: Vec::new(),
        ground: group(gpu, layouts[0], [whole(uniform)]),
        cells: None,
        glyphs: None,
    }
}
fn whole(uniform: Handle<Buffer>) -> BindingResource {
    BindingResource::Buffer(uniform, 0, UNIFORM_BYTES as u64)
}
fn group<const N: usize>(
    gpu: &mut Gpu<'_>,
    layout: Handle<BindGroupLayout>,
    resources: [BindingResource; N],
) -> Handle<BindGroup> {
    let group = gpu.handle();
    let entry = |(binding, resource)| Binding { binding, resource };
    let entries = (0..).zip(resources).map(entry).collect();
    gpu.frame()
        .commands
        .push(Command::CreateBindGroup(group, layout, entries));
    group
}

#[cfg(test)]
mod tests {
    use super::*;
    use exact_gpu_surface::{Boxes, Cx, Stage, Surface};

    struct Screen<const ROWS: usize>(Grid);

    impl<const ROWS: usize> Surface for Screen<ROWS> {
        const PIPELINES: &'static [Pipeline] = &PIPELINES;

        fn new(_: &mut Cx) -> Result<Self, Refusal> {
            let mut grid = Grid::new(80, ROWS);
            for row in 0..ROWS {
                for column in 0..80 {
                    let glyph = 33 + ((row * 80 + column) % 94) as u32;
                    grid.set(
                        row,
                        column,
                        &[Cell {
                            glyph,
                            ..Cell::default()
                        }],
                    );
                }
            }
            Ok(Self(grid))
        }

        fn device(&mut self, _: &mut Gpu<'_>) -> Result<(), Refusal> {
            Ok(())
        }

        fn draw(&mut self, view: &View, gpu: &mut Gpu<'_>) -> Result<Next, Refusal> {
            let next = self.0.upload(view, gpu, &mut Boxes)?;
            gpu.pass([0.; 4], |pass| self.0.paint(pass))?;
            Ok(next)
        }
    }

    #[test]
    fn android_stops_when_the_atlas_fills_during_a_cold_upload() {
        let mut stage = Stage::<Screen<1>>::new().unwrap();
        stage.resize([640, 480], 18.);
        stage.run(Duration::from_secs(1)).unwrap();
        let grid = &stage.surface().0;
        assert!(grid.retry.iter().any(|r| r.full));
        assert!(grid.retry.iter().all(|r| !r.pending));
        assert_eq!(stage.frames().len(), 1);
    }

    #[test]
    fn android_fills_a_cold_screen_in_bounded_steps_then_rests() {
        let mut stage = Stage::<Screen<24>>::new().unwrap();
        stage.run(Duration::from_secs(1)).unwrap();
        let writes = stage
            .frames()
            .iter()
            .map(|frame| {
                frame
                    .commands
                    .iter()
                    .filter(|c| matches!(c, Command::WriteTexture(..)))
                    .count()
            })
            .collect::<Vec<_>>();
        assert_eq!(writes, [64, 30]);
        assert!(
            stage
                .surface()
                .0
                .held
                .iter()
                .all(|p| matches!(p, Place::Atlas(..)))
        );
    }
}
