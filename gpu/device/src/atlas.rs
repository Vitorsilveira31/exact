//! Single-level color and depth atlases. Tile coordinates are independent of pixel uploads.
use crate::*;
use std::collections::BTreeSet;

#[derive(Clone, Copy, Debug, PartialEq, Eq, PartialOrd, Ord)]
pub struct AtlasTile {
    pub x: u32,
    pub y: u32,
}

/// Ordinary creation for devices without sparse textures.
pub fn atlas_texture(size: Size) -> TextureDesc {
    TextureDesc {
        size,
        format: Format::Rgba8Unorm,
        usage: TextureUsage::TEXTURE_BINDING | TextureUsage::COPY_DST | TextureUsage::COPY_SRC,
        samples: SampleCount::One,
        layers: 0,
    }
}

/// Single-sample depth attachment with shader reads and whole-image copies.
pub fn depth_atlas_texture(size: Size) -> TextureDesc {
    let color = atlas_texture(size);
    TextureDesc {
        format: Format::Depth32Float,
        usage: color.usage | TextureUsage::RENDER_ATTACHMENT,
        ..color
    }
}

/// Initial contents of each newly mapped texel, or the whole dense fallback.
/// Unmapped texels always read as zero, regardless of this value.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub enum AtlasInit {
    #[default]
    Zero,
    /// Raw texel bits. Use `1.0_f32.to_bits()` for a float depth minimum,
    /// or `u32::from_le_bytes([r, g, b, a])` for RGBA8.
    Word(u32),
}

impl AtlasInit {
    pub const fn word(self) -> u32 {
        match self {
            Self::Zero => 0,
            Self::Word(word) => word,
        }
    }
}

/// One native atlas and the value used when a page enters its working set.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct AtlasDesc {
    pub texture: TextureDesc,
    pub init: AtlasInit,
}

impl AtlasDesc {
    pub fn color(size: Size) -> Self {
        Self {
            texture: atlas_texture(size),
            init: AtlasInit::Zero,
        }
    }

    pub fn depth(size: Size) -> Self {
        Self {
            texture: depth_atlas_texture(size),
            init: AtlasInit::Zero,
        }
    }

    /// Supported descriptor shapes. Query the device for hardware support.
    pub fn supports(format: Format, usage: TextureUsage) -> bool {
        let allowed = TextureUsage::COPY_SRC
            | TextureUsage::COPY_DST
            | TextureUsage::TEXTURE_BINDING
            | TextureUsage::RENDER_ATTACHMENT
            | TextureUsage::STORAGE_BINDING;
        usage.0 != 0
            && usage.0 & !allowed.0 == 0
            && match format {
                Format::R32Float | Format::R32Uint | Format::Rgba8Unorm => true,
                f if f.is_depth() => !usage.contains(TextureUsage::STORAGE_BINDING),
                _ => false,
            }
    }

    pub fn validate(&self) -> Result<(), String> {
        let d = &self.texture;
        if d.size.width == 0
            || d.size.height == 0
            || d.layers != 0
            || d.samples != SampleCount::One
            || !Self::supports(d.format, d.usage)
        {
            return Err("invalid atlas; use a nonempty single-sample 2D RGBA8, R32Float, R32Uint, Depth16Unorm or Depth32Float texture with compatible usage".into());
        }
        if d.format.is_depth() && self.init.word() != 0 {
            return Err(
                "depth atlas initialization requires zero; clear depth through a render pass"
                    .into(),
            );
        }
        Ok(())
    }
}

/// Why a valid atlas uses ordinary storage instead of sparse pages.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum AtlasFallback {
    Disabled,
    UnsupportedDevice,
    UnsupportedFormat,
    UnsupportedLayout,
    BudgetCoversImage,
    Allocation,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum AtlasBacking {
    Sparse(Size),
    Dense(AtlasFallback),
}

impl AtlasBacking {
    pub fn tile_size(self) -> Option<Size> {
        match self {
            Self::Sparse(size) => Some(size),
            Self::Dense(_) => None,
        }
    }
}

/// A complete working set or a change to the current one.
#[derive(Clone, Copy, Debug)]
pub enum AtlasUpdate<'a> {
    Replace(&'a [AtlasTile]),
    /// Removals precede additions. Tiles in both lists retain their contents.
    Delta {
        remove: &'a [AtlasTile],
        add: &'a [AtlasTile],
    },
}

/// Outcome of attempting a queue-ordered residency change.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum AtlasEnqueue {
    /// Subsequent work on this queue observes the new mappings and cleared tiles.
    Queued,
    /// The requested set already matches the last accepted set, possibly still in flight.
    Unchanged,
    /// No changes were submitted. Poll for progress and retry.
    Busy,
}

/// The working set visible to subsequent commands. Publish after the mapping
/// and initialization are ordered on the queue. Discard it on device loss.
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct AtlasResidency {
    size: Size,
    tile: Size,
    capacity: usize,
    resident: BTreeSet<AtlasTile>,
}

impl AtlasResidency {
    pub fn new(size: Size, tile: Size, capacity: usize) -> Result<Self, String> {
        if [size.width, size.height, tile.width, tile.height].contains(&0) || capacity == 0 {
            return Err("atlas dimensions and tile capacity must be positive".into());
        }
        Ok(Self {
            size,
            tile,
            capacity,
            resident: BTreeSet::new(),
        })
    }

    pub fn tile_size(&self) -> Size {
        self.tile
    }

    pub fn resident(&self) -> &BTreeSet<AtlasTile> {
        &self.resident
    }

    pub fn region(&self, tile: AtlasTile) -> Option<Rect> {
        let x = tile.x.checked_mul(self.tile.width)?;
        let y = tile.y.checked_mul(self.tile.height)?;
        (x < self.size.width && y < self.size.height).then(|| Rect {
            x,
            y,
            width: self.tile.width.min(self.size.width - x),
            height: self.tile.height.min(self.size.height - y),
        })
    }

    /// Return no work for an unchanged set. Sorted snapshots and empty
    /// deltas take this path without allocating a temporary set.
    pub fn plan(&self, update: AtlasUpdate<'_>) -> Result<Option<Self>, String> {
        let next = match update {
            AtlasUpdate::Replace(tiles) => {
                if self.resident.len() == tiles.len() && self.resident.iter().eq(tiles) {
                    return Ok(None);
                }
                self.with_tiles(tiles)?
            }
            AtlasUpdate::Delta {
                remove: [],
                add: [],
            } => return Ok(None),
            AtlasUpdate::Delta { remove, add } => self.with_delta(remove, add)?,
        };
        Ok((next != *self).then_some(next))
    }

    pub fn with_tiles(&self, tiles: &[AtlasTile]) -> Result<Self, String> {
        Self::new(self.size, self.tile, self.capacity)?.insert_tiles(tiles)
    }

    /// Apply removals before additions. A tile in both lists stays resident
    /// and keeps its contents. Duplicate coordinates are harmless.
    pub fn with_delta(&self, remove: &[AtlasTile], add: &[AtlasTile]) -> Result<Self, String> {
        let mut next = self.clone();
        for &tile in remove {
            self.region(tile).ok_or("tile outside atlas")?;
            next.resident.remove(&tile);
        }
        next.insert_tiles(add)
    }

    fn insert_tiles(mut self, tiles: &[AtlasTile]) -> Result<Self, String> {
        for &tile in tiles {
            self.region(tile).ok_or("tile outside atlas")?;
            self.resident.insert(tile);
            if self.resident.len() > self.capacity {
                return Err("atlas tile budget exceeded".into());
            }
        }
        Ok(self)
    }

    pub fn covers(&self, region: &Rect) -> bool {
        let Some(right) = region.x.checked_add(region.width) else {
            return false;
        };
        let Some(bottom) = region.y.checked_add(region.height) else {
            return false;
        };
        right <= self.size.width
            && bottom <= self.size.height
            && (region.y / self.tile.height..bottom.div_ceil(self.tile.height)).all(|y| {
                (region.x / self.tile.width..right.div_ceil(self.tile.width))
                    .all(|x| self.resident.contains(&AtlasTile { x, y }))
            })
    }
}

#[test]
fn atlas_edges_and_budget_are_transactional() {
    let size = Size {
        width: 257,
        height: 129,
    };
    let tile = Size {
        width: 128,
        height: 128,
    };
    let edge = AtlasTile { x: 2, y: 1 };
    let first = AtlasTile { x: 0, y: 0 };
    let state = AtlasResidency::new(size, tile, 1)
        .unwrap()
        .with_tiles(&[edge, edge])
        .unwrap();
    let pixel = Rect {
        x: 256,
        y: 128,
        width: 1,
        height: 1,
    };
    assert_eq!(state.region(edge), Some(pixel.clone()));
    assert!(state.covers(&pixel));
    assert!(!state.covers(&Rect {
        x: 255,
        width: 2,
        ..pixel
    }));
    assert!(state.with_tiles(&[edge, first]).is_err());
    assert!(
        state
            .with_tiles(&[AtlasTile { x: u32::MAX, y: 0 }])
            .is_err()
    );
    assert_eq!(state.plan(AtlasUpdate::Replace(&[edge])).unwrap(), None);
    assert_eq!(
        state.plan(AtlasUpdate::Replace(&[edge, edge])).unwrap(),
        None
    );
    assert_eq!(
        state
            .plan(AtlasUpdate::Delta {
                remove: &[],
                add: &[]
            })
            .unwrap(),
        None
    );
    assert_eq!(state.with_delta(&[edge], &[edge]).unwrap(), state);
    assert_eq!(
        state.with_delta(&[edge], &[first, first]).unwrap(),
        state.with_tiles(&[first]).unwrap()
    );
    assert!(state.with_delta(&[], &[first]).is_err());
    assert!(state.with_delta(&[AtlasTile { x: 3, y: 0 }], &[]).is_err());
    assert_eq!(state.resident(), &BTreeSet::from([edge]));
    assert!(!state.with_tiles(&[first]).unwrap().covers(&pixel));
}

#[test]
fn atlas_formats_and_initialization_are_explicit() {
    let size = Size {
        width: 12,
        height: 9,
    };
    let mut d = AtlasDesc::depth(size);
    assert_eq!(d.texture, depth_atlas_texture(size));
    d.validate().unwrap();
    d.init = AtlasInit::Word(1.0_f32.to_bits());
    assert!(d.validate().is_err());
    d.texture.usage = TextureUsage::STORAGE_BINDING | TextureUsage::COPY_SRC;
    assert!(!AtlasDesc::supports(d.texture.format, d.texture.usage));
    for f in [Format::R32Uint, Format::R32Float, Format::Rgba8Unorm] {
        d.texture.format = f;
        d.validate().unwrap();
        assert_eq!(d.init.word(), 0x3f800000);
    }
    assert!(!AtlasDesc::supports(Format::R32Float, TextureUsage::VOLUME));
    assert!(!AtlasDesc::supports(
        Format::R32Uint,
        TextureUsage::TRANSIENT
    ));
    assert!(!AtlasDesc::supports(
        Format::Rgba16Float,
        TextureUsage::COPY_DST
    ));
    d.texture.layers = 1;
    assert!(d.validate().is_err());
    d = AtlasDesc::color(size);
    d.texture.size.height = 0;
    assert!(d.validate().is_err());
    assert_eq!(
        AtlasBacking::Dense(AtlasFallback::Disabled).tile_size(),
        None
    );
    assert_eq!(AtlasBacking::Sparse(size).tile_size(), Some(size));
}
