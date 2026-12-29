//! A page as tiles in Core Animation's layers, put together by Core Animation.
use super::device::open;
use exact_gpu_device::*;
use exact_uniform::{Page, Picture, Renderer, Tiles};
use exact_uniform_apple::{
    display::{DISPLAY_WGSL, srgb},
    layers::Host,
};
use objc2::{
    rc::Retained,
    runtime::{AnyObject, ProtocolObject},
};
use objc2_core_foundation::{CGPoint, CGRect, CGSize};
use objc2_core_graphics::{CGColor, CGColorSpace};
use objc2_foundation::{NSDictionary, NSString};
use objc2_metal::*;
use objc2_quartz_core::{
    CACurrentMediaTime, CALayer, CARenderer, CATransaction, CATransform3D, kCARendererColorSpace,
    kCARendererMetalCommandQueue,
};
use std::{ptr::NonNull, time::Duration};

pub struct Layers {
    host: Host,
    tiles: Tiles,
    renderer: Retained<CARenderer>,
    queue: Retained<ProtocolObject<dyn MTLCommandQueue>>,
    seen: Retained<ProtocolObject<dyn MTLTexture>>,
    size: [u32; 2],
}

impl Layers {
    /// Layers for a white screen of `size` pixels, `scale` of them to a point.
    pub fn open(size: [u32; 2], scale: u32) -> Self {
        Self::on(&srgb(), false, size, scale)
    }

    /// The same on a display with the colours of `space`, and whether tiles are drawn in them.
    pub fn on(space: &CGColorSpace, converted: bool, size: [u32; 2], scale: u32) -> Self {
        let (mut device, [key, _]) = open();
        let target = exact_gpu_metal::target();
        let math = exact_gpu_manifest::MetalMathMode::Safe;
        let display = exact_gpu_bake::bake_metal(DISPLAY_WGSL, &[], target, math).unwrap();
        let shader = display.reflection.key;
        device.register_shaders(vec![display]).unwrap();
        let gpu = MTLCreateSystemDefaultDevice().unwrap();
        let queue = gpu.newCommandQueue().unwrap();
        let [width, height] = size.map(|side| side as usize);
        // SAFETY: The size is not empty, and one level is wanted.
        let wanted = unsafe {
            MTLTextureDescriptor::texture2DDescriptorWithPixelFormat_width_height_mipmapped(
                MTLPixelFormat::RGBA8Unorm,
                width,
                height,
                false,
            )
        };
        wanted.setUsage(MTLTextureUsage::RenderTarget | MTLTextureUsage::ShaderRead);
        wanted.setStorageMode(MTLStorageMode::Shared);
        let seen = gpu.newTextureWithDescriptor(&wanted).unwrap();

        // One unit of `screen` is a pixel, and one of `root` a point.
        let bounds = CGRect::new(CGPoint::ZERO, CGSize::new(width as f64, height as f64));
        let (screen, root) = (CALayer::new(), CALayer::new());
        let scale_by = f64::from(scale);
        for (layer, by) in [(&screen, 1.), (&root, scale_by)] {
            layer.setAnchorPoint(CGPoint::ZERO);
            let size = CGSize::new(width as f64 / by, height as f64 / by);
            layer.setBounds(CGRect::new(CGPoint::ZERO, size));
        }
        screen.setBackgroundColor(Some(&CGColor::new_srgb(1., 1., 1., 1.)));
        screen.setSublayerTransform(CATransform3D::new_scale(scale_by, scale_by, 1.));
        screen.addSublayer(&root);
        root.setGeometryFlipped(true);

        // SAFETY: The keys are Core Animation's own, and each value has the type of its key.
        let renderer = unsafe {
            let keys: [&NSString; 2] = [kCARendererColorSpace, kCARendererMetalCommandQueue];
            let values: [&AnyObject; 2] = [space.as_ref(), queue.as_ref()];
            let options = NSDictionary::from_slices(&keys, &values);
            CARenderer::rendererWithMTLTexture_options(
                &seen,
                Some(options.cast_unchecked::<AnyObject, AnyObject>()),
            )
        };
        renderer.setLayer(Some(&screen));
        renderer.setBounds(bounds);
        let [width, height] = size;
        let mut host = Host::new(device, root);
        host.fit(Size { width, height }, scale_by);
        if converted {
            host.show_on(space, shader);
        }
        Self {
            host,
            tiles: Tiles::new(Renderer::new(key, Format::Bgra8Unorm, 1)),
            renderer,
            queue,
            seen,
            size,
        }
    }

    pub fn show(&mut self, page: &Page) {
        self.tiles.show(page).unwrap();
    }

    /// What the layers show once every tile is drawn, as `Screen::draw` gives it.
    pub fn look(&mut self, pictures: &[Picture], scrolled: impl Fn(u32) -> [i32; 2]) -> Vec<u8> {
        loop {
            let plan = self
                .host
                .refresh(&mut self.tiles, Some([255; 3]), &scrolled, |_| None, &[]);
            if !plan.busy && plan.wanted.is_empty() {
                break;
            }
            for key in plan.wanted {
                self.tiles
                    .give(key, key.resample(&pictures[key.picture as usize]));
            }
            std::thread::sleep(Duration::from_millis(1));
        }
        CATransaction::flush();
        // SAFETY: No time stamp is given, which the SDK allows.
        unsafe {
            self.renderer
                .beginFrameAtTime_timeStamp(CACurrentMediaTime(), std::ptr::null_mut());
        }
        self.renderer.addUpdateRect(self.renderer.bounds());
        self.renderer.render();
        self.renderer.endFrame();
        // The renderer's work is before this in the queue.
        let last = self.queue.commandBuffer().unwrap();
        last.commit();
        last.waitUntilCompleted();
        let [width, height] = self.size.map(|side| side as usize);
        let mut pixels = vec![0u8; width * height * 4];
        let region = MTLRegion {
            origin: MTLOrigin { x: 0, y: 0, z: 0 },
            size: MTLSize {
                width,
                height,
                depth: 1,
            },
        };
        // SAFETY: The vector holds every row of the region.
        unsafe {
            self.seen.getBytes_bytesPerRow_fromRegion_mipmapLevel(
                NonNull::new(pixels.as_mut_ptr().cast()).unwrap(),
                width * 4,
                region,
                0,
            );
        }
        // Its first row is the bottom one, where the y axis of a Mac's layers starts.
        pixels.chunks(width * 4).rev().flatten().copied().collect()
    }
}
