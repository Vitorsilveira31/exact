//! Sparse images need a queue that can bind pages and defined reads from holes.
use ash::vk;
use exact_gpu_device::{AtlasResidency, AtlasTile, Format, Rect, Size};
use std::collections::{BTreeMap, BTreeSet};

pub fn supported(
    features: &vk::PhysicalDeviceFeatures,
    properties: &vk::PhysicalDeviceSparseProperties,
    queue: vk::QueueFlags,
) -> bool {
    features.sparse_binding != 0
        && features.sparse_residency_image2_d != 0
        && properties.residency_non_resident_strict != 0
        && queue.contains(vk::QueueFlags::SPARSE_BINDING)
}

pub fn aspect(format: Format) -> vk::ImageAspectFlags {
    if format.is_depth() {
        vk::ImageAspectFlags::DEPTH
    } else {
        vk::ImageAspectFlags::COLOR
    }
}

/// An atlas maps one aspect. Metadata needs a separate opaque binding.
pub fn tile_size(
    formats: &[vk::SparseImageFormatProperties],
    aspect: vk::ImageAspectFlags,
) -> Option<Size> {
    let [props] = formats else { return None };
    let vk::Extent3D {
        width,
        height,
        depth,
    } = props.image_granularity;
    (props.aspect_mask == aspect && width != 0 && height != 0 && depth == 1)
        .then_some(Size { width, height })
}

/// Disjoint additions can all read the same tightly packed initialization span.
#[derive(Debug, PartialEq, Eq)]
pub struct ImageClear {
    pub texture: u32,
    pub word: u32,
    pub regions: Vec<Rect>,
    pub bytes: usize,
}

impl ImageClear {
    /// Copy raw bits even for floats. Reuse at most one MiB of upload storage.
    pub fn dense(texture: u32, size: Size, word: u32) -> Self {
        let row = size.width as usize * 4;
        let rows = ((1 << 20) / row).max(1).min(size.height as usize);
        let regions = (0..size.height)
            .step_by(rows)
            .map(|y| Rect {
                x: 0,
                y,
                width: size.width,
                height: (size.height - y).min(rows as u32),
            })
            .collect();
        Self {
            texture,
            word,
            regions,
            bytes: rows * row,
        }
    }
}

pub struct Pages {
    pub state: AtlasResidency,
    slots: BTreeMap<AtlasTile, usize>,
    stride: u64,
    format: Format,
    word: u32,
}

impl Pages {
    pub fn new(
        size: Size,
        budget: usize,
        stride: u64,
        format: Format,
        word: u32,
        requirements: &[vk::SparseImageMemoryRequirements],
    ) -> Option<Self> {
        // Separate metadata and opaque mip tails require additional bindings.
        let [req] = requirements else { return None };
        if req.image_mip_tail_first_lod == 0 {
            return None;
        }
        let tile = tile_size(&[req.format_properties], aspect(format))?;
        let state = AtlasResidency::new(size, tile, budget).ok()?;
        let count = u64::from(size.width.div_ceil(tile.width))
            * u64::from(size.height.div_ceil(tile.height));
        (count > budget as u64).then_some(Self {
            state,
            slots: BTreeMap::new(),
            stride,
            format,
            word,
        })
    }

    pub fn clear_except(&self, old: &Self, texture: u32) -> Result<ImageClear, String> {
        let mut regions = Vec::new();
        let mut bytes = 0;
        for &tile in self.state.resident().difference(old.state.resident()) {
            let rect = self.state.region(tile).unwrap();
            let len = (rect.width as usize)
                .checked_mul(rect.height as usize)
                .and_then(|n| n.checked_mul(self.format.bytes_per_pixel() as usize))
                .ok_or("atlas tile too large")?;
            bytes = bytes.max(len);
            regions.push(rect);
        }
        Ok(ImageClear {
            texture,
            word: self.word,
            regions,
            bytes,
        })
    }

    pub fn binds_except(&self, other: &Self) -> Vec<vk::SparseImageMemoryBind> {
        self.state
            .resident()
            .difference(other.state.resident())
            .map(|&tile| {
                let r = self.state.region(tile).unwrap();
                vk::SparseImageMemoryBind::default()
                    .subresource(vk::ImageSubresource::default().aspect_mask(aspect(self.format)))
                    .offset(vk::Offset3D {
                        x: r.x as i32,
                        y: r.y as i32,
                        z: 0,
                    })
                    .extent(vk::Extent3D {
                        width: r.width,
                        height: r.height,
                        depth: 1,
                    })
                    .memory_offset(self.slots[&tile] as u64 * self.stride)
            })
            .collect()
    }

    pub fn replace(&self, state: AtlasResidency) -> Self {
        let mut slots = self.slots.clone();
        slots.retain(|tile, _| state.resident().contains(tile));
        let used: BTreeSet<_> = slots.values().copied().collect();
        let free = (0..).filter(|i| !used.contains(i));
        for (&tile, slot) in state.resident().difference(self.state.resident()).zip(free) {
            slots.insert(tile, slot);
        }
        Self {
            state,
            slots,
            stride: self.stride,
            format: self.format,
            word: self.word,
        }
    }
}
