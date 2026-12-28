//! Glyph bitmaps in one texture, in places of one size. The shader reads whole pixels, so
//! the places need no gap between them.
use exact_gpu_surface::device::{
    ByteRange, Command, Format, Handle, Kind, Rect, SampleCount, Size, Texture, TextureDesc,
    TextureUsage, TextureView,
};
use exact_gpu_surface::{Gpu, Refusal};
use std::collections::{BTreeSet, HashMap};

/// The side of the first texture that holds glyphs.
const FIRST: u32 = 256;

/// A glyph with the style bits that change its bitmap.
pub(crate) type Key = (u32, u32);

struct Place {
    /// Column and row, counted in places.
    at: [u32; 2],
    key: Key,
    /// How many cells of the grid show it.
    cells: u32,
    /// When the last of them left.
    left: u64,
}

pub(crate) struct Atlas {
    format: Format,
    limit: u32,
    side: u32,
    slot: [u32; 2],
    texture: Option<(Handle<Texture>, Handle<TextureView>)>,
    places: Vec<Place>,
    known: HashMap<Key, u32>,
    free: Vec<u32>,
    /// The places that no cell shows, the longest unused first.
    idle: BTreeSet<(u64, u32)>,
    clock: u64,
}
impl Atlas {
    /// For bitmaps of `slot` pixels. The texture's side doubles as needed, up to `limit`.
    pub(crate) fn new(format: Format, limit: u32, slot: [u32; 2]) -> Self {
        Self {
            format,
            limit,
            side: 1,
            slot,
            texture: None,
            places: Vec::new(),
            known: HashMap::new(),
            free: Vec::new(),
            idle: BTreeSet::new(),
            clock: 0,
        }
    }
    pub(crate) fn at(&self, place: u32) -> [u32; 2] {
        self.places[place as usize].at
    }
    /// The place of a glyph that is still here, for one more cell.
    pub(crate) fn find(&mut self, key: Key) -> Option<u32> {
        let id = *self.known.get(&key)?;
        let place = &mut self.places[id as usize];
        if place.cells == 0 {
            self.idle.remove(&(place.left, id));
        }
        place.cells += 1;
        Some(id)
    }
    /// One cell fewer shows this place.
    pub(crate) fn release(&mut self, id: u32) {
        let place = &mut self.places[id as usize];
        place.cells -= 1;
        if place.cells == 0 {
            self.clock += 1;
            place.left = self.clock;
            self.idle.insert((place.left, id));
        }
    }
    pub(crate) fn full(&self) -> bool {
        self.side == self.limit && self.free.is_empty() && self.idle.is_empty()
    }
    /// Uploads a glyph that [`Self::find`] did not find, for one cell. None when cells of the
    /// grid show every place.
    pub(crate) fn insert(
        &mut self,
        gpu: &mut Gpu<'_>,
        key: Key,
        pixels: &[u8],
    ) -> Result<Option<u32>, Refusal> {
        while self.free.is_empty() && self.side < self.limit {
            self.grow(gpu);
        }
        let id = match self.free.pop() {
            Some(id) => id,
            None => {
                let Some((_, id)) = self.idle.pop_first() else {
                    return Ok(None);
                };
                self.known.remove(&self.places[id as usize].key);
                id
            }
        };
        let place = &mut self.places[id as usize];
        (place.key, place.cells) = (key, 1);
        self.known.insert(key, id);
        let [width, height] = self.slot;
        let [x, y] = [place.at[0] * width, place.at[1] * height];
        let (texture, _) = self.texture.expect("a place has a texture");
        let frame = gpu.frame();
        let offset = frame.bytes.len().try_into();
        let bytes = ByteRange {
            offset: offset.map_err(|_| "Write less than 4 GiB in one frame.")?,
            length: pixels.len() as u32,
        };
        frame.bytes.extend_from_slice(pixels);
        let region = Rect {
            x,
            y,
            width,
            height,
        };
        let pitch = width * self.format.bytes_per_pixel();
        let write = Command::WriteTexture(texture, region, bytes, pitch, 0);
        frame.commands.push(write);
        Ok(Some(id))
    }
    fn grow(&mut self, gpu: &mut Gpu<'_>) {
        let old = self.texture.take();
        let columns = |side, slot: [u32; 2]| [side / slot[0], side / slot[1]];
        let before = columns(self.side, self.slot);
        let side = self.side;
        self.side = (side * 2).clamp(FIRST, self.limit);
        let (texture, _) = self.make(gpu);
        if let Some(old) = old {
            if !self.places.is_empty() {
                gpu.frame().commands.push(Command::CopyTexture {
                    source: old.0,
                    region: Rect {
                        x: 0,
                        y: 0,
                        width: side,
                        height: side,
                    },
                    target: texture,
                    x: 0,
                    y: 0,
                });
            }
            destroy(gpu, old);
        }
        let [across, down] = columns(self.side, self.slot);
        for at in (0..down).flat_map(|y| (0..across).map(move |x| [x, y])) {
            if at[0] >= before[0] || at[1] >= before[1] {
                self.free.push(self.places.len() as u32);
                self.places.push(Place {
                    at,
                    key: (0, 0),
                    cells: 0,
                    left: 0,
                });
            }
        }
    }
    fn make(&mut self, gpu: &mut Gpu<'_>) -> (Handle<Texture>, Handle<TextureView>) {
        let made = (gpu.handle(), gpu.handle());
        let desc = TextureDesc {
            size: Size {
                width: self.side,
                height: self.side,
            },
            format: self.format,
            usage: TextureUsage::TEXTURE_BINDING | TextureUsage::COPY_DST | TextureUsage::COPY_SRC,
            samples: SampleCount::One,
            layers: 0,
        };
        gpu.frame().commands.extend([
            Command::CreateTexture(made.0, desc),
            Command::CreateTextureView(made.1, made.0),
        ]);
        self.texture = Some(made);
        made
    }
    /// The view to bind, which changes when the texture grows.
    pub(crate) fn view(&mut self, gpu: &mut Gpu<'_>) -> Handle<TextureView> {
        match self.texture {
            Some((_, view)) => view,
            None => self.make(gpu).1,
        }
    }
    /// Gives the texture back.
    pub(crate) fn end(self, gpu: &mut Gpu<'_>) {
        if let Some(texture) = self.texture {
            destroy(gpu, texture);
        }
    }
}

fn destroy(gpu: &mut Gpu<'_>, (texture, view): (Handle<Texture>, Handle<TextureView>)) {
    gpu.frame().commands.extend([
        Command::Destroy(Kind::TextureView, Handle::new(view.index, view.generation)),
        Command::Destroy(
            Kind::Texture,
            Handle::new(texture.index, texture.generation),
        ),
    ]);
}
