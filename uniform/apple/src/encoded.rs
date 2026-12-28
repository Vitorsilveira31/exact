//! Pictures as the host has them.
use exact_uniform::Picture;
use objc2_core_foundation::{CFRetained, CGPoint, CGRect, CGSize};
use objc2_core_graphics::*;

/// A picture that is decoded when it is drawn, so that no more than its file is held.
pub struct Encoded(CFRetained<CGImage>, [u32; 2]);

// SAFETY: an image does not change, and Core Graphics draws one on any thread.
unsafe impl Send for Encoded {}
unsafe impl Sync for Encoded {}

impl Encoded {
    /// None for an image without a pixel.
    pub fn new(image: CFRetained<CGImage>) -> Option<Self> {
        let size = [CGImage::width(Some(&image)), CGImage::height(Some(&image))];
        let size = size.map(|side| side as u32);
        (!size.contains(&0)).then_some(Self(image, size))
    }

    pub fn size(&self) -> [u32; 2] {
        self.1
    }
}

impl exact_uniform::Encoded for Encoded {
    /// The picture in sRGB. One that cannot be read is clear.
    fn decode(&self) -> Picture {
        let [width, height] = self.1.map(|side| side as usize);
        let mut pixels = vec![0; width * height * 4];
        // SAFETY: the context has rows of this length in `pixels`, which outlive it.
        let context = unsafe {
            CGBitmapContextCreate(
                pixels.as_mut_ptr().cast(),
                width,
                height,
                8,
                width * 4,
                CGColorSpace::with_name(Some(kCGColorSpaceSRGB)).as_deref(),
                CGImageAlphaInfo::PremultipliedLast.0,
            )
        };
        CGContext::set_blend_mode(context.as_deref(), CGBlendMode::Copy);
        let size = CGSize::new(width as f64, height as f64);
        let all = CGRect::new(CGPoint::ZERO, size);
        CGContext::draw_image(context.as_deref(), all, Some(&self.0));
        drop(context);
        Picture::from_premultiplied(self.1, pixels)
    }
}
