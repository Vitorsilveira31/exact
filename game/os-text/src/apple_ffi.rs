//! Apple CoreText + CoreGraphics FFI backend for `exact-game-os-text`.
//!
//! Strictly session-scoped (`P12`: zero process-wide mutable state). Every Core
//! Foundation / Core Text / Core Graphics object returned by a Create or Copy
//! function is immediately wrapped in an RAII [`OwnedCf`] handle that calls
//! `CFRelease` on drop.
#![allow(non_upper_case_globals)]

use crate::decode::MAX_GLYPH_DIM;
use exact_gpu_painter::{ExglGlyph, ExglLine, ExglRun, GlyphBitmap, GlyphFormat};
use std::collections::HashMap;
use std::ffi::c_void;
use std::ptr::NonNull;

pub(crate) type CFIndex = isize;
pub(crate) type CFTypeRef = *const c_void;
pub(crate) type CGFloat = f64;
pub(crate) type CGGlyph = u16;
type CTFontOrientation = u32;
type CTFontSymbolicTraits = u32;

#[repr(C)]
#[derive(Clone, Copy, Debug, Default)]
struct CFRange {
    location: CFIndex,
    length: CFIndex,
}

#[repr(C)]
#[derive(Clone, Copy, Debug, Default)]
pub(crate) struct CGPoint {
    x: CGFloat,
    y: CGFloat,
}

#[repr(C)]
#[derive(Clone, Copy, Debug, Default)]
pub(crate) struct CGSize {
    width: CGFloat,
    height: CGFloat,
}

#[repr(C)]
#[derive(Clone, Copy, Debug, Default)]
pub(crate) struct CGRect {
    origin: CGPoint,
    size: CGSize,
}

const kCFStringEncodingUTF8: u32 = 0x0800_0100;
const kCTFontUIFontSystem: u32 = 2;
const kCTFontUIFontEmphasizedSystem: u32 = 3;
const kCTFontOrientationDefault: CTFontOrientation = 0;
const kCTFontTraitColorGlyphs: CTFontSymbolicTraits = 1 << 13;
const kCGImageAlphaNone: u32 = 0;
const kCGImageAlphaPremultipliedLast: u32 = 1;
const MAX_INTERNED_FACES: usize = 256;

#[link(name = "CoreFoundation", kind = "framework")]
extern "C" {
    static kCFTypeDictionaryKeyCallBacks: c_void;
    static kCFTypeDictionaryValueCallBacks: c_void;

    fn CFRetain(cf: CFTypeRef) -> CFTypeRef;
    fn CFRelease(cf: CFTypeRef);
    pub(crate) fn CFStringCreateWithCharacters(
        alloc: CFTypeRef,
        chars: *const u16,
        num_chars: CFIndex,
    ) -> CFTypeRef;
    fn CFStringGetLength(string: CFTypeRef) -> CFIndex;
    fn CFStringGetCString(
        string: CFTypeRef,
        buffer: *mut u8,
        buffer_size: CFIndex,
        encoding: u32,
    ) -> u8;
    fn CFDictionaryCreate(
        alloc: CFTypeRef,
        keys: *const CFTypeRef,
        values: *const CFTypeRef,
        num_values: CFIndex,
        key_callbacks: *const c_void,
        value_callbacks: *const c_void,
    ) -> CFTypeRef;
    fn CFDictionaryGetValue(dict: CFTypeRef, key: CFTypeRef) -> CFTypeRef;
    pub(crate) fn CFArrayGetCount(array: CFTypeRef) -> CFIndex;
    pub(crate) fn CFArrayGetValueAtIndex(array: CFTypeRef, idx: CFIndex) -> CFTypeRef;
    fn CFAttributedStringCreate(
        alloc: CFTypeRef,
        string: CFTypeRef,
        attributes: CFTypeRef,
    ) -> CFTypeRef;
}

#[link(name = "CoreText", kind = "framework")]
extern "C" {
    static kCTFontAttributeName: CFTypeRef;

    fn CTFontCreateUIFontForLanguage(ui_type: u32, size: CGFloat, language: CFTypeRef)
        -> CFTypeRef;
    fn CTFontCreateCopyWithAttributes(
        font: CFTypeRef,
        size: CGFloat,
        matrix: *const c_void,
        attributes: CFTypeRef,
    ) -> CFTypeRef;
    fn CTFontCopyPostScriptName(font: CFTypeRef) -> CFTypeRef;
    fn CTFontGetSize(font: CFTypeRef) -> CGFloat;
    fn CTFontGetSymbolicTraits(font: CFTypeRef) -> CTFontSymbolicTraits;
    fn CTFontGetBoundingRectsForGlyphs(
        font: CFTypeRef,
        orientation: CTFontOrientation,
        glyphs: *const CGGlyph,
        bounding_rects: *mut CGRect,
        count: CFIndex,
    ) -> CGRect;
    fn CTFontDrawGlyphs(
        font: CFTypeRef,
        glyphs: *const CGGlyph,
        positions: *const CGPoint,
        count: usize,
        context: CFTypeRef,
    );
    fn CTLineCreateWithAttributedString(attr_string: CFTypeRef) -> CFTypeRef;
    pub(crate) fn CTLineGetTypographicBounds(
        line: CFTypeRef,
        ascent: *mut CGFloat,
        descent: *mut CGFloat,
        leading: *mut CGFloat,
    ) -> f64;
    fn CTLineGetGlyphRuns(line: CFTypeRef) -> CFTypeRef;
    fn CTRunGetGlyphCount(run: CFTypeRef) -> CFIndex;
    fn CTRunGetAttributes(run: CFTypeRef) -> CFTypeRef;
    fn CTRunGetGlyphs(run: CFTypeRef, range: CFRange, buffer: *mut CGGlyph);
    fn CTRunGetPositions(run: CFTypeRef, range: CFRange, buffer: *mut CGPoint);
    fn CTRunGetAdvances(run: CFTypeRef, range: CFRange, buffer: *mut CGSize);
    fn CTRunGetStringIndices(run: CFTypeRef, range: CFRange, buffer: *mut CFIndex);
}

#[link(name = "CoreGraphics", kind = "framework")]
extern "C" {
    fn CGColorSpaceCreateDeviceGray() -> CFTypeRef;
    fn CGColorSpaceCreateDeviceRGB() -> CFTypeRef;
    fn CGBitmapContextCreate(
        data: *mut c_void,
        width: usize,
        height: usize,
        bits_per_component: usize,
        bytes_per_row: usize,
        space: CFTypeRef,
        bitmap_info: u32,
    ) -> CFTypeRef;
    fn CGContextSetAllowsAntialiasing(c: CFTypeRef, allows: bool);
    fn CGContextSetShouldAntialias(c: CFTypeRef, should: bool);
    fn CGContextSetAllowsFontSmoothing(c: CFTypeRef, allows: bool);
    fn CGContextSetShouldSmoothFonts(c: CFTypeRef, should: bool);
    fn CGContextSetGrayFillColor(c: CFTypeRef, gray: CGFloat, alpha: CGFloat);
    fn CGContextSetRGBFillColor(
        c: CFTypeRef,
        red: CGFloat,
        green: CGFloat,
        blue: CGFloat,
        alpha: CGFloat,
    );
}

/// RAII wrapper for any owned Core Foundation / Core Text / Core Graphics object.
pub(crate) struct OwnedCf(NonNull<c_void>);

impl OwnedCf {
    pub fn own(ptr: CFTypeRef) -> Option<Self> {
        NonNull::new(ptr.cast_mut()).map(Self)
    }

    #[allow(unsafe_code)]
    fn retain(ptr: CFTypeRef) -> Option<Self> {
        if ptr.is_null() {
            return None;
        }
        // SAFETY: `ptr` is a non-null live CF object borrowed from a parent CF container;
        // `CFRetain` increments its retain count and transfers ownership of that +1 ref to `OwnedCf`.
        let retained = unsafe { CFRetain(ptr) };
        Self::own(retained)
    }

    pub fn as_ptr(&self) -> CFTypeRef {
        self.0.as_ptr().cast_const()
    }
}

impl Drop for OwnedCf {
    #[allow(unsafe_code)]
    fn drop(&mut self) {
        // SAFETY: `OwnedCf` holds exactly one owned retain count on a live CF object and releases it once.
        unsafe { CFRelease(self.0.as_ptr().cast_const()) };
    }
}

/// Lays out one line in `font`. CoreText takes the characters that it lacks from other fonts.
#[allow(unsafe_code)]
pub(crate) fn layout(text: &[u16], font: &OwnedCf) -> Option<OwnedCf> {
    // SAFETY: `text` is live for the call, which copies it.
    let string = OwnedCf::own(unsafe {
        CFStringCreateWithCharacters(std::ptr::null(), text.as_ptr(), text.len() as CFIndex)
    })?;
    // SAFETY: The key is a constant of CoreText.
    let attributes = dictionary(&[(unsafe { kCTFontAttributeName }, font)])?;
    // SAFETY: Both objects are live, and the string keeps what it needs of them.
    let string = OwnedCf::own(unsafe {
        CFAttributedStringCreate(std::ptr::null(), string.as_ptr(), attributes.as_ptr())
    })?;
    // SAFETY: `string` is a live attributed string.
    OwnedCf::own(unsafe { CTLineCreateWithAttributedString(string.as_ptr()) })
}

#[allow(unsafe_code)]
pub(crate) fn dictionary(entries: &[(CFTypeRef, &OwnedCf)]) -> Option<OwnedCf> {
    let keys: Vec<_> = entries.iter().map(|(key, _)| *key).collect();
    let values: Vec<_> = entries.iter().map(|(_, value)| value.as_ptr()).collect();
    // SAFETY: Every key and value is a live object, which the dictionary retains.
    OwnedCf::own(unsafe {
        CFDictionaryCreate(
            std::ptr::null(),
            keys.as_ptr(),
            values.as_ptr(),
            entries.len() as CFIndex,
            &raw const kCFTypeDictionaryKeyCallBacks,
            &raw const kCFTypeDictionaryValueCallBacks,
        )
    })
}

const ALL: CFRange = CFRange {
    location: 0,
    length: 0,
};

/// Glyphs of one font in a line. The pointers live as long as the line.
pub(crate) struct Run {
    run: CFTypeRef,
    pub font: Option<CFTypeRef>,
    pub glyphs: Vec<CGGlyph>,
    pub positions: Vec<CGPoint>,
}

#[allow(unsafe_code)]
pub(crate) fn glyph_runs(line: &OwnedCf) -> Vec<Run> {
    // SAFETY: `line` is a live `CTLineRef` and owns the array of its runs.
    let array = unsafe { CTLineGetGlyphRuns(line.as_ptr()) };
    if array.is_null() {
        return Vec::new();
    }
    // SAFETY: `array` is live, and each index is below its count.
    let count = unsafe { CFArrayGetCount(array) };
    let runs = (0..count).map(|index| unsafe { CFArrayGetValueAtIndex(array, index) });
    runs.filter(|run| !run.is_null())
        .filter_map(|run| {
            // SAFETY: `run` is a live `CTRunRef` of `line`. Both buffers have the length of its
            // glyphs, and an empty range copies all of them.
            unsafe {
                let count = usize::try_from(CTRunGetGlyphCount(run)).unwrap_or(0);
                let mut glyphs = vec![0; count];
                let mut positions = vec![CGPoint::default(); count];
                CTRunGetGlyphs(run, ALL, glyphs.as_mut_ptr());
                CTRunGetPositions(run, ALL, positions.as_mut_ptr());
                let attributes = CTRunGetAttributes(run);
                let font = (!attributes.is_null())
                    .then(|| CFDictionaryGetValue(attributes, kCTFontAttributeName))
                    .filter(|font| !font.is_null());
                (count > 0).then_some(Run {
                    run,
                    font,
                    glyphs,
                    positions,
                })
            }
        })
        .collect()
}

/// A live `CTFontRef`, its glyphs and where each stands.
pub(crate) type Placed<'a> = (CFTypeRef, &'a [CGGlyph], &'a [CGPoint]);

/// The rectangle that holds the ink of every glyph, with y upwards. None without any ink.
#[allow(unsafe_code)]
pub(crate) fn bounds(runs: &[Placed<'_>]) -> Option<CGRect> {
    let mut all: Option<[CGFloat; 4]> = None;
    for (font, glyphs, positions) in runs {
        let mut rects = vec![CGRect::default(); glyphs.len()];
        // SAFETY: `font` is live, and `rects` has the length of `glyphs`.
        unsafe {
            CTFontGetBoundingRectsForGlyphs(
                *font,
                kCTFontOrientationDefault,
                glyphs.as_ptr(),
                rects.as_mut_ptr(),
                glyphs.len() as CFIndex,
            );
        }
        for (rect, at) in rects.iter().zip(*positions) {
            let (x, y) = (rect.origin.x + at.x, rect.origin.y + at.y);
            let edges = [x, y, x + rect.size.width, y + rect.size.height];
            let inked = rect.size.width > 0.0 && rect.size.height > 0.0;
            if !inked || !edges.iter().all(|edge| edge.is_finite()) {
                continue;
            }
            let [left, bottom, right, top] = all.unwrap_or(edges);
            all = Some([
                left.min(edges[0]),
                bottom.min(edges[1]),
                right.max(edges[2]),
                top.max(edges[3]),
            ]);
        }
    }
    all.map(|[x, y, right, top]| CGRect {
        origin: CGPoint { x, y },
        size: CGSize {
            width: right - x,
            height: top - y,
        },
    })
}

/// Rows from the top, with a pixel around the ink for its soft edge.
pub(crate) struct Drawn {
    pub size: [u32; 2],
    /// From the pen to the left edge.
    pub left: i32,
    /// From the baseline up to the top edge.
    pub top: i32,
    pub pixels: Vec<u8>,
}

/// The colour spaces of coverage and of colour.
pub(crate) struct Spaces {
    gray: OwnedCf,
    rgb: OwnedCf,
}
impl Spaces {
    #[allow(unsafe_code)]
    pub fn new() -> Self {
        // SAFETY: Neither call takes an argument, and each returns an object that we own.
        let [gray, rgb] = unsafe {
            [
                CGColorSpaceCreateDeviceGray(),
                CGColorSpaceCreateDeviceRGB(),
            ]
        };
        Self {
            gray: OwnedCf::own(gray).expect("CGColorSpaceGray"),
            rgb: OwnedCf::own(rgb).expect("CGColorSpaceRGB"),
        }
    }
    /// Draws in white, one byte of coverage for each pixel or four of premultiplied `color`.
    /// Each side ends at `limit` pixels.
    #[allow(unsafe_code)]
    pub fn draw(&self, runs: &[Placed<'_>], ink: CGRect, color: bool, limit: i32) -> Option<Drawn> {
        // Core Graphics counts y upwards, and its first row in memory is the top one.
        let (left, bottom) = (
            ink.origin.x.floor() as i32 - 1,
            ink.origin.y.floor() as i32 - 1,
        );
        let right = (ink.origin.x + ink.size.width).ceil() as i32 + 1;
        let top = (ink.origin.y + ink.size.height).ceil() as i32 + 1;
        let width = (right - left).clamp(1, limit) as usize;
        let height = (top - bottom).clamp(1, limit) as usize;
        let (space, bytes, info) = if color {
            (&self.rgb, 4, kCGImageAlphaPremultipliedLast)
        } else {
            (&self.gray, 1, kCGImageAlphaNone)
        };
        let mut pixels = vec![0u8; width * height * bytes];
        // SAFETY: `pixels` holds `height` rows of `width * bytes`, and neither moves nor ends
        // before the context, which is dropped below.
        let context = OwnedCf::own(unsafe {
            CGBitmapContextCreate(
                pixels.as_mut_ptr().cast::<c_void>(),
                width,
                height,
                8,
                width * bytes,
                space.as_ptr(),
                info,
            )
        })?;
        // SAFETY: `context` is live.
        unsafe {
            CGContextSetAllowsAntialiasing(context.as_ptr(), true);
            CGContextSetShouldAntialias(context.as_ptr(), true);
            CGContextSetAllowsFontSmoothing(context.as_ptr(), false);
            CGContextSetShouldSmoothFonts(context.as_ptr(), false);
            if color {
                CGContextSetRGBFillColor(context.as_ptr(), 1.0, 1.0, 1.0, 1.0);
            } else {
                CGContextSetGrayFillColor(context.as_ptr(), 1.0, 1.0);
            }
        }
        for (font, glyphs, positions) in runs {
            let moved = positions.iter().map(|at| CGPoint {
                x: at.x - f64::from(left),
                y: at.y - f64::from(bottom),
            });
            let moved: Vec<_> = moved.collect();
            // SAFETY: `font` and `context` are live, and there is a place for each glyph.
            unsafe {
                CTFontDrawGlyphs(
                    *font,
                    glyphs.as_ptr(),
                    moved.as_ptr(),
                    glyphs.len(),
                    context.as_ptr(),
                );
            }
        }
        drop(context);
        Some(Drawn {
            size: [width as u32, height as u32],
            left,
            top: bottom + height as i32,
            pixels,
        })
    }
}

/// Whether the font's glyphs bring their own colours.
#[allow(unsafe_code)]
pub(crate) fn has_color(font: CFTypeRef, name: &str) -> bool {
    // SAFETY: Every caller passes a live `CTFontRef`.
    let traits = unsafe { CTFontGetSymbolicTraits(font) };
    traits & kCTFontTraitColorGlyphs != 0 || name.to_ascii_lowercase().contains("emoji")
}

struct InternedFace {
    font: OwnedCf,
    is_color: bool,
    ps_name: String,
}

/// Session-owned Apple CoreText + CoreGraphics text shaper and glyph rasterizer (`P12`).
pub struct AppleCoreText {
    faces: Vec<InternedFace>,
    face_by_name: HashMap<String, u32>,
    spaces: Spaces,
}

impl AppleCoreText {
    pub fn new() -> Self {
        Self {
            faces: Vec::new(),
            face_by_name: HashMap::new(),
            spaces: Spaces::new(),
        }
    }

    /// Returns the number of interned font faces in this session.
    pub fn face_count(&self) -> usize {
        self.faces.len()
    }

    /// Returns the PostScript name of an interned face, if present.
    pub fn face_name(&self, face_index: u32) -> Option<&str> {
        self.faces
            .get(face_index as usize)
            .map(|f| f.ps_name.as_str())
    }

    /// Shapes one UTF-8 line using CoreText (`CTLine`) with automatic font fallback
    /// (including `AppleColorEmoji`), returning an `ExglLine` in Y-down pixel coordinates.
    #[allow(unsafe_code)]
    pub fn shape_line(
        &mut self,
        text: &str,
        size_px: f32,
        bold: bool,
        color_rgba: u32,
        decorations: u8,
    ) -> ExglLine {
        let size = if size_px.is_finite() && size_px > 0.0 {
            size_px
        } else {
            16.0
        };
        let ui_kind = if bold {
            kCTFontUIFontEmphasizedSystem
        } else {
            kCTFontUIFontSystem
        };
        // SAFETY: `ui_kind` is a valid CoreText UI font constant; null language requests the
        // system UI font; returned `CTFontRef` is owned and wrapped in `OwnedCf`.
        let Some(base_font) = OwnedCf::own(unsafe {
            CTFontCreateUIFontForLanguage(ui_kind, f64::from(size), std::ptr::null())
        }) else {
            return ExglLine::default();
        };

        let utf16: Vec<u16> = text.encode_utf16().collect();
        let u16_to_utf8 = utf16_to_utf8_table(text, utf16.len());

        let Some(line) = layout(&utf16, &base_font) else {
            return ExglLine::default();
        };

        let mut ascent: CGFloat = 0.0;
        let mut descent: CGFloat = 0.0;
        let mut leading: CGFloat = 0.0;
        // SAFETY: `line` is a live `CTLineRef` and the three metric pointers are valid stack locals.
        let width = unsafe {
            CTLineGetTypographicBounds(line.as_ptr(), &mut ascent, &mut descent, &mut leading)
        };
        let ascent_f32 = (ascent as f32).max(size * 0.8);
        let descent_f32 = (descent as f32).max(0.0);
        let leading_f32 = (leading as f32).max(0.0);
        let line_h = (ascent_f32 + descent_f32 + leading_f32).max(size * 1.15);

        let mut runs = Vec::new();
        for run in glyph_runs(&line) {
            let n = run.glyphs.len();
            let effective_font = run.font.unwrap_or_else(|| base_font.as_ptr());
            let (face_index, is_color, run_size) = self.intern_font(effective_font, size);

            let mut advances = vec![CGSize::default(); n];
            let mut indices = vec![0isize; n];
            // SAFETY: `run.run` is a live `CTRunRef` of `line` with `n` glyphs, and both
            // buffers have length `n`. An empty range copies all of them.
            unsafe {
                CTRunGetAdvances(run.run, ALL, advances.as_mut_ptr());
                CTRunGetStringIndices(run.run, ALL, indices.as_mut_ptr());
            }

            let mut exgl_glyphs = Vec::with_capacity(n);
            let text_len_u32 = text.len() as u32;
            for i in 0..n {
                let u16_idx = indices[i].clamp(0, utf16.len() as CFIndex) as usize;
                let s0 = u16_to_utf8[u16_idx];
                let s1 = if i + 1 < n {
                    let next_u16 = indices[i + 1].clamp(0, utf16.len() as CFIndex) as usize;
                    u16_to_utf8[next_u16].max(s0)
                } else {
                    text_len_u32
                }
                .min(text_len_u32);
                // CTLine positions are in CoreGraphics Y-up coordinates; negate Y for painter's Y-down canvas.
                let gx = finite_or_zero(run.positions[i].x as f32);
                let gy = finite_or_zero(-(run.positions[i].y as f32));
                let adv = finite_or_zero(advances[i].width as f32).max(0.0);
                exgl_glyphs.push(ExglGlyph {
                    gid: run.glyphs[i],
                    x: gx,
                    y: gy,
                    advance: adv,
                    source_start: s0,
                    source_end: s1,
                });
            }

            runs.push(ExglRun {
                face_index,
                size_bits: run_size.to_bits(),
                color_rgba: if is_color { 0xFFFF_FFFF } else { color_rgba },
                decorations: if is_color { 0 } else { decorations },
                glyphs: exgl_glyphs,
            });
        }

        ExglLine {
            origin_x: 0.0,
            origin_y: 0.0,
            baseline: ascent_f32,
            used: finite_or_zero(width as f32).max(0.0),
            height: line_h,
            runs,
        }
    }

    /// Rasterizes one interned `(face_index, gid, size_bits)` glyph via CoreGraphics + CoreText
    /// into an `Alpha8` coverage bitmap or premultiplied `Rgba8` color bitmap.
    #[allow(unsafe_code)]
    pub fn rasterize(&mut self, face_index: u32, gid: u16, size_bits: u32) -> Option<GlyphBitmap> {
        let size_px = f32::from_bits(size_bits);
        if !size_px.is_finite() || size_px <= 0.0 {
            return None;
        }
        let face = self.faces.get(face_index as usize)?;
        let is_color = face.is_color;

        // Resize font copy only if requested size differs from the interned CTFont's point size.
        // SAFETY: `face.font` is a live `CTFontRef`.
        let current_size = unsafe { CTFontGetSize(face.font.as_ptr()) } as f32;
        let sized_copy: Option<OwnedCf> = if (current_size - size_px).abs() > 0.05 {
            // SAFETY: `face.font` is live; null matrix and null attributes create a sized copy owned by `OwnedCf`.
            OwnedCf::own(unsafe {
                CTFontCreateCopyWithAttributes(
                    face.font.as_ptr(),
                    f64::from(size_px),
                    std::ptr::null(),
                    std::ptr::null(),
                )
            })
        } else {
            None
        };
        let font_ptr = sized_copy
            .as_ref()
            .map(OwnedCf::as_ptr)
            .unwrap_or_else(|| face.font.as_ptr());

        let (glyph, origin) = ([gid], [CGPoint::default()]);
        let run = [(font_ptr, glyph.as_slice(), origin.as_slice())];
        let bounds = bounds(&run)?;
        let limit = MAX_GLYPH_DIM as i32;
        let drawn = self.spaces.draw(&run, bounds, is_color, limit)?;
        let bearing = |at: i32| at.clamp(i32::from(i16::MIN), i32::from(i16::MAX)) as i16;

        Some(GlyphBitmap {
            width: drawn.size[0],
            height: drawn.size[1],
            bearing_x: bearing(drawn.left),
            bearing_y: bearing(drawn.top),
            format: if is_color {
                GlyphFormat::Rgba8
            } else {
                GlyphFormat::Alpha8
            },
            pixels: drawn.pixels,
        })
    }

    #[allow(unsafe_code)]
    fn intern_font(&mut self, font_ptr: CFTypeRef, fallback_size: f32) -> (u32, bool, f32) {
        let ps_name = postscript_name(font_ptr);
        // SAFETY: `font_ptr` is a live `CTFontRef`.
        let actual_size = unsafe { CTFontGetSize(font_ptr) } as f32;
        let run_size = if actual_size.is_finite() && actual_size > 0.0 {
            actual_size
        } else {
            fallback_size
        };
        if let Some(&idx) = self.face_by_name.get(&ps_name) {
            let is_color = self.faces[idx as usize].is_color;
            return (idx, is_color, run_size);
        }
        let is_color = has_color(font_ptr, &ps_name);
        if self.faces.len() >= MAX_INTERNED_FACES {
            return (0, self.faces[0].is_color, run_size);
        }
        let Some(owned) = OwnedCf::retain(font_ptr) else {
            return (0, is_color, run_size);
        };
        let idx = self.faces.len() as u32;
        self.face_by_name.insert(ps_name.clone(), idx);
        self.faces.push(InternedFace {
            font: owned,
            is_color,
            ps_name,
        });
        (idx, is_color, run_size)
    }
}

#[allow(unsafe_code)]
pub(crate) fn postscript_name(font_ptr: CFTypeRef) -> String {
    // SAFETY: `font_ptr` is a live `CTFontRef`; `CTFontCopyPostScriptName` returns an owned `CFStringRef` or null.
    let name = OwnedCf::own(unsafe { CTFontCopyPostScriptName(font_ptr) });
    name.and_then(|name| text(&name))
        .unwrap_or_else(|| String::from("system"))
}

/// The text of a `CFStringRef`.
#[allow(unsafe_code)]
pub(crate) fn text(string: &OwnedCf) -> Option<String> {
    // SAFETY: `string` is a live `CFStringRef`.
    let units = unsafe { CFStringGetLength(string.as_ptr()) }.max(0) as usize;
    let mut buf = vec![0u8; units * 4 + 1];
    // SAFETY: `string` is a live `CFStringRef` and `buf` has capacity `buf.len()`.
    let ok = unsafe {
        CFStringGetCString(
            string.as_ptr(),
            buf.as_mut_ptr(),
            buf.len() as CFIndex,
            kCFStringEncodingUTF8,
        )
    };
    if ok == 0 {
        return None;
    }
    let nul = buf.iter().position(|&b| b == 0).unwrap_or(0);
    Some(String::from_utf8_lossy(&buf[..nul]).into_owned())
}

fn utf16_to_utf8_table(text: &str, utf16_len: usize) -> Vec<u32> {
    let mut table = vec![text.len() as u32; utf16_len + 1];
    let mut u16_pos = 0usize;
    for (byte_idx, ch) in text.char_indices() {
        let units = ch.len_utf16();
        for k in 0..units {
            if u16_pos + k <= utf16_len {
                table[u16_pos + k] = byte_idx as u32;
            }
        }
        u16_pos += units;
    }
    table[utf16_len] = text.len() as u32;
    table
}

fn finite_or_zero(v: f32) -> f32 {
    if v.is_finite() {
        v
    } else {
        0.0
    }
}
