//! What the glyphs of the platform's fonts draw.
use crate::encoded::Encoded;
use exact_vector::record::Seg;
use objc2_core_foundation::{CFRetained, CGPoint, CGRect};
use objc2_core_graphics::*;
use objc2_core_text::{CTFont, CTFontOrientation, CTFontSymbolicTraits};
use std::{
    ffi::c_void,
    ptr::{NonNull, null, null_mut},
};

/// The host's function that gives a `CTFont` for a face of its engine and the bits of a size.
pub type Lend = unsafe extern "C" fn(*mut c_void, u32, u32) -> *const c_void;

/// The most device pixels to a point of any Apple device.
const DENSEST: f64 = 3.;

/// The host's fonts.
pub struct Fonts {
    pub context: *mut c_void,
    pub lend: Lend,
}

/// What a glyph draws, in points right and down from the pen.
pub enum Drawn {
    Form(Vec<Seg>),
    /// In colours of its own, between these left, top, right and bottom edges.
    Picture(Encoded, [f32; 4]),
}

impl Fonts {
    pub fn font(&self, face: u32, size: u32) -> Option<CFRetained<CTFont>> {
        // SAFETY: the header says that this gives a CTFont or null, and may be called now.
        let font = unsafe { (self.lend)(self.context, face, size) };
        let font = NonNull::new(font.cast_mut().cast::<CTFont>())?;
        Some(unsafe { CFRetained::retain(font) })
    }
}

/// What a glyph of the font draws. Nothing for one without ink.
pub fn drawn(font: &CTFont, glyph: u16) -> Drawn {
    let coloured =
        unsafe { font.symbolic_traits() }.contains(CTFontSymbolicTraits::TraitColorGlyphs);
    if coloured && let Some((picture, edges)) = picture(font, glyph) {
        return Drawn::Picture(picture, edges);
    }
    let mut form: Vec<Seg> = vec![];
    let path = unsafe { font.path_for_glyph(glyph, null()) };
    // SAFETY: `add` takes the vector that it is given here.
    unsafe { CGPath::apply(path.as_deref(), (&raw mut form).cast(), Some(add)) };
    Drawn::Form(form)
}

unsafe extern "C-unwind" fn add(form: *mut c_void, element: NonNull<CGPathElement>) {
    // SAFETY: `drawn` gives its vector, and Core Graphics an element with the points of its kind.
    let (form, element) = unsafe { (&mut *form.cast::<Vec<Seg>>(), element.as_ref()) };
    let point = |i: usize| {
        let point = unsafe { element.points.add(i).read() };
        [point.x, -point.y]
    };
    let last = match form.last() {
        Some(Seg::Move(x, y) | Seg::Line(x, y) | Seg::Cubic(.., x, y)) => [*x, *y].map(f64::from),
        _ => [0.; 2],
    };
    // A curve whose three points are these, as a cubic.
    let cubic = |[a, b, to]: [[f64; 2]; 3]| {
        let [a, b, to] = [a, b, to].map(|at| at.map(|part| part as f32));
        Seg::Cubic(a[0], a[1], b[0], b[1], to[0], to[1])
    };
    form.push(match element.r#type {
        CGPathElementType::MoveToPoint => {
            let [x, y] = point(0);
            Seg::Move(x as f32, y as f32)
        }
        CGPathElementType::AddLineToPoint => {
            let [x, y] = point(0);
            Seg::Line(x as f32, y as f32)
        }
        CGPathElementType::AddQuadCurveToPoint => {
            let (middle, to) = (point(0), point(1));
            let near = |end: [f64; 2]| [0, 1].map(|i| end[i] + (middle[i] - end[i]) * 2. / 3.);
            cubic([near(last), near(to), to])
        }
        CGPathElementType::AddCurveToPoint => cubic([point(0), point(1), point(2)]),
        _ => Seg::Close,
    });
}

/// A glyph with colours of its own, as large as any device shows it.
fn picture(font: &CTFont, glyph: u16) -> Option<(Encoded, [f32; 4])> {
    let glyphs = NonNull::from(&glyph);
    let bounds = unsafe {
        font.bounding_rects_for_glyphs(CTFontOrientation::Horizontal, glyphs, null_mut(), 1)
    };
    let CGRect { origin, size } = bounds;
    let pixels = [size.width, size.height].map(|side| (side * DENSEST).ceil() as usize);
    if pixels.contains(&0) {
        return None;
    }
    let context = unsafe {
        CGBitmapContextCreate(
            null_mut(),
            pixels[0],
            pixels[1],
            8,
            0,
            CGColorSpace::with_name(Some(kCGColorSpaceSRGB)).as_deref(),
            CGImageAlphaInfo::PremultipliedLast.0,
        )
    }?;
    let by = [
        pixels[0] as f64 / size.width,
        pixels[1] as f64 / size.height,
    ];
    CGContext::scale_ctm(Some(&context), by[0], by[1]);
    let pen = CGPoint::new(-origin.x, -origin.y);
    unsafe { font.draw_glyphs(glyphs, NonNull::from(&pen), 1, &context) };
    let picture = Encoded::new(CGBitmapContextCreateImage(Some(&context))?)?;
    let edges = [
        origin.x,
        -origin.y - size.height,
        origin.x + size.width,
        -origin.y,
    ];
    Some((picture, edges.map(|edge| edge as f32)))
}
