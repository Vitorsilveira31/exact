//! Memory that a layer of the window system shows and the GPU draws into (LLP 1187 D4.2).
use super::{encode::describe, *};
use objc2_core_foundation::{CFDictionary, CFNumber, CFRetained, CFString, CFType};
use objc2_core_graphics::CGColorSpace;
use objc2_io_surface::{
    IOSurfacePurgeabilityState as Purgeable, IOSurfaceRef, kIOSurfaceBytesPerElement,
    kIOSurfaceColorSpace, kIOSurfaceHeight, kIOSurfacePixelFormat, kIOSurfaceWidth,
};
use objc2_quartz_core::CALayer;

/// A picture of 8-bit blue, green, red and alpha. The host keeps it while a layer or a texture
/// uses it, and lets the GPU draw into it again only when [`LayerMemory::is_in_use`]
/// says that the window system has finished with it.
#[derive(Clone)]
pub struct LayerMemory(CFRetained<IOSurfaceRef>);

impl LayerMemory {
    pub fn new(pixels: [u32; 2]) -> Result<Self, String> {
        let numbers = [pixels[0], pixels[1], 4, u32::from_be_bytes(*b"BGRA")]
            .map(|number| CFNumber::new_i64(number.into()));
        let values: [&CFType; 4] = std::array::from_fn(|i| numbers[i].as_ref());
        // SAFETY: These are IOSurface's public keys, which live as long as the process.
        let keys: [&CFString; 4] = unsafe {
            [
                kIOSurfaceWidth,
                kIOSurfaceHeight,
                kIOSurfaceBytesPerElement,
                kIOSurfacePixelFormat,
            ]
        };
        let wanted = CFDictionary::from_slices(&keys, &values);
        // SAFETY: Each key has a value of the type that the SDK documents for it.
        let surface = unsafe { IOSurfaceRef::new(wanted.as_ref()) }
            .ok_or("no memory for a layer's picture; fix: reduce its size")?;
        Ok(Self(surface))
    }

    /// Says which colours its pixels are in, to a layer that it is shown in afterwards. Without this
    /// they are in those of the layer's window.
    pub fn label(&self, space: &CGColorSpace) -> Result<(), String> {
        let space = space
            .property_list()
            .ok_or("no description of a color space; fix: use one of a display or a named one")?;
        // SAFETY: The value is a colour space's property list, as the key wants.
        unsafe { self.0.set_value(kIOSurfaceColorSpace, &space) };
        Ok(())
    }

    /// Whether the window system, or a layer of this process, still reads it.
    pub fn is_in_use(&self) -> bool {
        self.0.is_in_use()
    }

    /// Lets the system take the memory when it is short of it, and counts it no longer as the
    /// process's own. Until [`Self::hold`] nothing may draw into it or read it. False if the
    /// system refuses.
    pub fn let_go(&self) -> bool {
        self.set(Purgeable::PurgeableVolatile).is_some()
    }

    /// Keeps the memory from now on. Whether it has the pixels that it had at [`Self::let_go`].
    pub fn hold(&self) -> bool {
        self.set(Purgeable::PurgeableNonVolatile) == Some(Purgeable::PurgeableVolatile)
    }

    /// The state before, or none if the system refuses.
    fn set(&self, state: Purgeable) -> Option<Purgeable> {
        let mut before = 0;
        // SAFETY: `before` is a number of its own.
        let answer = unsafe { self.0.set_purgeable(state.bits(), &mut before) };
        (answer == 0).then_some(Purgeable::from_bits_retain(before))
    }

    /// Makes `layer` show it. The caller waits until the GPU has drawn it.
    pub fn show_in(&self, layer: &CALayer) {
        // SAFETY: The SDK documents an IOSurface as a layer's contents on macOS, iOS and tvOS.
        unsafe { layer.setContents(Some(self.0.as_ref())) };
    }

    pub(crate) fn texture(
        &self,
        device: &ProtocolObject<dyn MTLDevice>,
        d: &TextureDesc,
        levels: u32,
    ) -> Option<Obj<dyn MTLTexture>> {
        let size = [d.size.width, d.size.height].map(|side| side as usize);
        if d.format != Format::Bgra8Unorm
            || d.samples != SampleCount::One
            || d.layers != 0
            || levels != 1
            || size != [self.0.width(), self.0.height()]
        {
            return None;
        }
        let t = describe(d, 1)?;
        // Only a Mac has managed memory. The iOS simulator reports no unified one either.
        let managed = cfg!(target_os = "macos") && !device.hasUnifiedMemory();
        t.setStorageMode(match managed {
            true => MTLStorageMode::Managed,
            false => MTLStorageMode::Shared,
        });
        device.newTextureWithDescriptor_iosurface_plane(&t, &self.0, 0)
    }
}
