//! Pictures as the host has them.
use exact_uniform::{Bytes, Picture, RasterKey};
use objc2::{
    AnyThread, msg_send,
    rc::{Retained, autoreleasepool},
};
use objc2_core_foundation::{CFRetained, CGPoint, CGRect, CGSize};
use objc2_core_graphics::*;
use objc2_foundation::{NSDiscardableContent, NSPurgeableData};
use std::{ffi::c_void, sync::Mutex};

/// How many rasters of a picture are kept, and from how many bytes on.
const RASTERS: usize = 2;
const LARGE: usize = 1 << 16;

/// A picture that is decoded when it is drawn, so that no more than its file is held.
pub struct Encoded {
    image: CFRetained<CGImage>,
    size: [u32; 2],
    /// What boxes showed of it, the last one last, in memory that the system takes when it is short.
    rasters: Mutex<Vec<(RasterKey, Retained<NSPurgeableData>)>>,
}

// SAFETY: an image does not change, and Core Graphics draws one on any thread. One thread at a time
// has the rasters.
unsafe impl Send for Encoded {}
unsafe impl Sync for Encoded {}

impl Encoded {
    /// None for an image without a pixel.
    pub fn new(image: CFRetained<CGImage>) -> Option<Self> {
        let size = [CGImage::width(Some(&image)), CGImage::height(Some(&image))];
        let size = size.map(|side| side as u32);
        (!size.contains(&0)).then(|| Self {
            image,
            size,
            rasters: Mutex::default(),
        })
    }

    pub fn size(&self) -> [u32; 2] {
        self.size
    }

    /// A raster that is kept, unless the system took it.
    fn kept(&self, key: &RasterKey) -> Option<Bytes> {
        let mut rasters = self.rasters.lock().unwrap();
        let at = rasters.iter().position(|(kept, _)| kept == key)?;
        let raster = rasters.remove(at);
        if !raster.1.beginContentAccess() {
            return None;
        }
        let mut pixels = Bytes::zeros(raster.1.len());
        // SAFETY: Nothing changes the data, and it is there until the access ends.
        pixels.copy_from_slice(unsafe { raster.1.as_bytes_unchecked() });
        raster.1.endContentAccess();
        rasters.push(raster);
        Some(pixels)
    }

    fn keep(&self, key: RasterKey, pixels: &[u8]) {
        let bytes = pixels.as_ptr().cast::<c_void>();
        // SAFETY: This is `NSData`'s initializer, which copies the bytes.
        let data: Retained<NSPurgeableData> = unsafe {
            msg_send![NSPurgeableData::alloc(), initWithBytes: bytes, length: pixels.len()]
        };
        // New data is being accessed.
        data.endContentAccess();
        let mut rasters = self.rasters.lock().unwrap();
        if rasters.len() == RASTERS {
            rasters.remove(0);
        }
        rasters.push((key, data));
    }
}

impl exact_uniform::Encoded for Encoded {
    fn raster(&self, key: &RasterKey) -> Bytes {
        autoreleasepool(|_| {
            self.kept(key).unwrap_or_else(|| {
                let pixels = key.resample(&self.decode());
                if pixels.len() >= LARGE {
                    self.keep(*key, &pixels);
                }
                pixels
            })
        })
    }

    /// The picture in sRGB. One that cannot be read is clear.
    fn decode(&self) -> Picture {
        let [width, height] = self.size.map(|side| side as usize);
        let mut pixels = Bytes::zeros(width * height * 4);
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
        // The thread has no pool of its own, and the decoded image is in one until the pool ends.
        autoreleasepool(|_| {
            CGContext::draw_image(context.as_deref(), all, Some(&self.image));
            drop(context);
        });
        Picture::from_premultiplied(self.size, pixels)
    }
}

#[cfg(all(test, target_os = "macos"))]
mod tests {
    use super::*;
    use exact_painted::{Clip, Drawing, Figure};
    use exact_uniform::{Encoded as _, Item, Pictures, Scheme, Vectors, lower};

    /// What a box of 200 by 300 pixels shows of a picture of `size`.
    fn key(size: [u32; 2]) -> RasterKey {
        let picture = exact_painted::Picture {
            kind: 0,
            source: "photo".into(),
            fit: 0,
            tinted: false,
            extend: 0,
        };
        let drawing = Drawing {
            node: 1,
            rectangle: (0., 0., 200., 300.),
            paint: None,
            patterns: 0,
            decor: None,
            text: None,
            glyphs: None,
            font: None,
            heading: None,
            colour: None,
            figure: Some(Box::new(Figure::Picture(picture))),
            drawn_by_role: None,
            unread: None,
            clip: Clip::Unclipped,
            within: None,
            faded: None,
        };
        let mut pictures = Pictures::default();
        pictures.insert("photo", size);
        let vectors = Vectors::default();
        let page = lower(&[drawing], &[], &pictures, &vectors, Scheme::Light, 1.).unwrap();
        match page.items[..] {
            [Item::Image(image)] => image.key,
            _ => panic!("not one picture: {:?}", page.items),
        }
    }

    #[test]
    fn a_box_shows_the_same_when_the_system_took_what_was_made_for_it() {
        let size = [320, 480];
        let mut pixels: Vec<u8> = (0..size[0] * size[1])
            .flat_map(|at| [at as u8, (at / size[0]) as u8, 90, 255])
            .collect();
        // SAFETY: `pixels` has the rows that this says, and outlives the context.
        let image = unsafe {
            let context = CGBitmapContextCreate(
                pixels.as_mut_ptr().cast(),
                size[0] as usize,
                size[1] as usize,
                8,
                size[0] as usize * 4,
                CGColorSpace::with_name(Some(kCGColorSpaceSRGB)).as_deref(),
                CGImageAlphaInfo::PremultipliedLast.0,
            );
            CGBitmapContextCreateImage(context.as_deref())
        };
        let picture = Encoded::new(image.unwrap()).unwrap();
        let key = key(size);
        assert!(picture.kept(&key).is_none());
        let made = picture.raster(&key);
        assert_eq!(made, key.resample(&picture.decode()));
        assert!(picture.kept(&key).is_some_and(|kept| kept == made));

        picture.rasters.lock().unwrap()[0]
            .1
            .discardContentIfPossible();
        assert!(picture.kept(&key).is_none());
        assert_eq!(picture.raster(&key), made);
        assert!(picture.kept(&key).is_some_and(|kept| kept == made));
    }
}
