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
