use ash::vk::FormatFeatureFlags as Features;

/// 64-bit atomics enabled for compute shaders. These describe the device
/// contract, which can be narrower than the physical hardware's feature set.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct AtomicCapabilities {
    pub buffer_atomic64: bool,
    /// Atomic operations on optimal-tiled R64Uint storage images.
    pub image_atomic64: bool,
}

impl From<VisibilityReduction> for AtomicCapabilities {
    fn from(path: VisibilityReduction) -> Self {
        Self {
            buffer_atomic64: path.supports_buffer_atomic64(),
            image_atomic64: path.supports_image_atomic64(),
        }
    }
}

/// Pick the matching compute shader and resource layout before recording.
/// Both 64-bit paths pack depth and ID into a single unsigned key.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum VisibilityReduction {
    Dual32,
    Buffer64,
    Image64,
}

impl VisibilityReduction {
    pub(crate) fn select(int64: bool, buffer: bool, image: bool, format: Features) -> Self {
        if !int64 || !buffer {
            return Self::Dual32;
        }
        let required =
            Features::STORAGE_IMAGE | Features::STORAGE_IMAGE_ATOMIC | Features::TRANSFER_DST;
        if image && format.contains(required) {
            Self::Image64
        } else {
            Self::Buffer64
        }
    }

    pub fn supports_buffer_atomic64(self) -> bool {
        self != Self::Dual32
    }
    pub fn supports_image_atomic64(self) -> bool {
        self == Self::Image64
    }
}
