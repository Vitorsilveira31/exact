//! Sparse depth needs a queue that can bind pages and defined reads from holes.
use ash::vk;
use exact_gpu_device::{AtlasResidency, AtlasTile, Rect, Size};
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

/// The atlas maps depth blocks only. Metadata needs a separate opaque binding.
pub fn tile_size(formats: &[vk::SparseImageFormatProperties]) -> Option<Size> {
    let [props] = formats else { return None };
    let vk::Extent3D {
        width,
        height,
        depth,
    } = props.image_granularity;
    (props.aspect_mask == vk::ImageAspectFlags::DEPTH && width != 0 && height != 0 && depth == 1)
        .then_some(Size { width, height })
}

/// Disjoint additions can all read the same tightly packed zero span.
#[derive(Debug, PartialEq, Eq)]
pub struct DepthClear {
    pub texture: u32,
    pub regions: Vec<Rect>,
    pub bytes: usize,
}

pub struct Pages {
    pub state: AtlasResidency,
    slots: BTreeMap<AtlasTile, usize>,
    stride: u64,
}

impl Pages {
    pub fn new(
        size: Size,
        budget: usize,
        stride: u64,
        requirements: &[vk::SparseImageMemoryRequirements],
    ) -> Option<Self> {
        // Separate metadata and opaque mip tails require additional bindings.
        let [req] = requirements else { return None };
        if req.image_mip_tail_first_lod == 0 {
            return None;
        }
        let tile = tile_size(&[req.format_properties])?;
        let state = AtlasResidency::new(size, tile, budget).ok()?;
        let count = u64::from(size.width.div_ceil(tile.width))
            * u64::from(size.height.div_ceil(tile.height));
        (count > budget as u64).then_some(Self {
            state,
            slots: BTreeMap::new(),
            stride,
        })
    }

    pub fn clear_except(&self, old: &Self, texture: u32) -> Result<DepthClear, String> {
        let mut regions = Vec::new();
        let mut bytes = 0;
        for &tile in self.state.resident().difference(old.state.resident()) {
            let rect = self.state.region(tile).unwrap();
            let len = (rect.width as usize)
                .checked_mul(rect.height as usize)
                .and_then(|n| n.checked_mul(4))
                .ok_or("depth tile too large")?;
            bytes = bytes.max(len);
            regions.push(rect);
        }
        Ok(DepthClear {
            texture,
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
                    .subresource(
                        vk::ImageSubresource::default().aspect_mask(vk::ImageAspectFlags::DEPTH),
                    )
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
        }
    }
}
