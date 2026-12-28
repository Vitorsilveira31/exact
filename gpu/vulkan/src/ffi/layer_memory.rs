//! Memory that Android's window system shows and the GPU draws into (LLP 1187 D4.2).
use super::*;
use ash::android::external_memory_android_hardware_buffer::Device as Buffers;
use std::{
    ffi::{c_int, c_void},
    ptr::NonNull,
};

/// `AHardwareBuffer_Desc`.
#[repr(C)]
struct Desc {
    width: u32,
    height: u32,
    layers: u32,
    format: u32,
    usage: u64,
    reserved: [u64; 2],
}

/// `AHARDWAREBUFFER_FORMAT_R8G8B8A8_UNORM`.
const RGBA: u32 = 1;
/// `AHARDWAREBUFFER_USAGE_GPU_SAMPLED_IMAGE` and `AHARDWAREBUFFER_USAGE_GPU_COLOR_OUTPUT`. The driver
/// adds its own, without which some keep the picture uncompressed.
const USAGE: u64 = 1 << 8 | 1 << 9;
/// `AHARDWAREBUFFER_USAGE_COMPOSER_OVERLAY`. Without it the window system's GPU copies the picture onto
/// the screen.
const OVERLAY: u64 = 1 << 11;

#[link(name = "android")]
unsafe extern "C" {
    fn AHardwareBuffer_allocate(wanted: *const Desc, made: *mut *mut c_void) -> c_int;
    fn AHardwareBuffer_acquire(buffer: *mut c_void);
    fn AHardwareBuffer_release(buffer: *mut c_void);
}

/// A picture of 8-bit red, green, blue and alpha, an `AHardwareBuffer`. The host shows it once the
/// GPU has done the frame that draws it, and lets the GPU draw into it again only when nothing of
/// the window system reads it.
pub struct LayerMemory(NonNull<c_void>, [u32; 2]);

impl LayerMemory {
    /// The `AHardwareBuffer`, which lives as long as this does.
    pub fn as_ptr(&self) -> *mut c_void {
        self.0.as_ptr()
    }

    pub fn size(&self) -> [u32; 2] {
        self.1
    }
}

// SAFETY: Any thread can use a buffer, and its count of references is atomic.
unsafe impl Send for LayerMemory {}

impl Clone for LayerMemory {
    fn clone(&self) -> Self {
        // SAFETY: The buffer is live, and the new value releases what this acquires.
        unsafe { AHardwareBuffer_acquire(self.as_ptr()) };
        Self(self.0, self.1)
    }
}

impl Drop for LayerMemory {
    fn drop(&mut self) {
        // SAFETY: Each value owns one reference.
        unsafe { AHardwareBuffer_release(self.as_ptr()) };
    }
}

/// The device's own reference to the memory.
pub(super) struct Imported {
    raw: vk::DeviceMemory,
    cx: Rc<Context>,
}

impl Drop for Imported {
    fn drop(&mut self) {
        // SAFETY: The image that is bound to it goes first, and no submission uses it any longer.
        unsafe { self.cx.raw.free_memory(self.raw, None) };
        self.cx.count(false);
    }
}

impl Context {
    /// Memory for a picture of this size that the window system shows, `alone` or in what an app's
    /// canvas draws. Shaders may read one that is alone.
    pub fn layer_memory(
        &self,
        pixels: [u32; 2],
        alone: bool,
    ) -> std::result::Result<LayerMemory, String> {
        let mut usage = vk::ImageUsageFlags::COLOR_ATTACHMENT | vk::ImageUsageFlags::TRANSFER_DST;
        if alone {
            usage |= vk::ImageUsageFlags::SAMPLED;
        }
        let mut external = vk::PhysicalDeviceExternalImageFormatInfo::default()
            .handle_type(vk::ExternalMemoryHandleTypeFlags::ANDROID_HARDWARE_BUFFER_ANDROID);
        let image = vk::PhysicalDeviceImageFormatInfo2::default()
            .format(vk::Format::R8G8B8A8_UNORM)
            .ty(vk::ImageType::TYPE_2D)
            .tiling(vk::ImageTiling::OPTIMAL)
            .usage(usage)
            .push_next(&mut external);
        let mut driver = vk::AndroidHardwareBufferUsageANDROID::default();
        let mut found = vk::ImageFormatProperties2::default().push_next(&mut driver);
        let mut made = std::ptr::null_mut();
        // SAFETY: Each points to values of this call, and the device has the extension that defines
        // the driver's usage, or leaves it zero. The buffer is owned on success.
        unsafe {
            let instance = &self.instance.raw;
            let _ = instance.get_physical_device_image_format_properties2(
                self.physical,
                &image,
                &mut found,
            );
            let wanted = Desc {
                width: pixels[0],
                height: pixels[1],
                layers: 1,
                format: RGBA,
                usage: USAGE
                    | driver.android_hardware_buffer_usage
                    | if alone { OVERLAY } else { 0 },
                reserved: [0; 2],
            };
            AHardwareBuffer_allocate(&wanted, &mut made);
        }
        NonNull::new(made)
            .map(|buffer| LayerMemory(buffer, pixels))
            .ok_or("no memory for a picture of a view; fix: reduce its size".into())
    }

    /// An image of `info`'s description in `memory`, which has its size and format.
    pub fn layer_image(
        self: &Rc<Self>,
        info: vk::ImageCreateInfo<'_>,
        memory: &LayerMemory,
    ) -> std::result::Result<Image, Error> {
        if !self.profile.layer_memory {
            return Err(Error::Refused(
                "the device draws into no memory of a view; fix: read the picture back".into(),
            ));
        }
        let buffers = Buffers::new(&self.instance.raw, &self.raw);
        let mut external = vk::ExternalMemoryImageCreateInfo::default()
            .handle_types(vk::ExternalMemoryHandleTypeFlags::ANDROID_HARDWARE_BUFFER_ANDROID);
        let info = info.push_next(&mut external);
        let mut needs = vk::AndroidHardwareBufferPropertiesANDROID::default();
        // SAFETY: The buffer is live, and its size, format and usage are those of the image. The
        // image is the only one of an allocation that has a reference of its own to the buffer.
        unsafe {
            let handle = Owned::new(self.raw.create_image(&info, None)?, self);
            buffers.get_android_hardware_buffer_properties(memory.as_ptr(), &mut needs)?;
            let mut import =
                vk::ImportAndroidHardwareBufferInfoANDROID::default().buffer(memory.as_ptr());
            let mut dedicated = vk::MemoryDedicatedAllocateInfo::default().image(handle.raw);
            let wanted = vk::MemoryAllocateInfo::default()
                .allocation_size(needs.allocation_size)
                .memory_type_index(needs.memory_type_bits.trailing_zeros())
                .push_next(&mut import)
                .push_next(&mut dedicated);
            let raw = self.raw.allocate_memory(&wanted, None)?;
            self.count(true);
            let memory = Imported {
                raw,
                cx: self.clone(),
            };
            self.raw.bind_image_memory(handle.raw, raw, 0)?;
            Ok(Image {
                handle,
                backing: Backing::Layer(memory),
                shareable: None,
                reused: false,
                pages: None,
            })
        }
    }
}
