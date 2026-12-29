//! Sparse images need a queue that can bind pages and defined reads from holes.
use ash::vk;
use exact_gpu_device::{AtlasChanges, AtlasResidency, AtlasTile, AtlasUpdate, Format, Rect, Size};
use std::collections::BTreeMap;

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
#[derive(Default, Debug, PartialEq, Eq)]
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
    free: Vec<usize>,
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
            free: Vec::new(),
            stride,
            format,
            word,
        })
    }

    /// Plan against the existing slot map. Untouched slots stay in place.
    pub fn plan(
        &mut self,
        update: AtlasUpdate<'_>,
        texture: u32,
    ) -> Result<Option<ImagePlan<'_>>, String> {
        let Some(changes) = self.state.changes(update)? else {
            return Ok(None);
        };
        let bind = |r: &Rect| {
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
        };
        let remove = changes
            .removed()
            .iter()
            .map(|&tile| bind(&changes.region(tile).unwrap()))
            .collect();
        // Recycle this batch's evictions first, then holes from earlier batches.
        let available = changes
            .removed()
            .iter()
            .rev()
            .map(|t| self.slots[t])
            .chain(self.free.iter().rev().copied())
            .chain(self.slots.len() + self.free.len()..);
        let mut add = Vec::with_capacity(changes.added().len());
        let mut regions = Vec::with_capacity(changes.added().len());
        let mut bytes = 0;
        for (&tile, slot) in changes.added().iter().zip(available) {
            let rect = changes.region(tile).unwrap();
            let len = (rect.width as usize)
                .checked_mul(rect.height as usize)
                .and_then(|n| n.checked_mul(self.format.bytes_per_pixel() as usize))
                .ok_or("atlas tile too large")?;
            bytes = bytes.max(len);
            add.push(bind(&rect).memory_offset(slot as u64 * self.stride));
            regions.push(rect);
        }
        Ok(Some(ImagePlan {
            changes,
            slots: &mut self.slots,
            free: &mut self.free,
            remove,
            add,
            clear: ImageClear {
                texture,
                word: self.word,
                regions,
                bytes,
            },
        }))
    }
}

pub struct ImagePlan<'a> {
    changes: AtlasChanges<'a>,
    slots: &'a mut BTreeMap<AtlasTile, usize>,
    free: &'a mut Vec<usize>,
    pub remove: Vec<vk::SparseImageMemoryBind>,
    pub add: Vec<vk::SparseImageMemoryBind>,
    pub clear: ImageClear,
}

impl ImagePlan<'_> {
    pub fn commit(self) {
        for tile in self.changes.removed() {
            self.free.push(self.slots.remove(tile).unwrap());
        }
        for &tile in self.changes.added() {
            let slot = self.free.pop().unwrap_or(self.slots.len());
            self.slots.insert(tile, slot);
        }
        self.changes.commit();
    }
}
