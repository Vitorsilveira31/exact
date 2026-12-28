//! What an app's own surface draws text with on Apple platforms (LLP 1009 D11).
#![allow(non_upper_case_globals)]

use crate::apple_ffi::*;
use crate::Face;
use exact_gpu_surface::{Bitmap, Font, Glyphs, Metrics, Pixels};
use objc2::{class, msg_send, rc::Retained, runtime::AnyObject};
use std::ffi::c_void;
use std::ptr::null;

/// A grid of text takes four fonts at one size.
const MAX_FONTS: usize = 16;
/// A side of a bitmap ends here. The largest emoji of a grid is far smaller.
const MAX_PIXELS: i32 = 2048;
const MAX_SIZE: f32 = 1024.0;

const kCTFontTraitItalic: u32 = 1;
const kCFNumberDoubleType: CFIndex = 13;
const kCFNumberSInt32Type: CFIndex = 3;
/// The tag of the axis `wght`.
const WEIGHT: i32 = i32::from_be_bytes(*b"wght");

#[cfg_attr(target_os = "macos", link(name = "AppKit", kind = "framework"))]
#[cfg_attr(not(target_os = "macos"), link(name = "UIKit", kind = "framework"))]
extern "C" {}

#[link(name = "CoreFoundation", kind = "framework")]
extern "C" {
    fn CFNumberCreate(alloc: CFTypeRef, kind: CFIndex, value: *const c_void) -> CFTypeRef;
    fn CFBundleGetMainBundle() -> CFTypeRef;
    fn CFBundleCopyResourcesDirectoryURL(bundle: CFTypeRef) -> CFTypeRef;
    fn CFURLCreateWithFileSystemPathRelativeToBase(
        alloc: CFTypeRef,
        path: CFTypeRef,
        style: CFIndex,
        directory: u8,
        base: CFTypeRef,
    ) -> CFTypeRef;
}

#[link(name = "CoreText", kind = "framework")]
extern "C" {
    static kCTFontFamilyNameAttribute: CFTypeRef;
    static kCTFontTraitsAttribute: CFTypeRef;
    static kCTFontWeightTrait: CFTypeRef;
    static kCTFontSymbolicTrait: CFTypeRef;

    fn CTFontManagerCreateFontDescriptorsFromURL(url: CFTypeRef) -> CFTypeRef;
    fn CTFontDescriptorCreateWithAttributes(attributes: CFTypeRef) -> CFTypeRef;
    fn CTFontDescriptorCreateCopyWithVariation(
        descriptor: CFTypeRef,
        axis: CFTypeRef,
        value: CGFloat,
    ) -> CFTypeRef;
    fn CTFontCreateWithFontDescriptor(
        descriptor: CFTypeRef,
        size: CGFloat,
        matrix: *const c_void,
    ) -> CFTypeRef;
    fn CTFontCreateCopyWithSymbolicTraits(
        font: CFTypeRef,
        size: CGFloat,
        matrix: *const c_void,
        value: u32,
        mask: u32,
    ) -> CFTypeRef;
    fn CTFontCopyFamilyName(font: CFTypeRef) -> CFTypeRef;
    fn CTFontGetAscent(font: CFTypeRef) -> CGFloat;
    fn CTFontGetDescent(font: CFTypeRef) -> CGFloat;
}

/// [`Glyphs`] in the fonts of the device and of the app.
pub struct SystemGlyphs {
    declared: &'static [Face],
    fonts: Vec<(Key, OwnedCf)>,
    spaces: Spaces,
}

struct Key {
    family: String,
    weight: u16,
    italic: bool,
    size: f32,
}
impl Key {
    fn is(&self, font: &Font<'_>) -> bool {
        (&*self.family, self.weight, self.italic) == (font.family, font.weight, font.italic)
            && self.size == font.size
    }
}

impl SystemGlyphs {
    /// `declared` holds the faces of the app's `font` declarations.
    pub fn new(declared: &'static [Face]) -> Self {
        Self {
            declared,
            fonts: Vec::new(),
            spaces: Spaces::new(),
        }
    }

    /// The place in `fonts` of the font that CSS would choose.
    fn find(&mut self, font: &Font<'_>) -> usize {
        let size = if font.size > 0.0 { font.size } else { 1.0 };
        let font = &Font {
            size: size.min(MAX_SIZE),
            ..*font
        };
        if let Some(at) = self.fonts.iter().position(|(key, _)| key.is(font)) {
            return at;
        }
        if self.fonts.len() == MAX_FONTS {
            self.fonts.remove(0);
        }
        let size = f64::from(font.size);
        let found = if monospaced(font.family) || font.family.eq_ignore_ascii_case("system-ui") {
            None
        } else {
            bundled(self.declared, font, size).or_else(|| installed(font.family, font, size))
        };
        let key = Key {
            family: font.family.into(),
            weight: font.weight,
            italic: font.italic,
            size: font.size,
        };
        let found = found.unwrap_or_else(|| system(font, size));
        self.fonts.push((key, found));
        self.fonts.len() - 1
    }
}

impl Glyphs for SystemGlyphs {
    #[allow(unsafe_code)]
    fn metrics(&mut self, font: &Font<'_>) -> Metrics {
        let at = self.find(font);
        let font = &self.fonts[at].1;
        // SAFETY: `font` is a live `CTFontRef`.
        let [ascent, descent] = unsafe {
            [
                CTFontGetAscent(font.as_ptr()),
                CTFontGetDescent(font.as_ptr()),
            ]
        };
        Metrics {
            advance: advance("0", font),
            ascent: ascent as f32,
            descent: descent as f32,
        }
    }

    fn rasterize(&mut self, cluster: &str, font: &Font<'_>) -> Option<Bitmap> {
        let at = self.find(font);
        let own = &self.fonts[at].1;
        let line = layout(&cluster.encode_utf16().collect::<Vec<_>>(), own)?;
        let runs = glyph_runs(&line);
        let mut color = false;
        let mut placed = Vec::with_capacity(runs.len());
        for run in &runs {
            let font = run.font.unwrap_or_else(|| own.as_ptr());
            let name = postscript_name(font);
            // Core Text draws what no font has as a box, from a font of its own or as glyph 0.
            if name.ends_with("LastResort") || run.glyphs.contains(&0) {
                return None;
            }
            color |= has_color(font, &name);
            placed.push((font, &*run.glyphs, &*run.positions));
        }
        let Some(ink) = bounds(&placed) else {
            return Some(Bitmap {
                size: [0; 2],
                left: 0,
                top: 0,
                pixels: Pixels::Alpha(Vec::new()),
            });
        };
        let drawn = self.spaces.draw(&placed, ink, color, MAX_PIXELS)?;
        Some(Bitmap {
            size: drawn.size,
            left: drawn.left,
            top: drawn.top,
            pixels: if color {
                Pixels::Color(drawn.pixels)
            } else {
                Pixels::Alpha(drawn.pixels)
            },
        })
    }
}

#[allow(unsafe_code)]
fn advance(text: &str, font: &OwnedCf) -> f32 {
    let Some(line) = layout(&text.encode_utf16().collect::<Vec<_>>(), font) else {
        return 0.0;
    };
    let [mut ascent, mut descent, mut leading] = [0.0; 3];
    // SAFETY: `line` is a live `CTLineRef`, and each pointer is to a value of this call.
    unsafe {
        CTLineGetTypographicBounds(line.as_ptr(), &mut ascent, &mut descent, &mut leading) as f32
    }
}

/// The nearest face that the app declares for the family: first by its slant, then by its weight.
#[allow(unsafe_code)]
fn bundled(declared: &[Face], font: &Font<'_>, size: CGFloat) -> Option<OwnedCf> {
    let same = |face: &&Face| face.family.eq_ignore_ascii_case(font.family);
    let near = |face: &&Face| {
        let [low, high] = face.weights;
        (
            face.italic != font.italic,
            font.weight.abs_diff(font.weight.clamp(low, high)),
        )
    };
    let face = declared.iter().filter(same).min_by_key(near)?;
    let path = string(face.source)?;
    // SAFETY: Each call gets live objects and answers one that we own, or null.
    unsafe {
        let bundle = CFBundleGetMainBundle();
        let base = OwnedCf::own(CFBundleCopyResourcesDirectoryURL(bundle))?;
        let url =
            CFURLCreateWithFileSystemPathRelativeToBase(null(), path.as_ptr(), 0, 0, base.as_ptr());
        let url = OwnedCf::own(url)?;
        let held = OwnedCf::own(CTFontManagerCreateFontDescriptorsFromURL(url.as_ptr()))?;
        if CFArrayGetCount(held.as_ptr()) == 0 {
            return None;
        }
        // A font without the axis is as it was.
        let weight = font.weight.clamp(face.weights[0], face.weights[1]);
        let descriptor = OwnedCf::own(CTFontDescriptorCreateCopyWithVariation(
            CFArrayGetValueAtIndex(held.as_ptr(), 0),
            integer(WEIGHT)?.as_ptr(),
            weight.into(),
        ))?;
        OwnedCf::own(CTFontCreateWithFontDescriptor(
            descriptor.as_ptr(),
            size,
            null(),
        ))
    }
}

/// A font that the device has. Core Text answers another family when it does not have this one.
#[allow(unsafe_code)]
fn installed(family: &str, font: &Font<'_>, size: CGFloat) -> Option<OwnedCf> {
    let slant = integer(if font.italic {
        kCTFontTraitItalic as i32
    } else {
        0
    })?;
    // SAFETY: The keys are constants of Core Text. Each call gets live objects and answers one
    // that we own, or null.
    unsafe {
        let traits = dictionary(&[
            (kCTFontWeightTrait, &double(weight(font.weight))?),
            (kCTFontSymbolicTrait, &slant),
        ])?;
        let attributes = dictionary(&[
            (kCTFontFamilyNameAttribute, &string(family)?),
            (kCTFontTraitsAttribute, &traits),
        ])?;
        let descriptor = OwnedCf::own(CTFontDescriptorCreateWithAttributes(attributes.as_ptr()))?;
        let found = OwnedCf::own(CTFontCreateWithFontDescriptor(
            descriptor.as_ptr(),
            size,
            null(),
        ))?;
        let name = text(&OwnedCf::own(CTFontCopyFamilyName(found.as_ptr()))?)?;
        name.eq_ignore_ascii_case(family).then_some(found)
    }
}

/// The system's font. Core Text names no monospaced one, so AppKit or UIKit answers. Fonts are
/// immutable, and neither framework binds them to the main thread.
#[allow(unsafe_code)]
fn system(font: &Font<'_>, size: CGFloat) -> OwnedCf {
    #[cfg(target_os = "macos")]
    let class = class!(NSFont);
    #[cfg(not(target_os = "macos"))]
    let class = class!(UIFont);
    let weight = weight(font.weight);
    // SAFETY: Both methods take two `CGFloat`s and answer a font, which is a `CTFontRef` too.
    let upright = unsafe {
        let made: Retained<AnyObject> = if monospaced(font.family) {
            msg_send![class, monospacedSystemFontOfSize: size, weight: weight]
        } else {
            msg_send![class, systemFontOfSize: size, weight: weight]
        };
        OwnedCf::own(Retained::into_raw(made).cast_const().cast()).expect("a font is an object")
    };
    if !font.italic {
        return upright;
    }
    // SAFETY: `upright` is a live `CTFontRef`.
    let italic = OwnedCf::own(unsafe {
        CTFontCreateCopyWithSymbolicTraits(
            upright.as_ptr(),
            size,
            null(),
            kCTFontTraitItalic,
            kCTFontTraitItalic,
        )
    });
    italic.unwrap_or(upright)
}

fn monospaced(family: &str) -> bool {
    ["ui-monospace", "monospace"]
        .iter()
        .any(|name| name.eq_ignore_ascii_case(family))
}

/// Apple's scale for a CSS weight, from `ultraLight` to `black`.
fn weight(css: u16) -> CGFloat {
    const STOPS: [CGFloat; 9] = [-0.8, -0.6, -0.4, 0.0, 0.23, 0.3, 0.4, 0.56, 0.62];
    let place = CGFloat::from(css.clamp(100, 900)) / 100.0 - 1.0;
    let low = place as usize;
    let high = (low + 1).min(8);
    STOPS[low] + (STOPS[high] - STOPS[low]) * place.fract()
}

#[allow(unsafe_code)]
fn string(text: &str) -> Option<OwnedCf> {
    let units: Vec<u16> = text.encode_utf16().collect();
    // SAFETY: `units` is live for the call, which copies it.
    OwnedCf::own(unsafe {
        CFStringCreateWithCharacters(null(), units.as_ptr(), units.len() as CFIndex)
    })
}
#[allow(unsafe_code)]
fn integer(value: i32) -> Option<OwnedCf> {
    // SAFETY: The call copies the four bytes that its kind names.
    OwnedCf::own(unsafe { CFNumberCreate(null(), kCFNumberSInt32Type, (&raw const value).cast()) })
}
#[allow(unsafe_code)]
fn double(value: CGFloat) -> Option<OwnedCf> {
    // SAFETY: The call copies the eight bytes that its kind names.
    OwnedCf::own(unsafe { CFNumberCreate(null(), kCFNumberDoubleType, (&raw const value).cast()) })
}

#[cfg(test)]
#[path = "apple_glyphs_tests.rs"]
mod tests;
