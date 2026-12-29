//! Draws a scene as the uniform renderer does (LLP 1172.023.007) in the layers of an Apple app's
//! view. The host calls the C interface below, which `include/Uniform.h` declares, on one thread.
#![cfg(target_vendor = "apple")]
#![allow(clippy::missing_safety_doc)] // `include/Uniform.h` says what a caller keeps to.

pub mod display;
mod encoded;
mod fonts;
pub mod layers;
mod view;

use encoded::Encoded;
use exact_gpu_device::Size;
use exact_scene::{Array, Fill, Header, Revision};
use exact_uniform::Scheme;
use fonts::{Fonts, Lend};
use objc2::rc::Retained;
use objc2_core_foundation::CFRetained;
use objc2_core_graphics::{CGColorSpace, CGImage};
use objc2_quartz_core::CALayer;
use std::{ffi::c_void, slice};
use view::{Again, View};

/// Gives an array of a revision, and writes its count.
type Rows = unsafe extern "C" fn(*const c_void, u32, *mut usize) -> *const c_void;

/// The revision of the library that the engine is in.
struct Lent {
    revision: *const c_void,
    rows: Rows,
}

impl Fill for Lent {
    fn fill<T: Clone>(&mut self, array: Array) -> Vec<T> {
        let mut count = 0;
        // SAFETY: The header says that `rows` gives this array of the revision.
        let rows = unsafe { (self.rows)(self.revision, array as u32, &mut count) };
        if rows.is_null() || count == 0 {
            return vec![];
        }
        // SAFETY: The scene's table gives the layout of each array's rows, for C as for Rust.
        unsafe { slice::from_raw_parts(rows.cast::<T>(), count) }.to_vec()
    }
}

unsafe fn bytes<'a>(at: *const u8, count: usize) -> &'a [u8] {
    if count == 0 {
        return &[];
    }
    // SAFETY: The header says that `count` bytes are readable there.
    unsafe { slice::from_raw_parts(at, count) }
}

unsafe fn given(layer: *mut c_void) -> Option<Retained<CALayer>> {
    // SAFETY: The header says that this is a CALayer or null.
    unsafe { Retained::retain(layer.cast::<CALayer>()) }
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn exact_uniform_open(layer: *mut c_void) -> *mut c_void {
    match View::open(unsafe { given(layer) }.expect("a layer to draw in")) {
        Ok(view) => Box::into_raw(Box::new(view)).cast(),
        Err(why) => {
            eprintln!("The uniform renderer cannot draw here: {why}");
            std::ptr::null_mut()
        }
    }
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn exact_uniform_close(view: *mut c_void) {
    if !view.is_null() {
        drop(unsafe { Box::from_raw(view.cast::<View>()) });
    }
}

unsafe fn held<'a>(view: *mut c_void) -> &'a mut View {
    // SAFETY: The header says that the view is open, and that calls do not overlap.
    unsafe { &mut *view.cast::<View>() }
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn exact_uniform_apply(
    view: *mut c_void,
    header: *const c_void,
    revision: *const c_void,
    rows: Rows,
) -> bool {
    let header = unsafe { *header.cast::<Header>() };
    let revision = Revision::filled(header, &mut Lent { revision, rows });
    unsafe { held(view) }.apply(&revision).is_ok()
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn exact_uniform_drawings(
    view: *mut c_void,
    catalogue: *const u8,
    count: usize,
) {
    if let Err(why) = unsafe { held(view).drawings(bytes(catalogue, count)) } {
        eprintln!("The uniform renderer cannot read the app's drawings: {why}");
    }
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn exact_uniform_fonts(view: *mut c_void, context: *mut c_void, lend: Lend) {
    unsafe { held(view) }.fonts(Fonts { context, lend });
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn exact_uniform_picture(
    view: *mut c_void,
    source: *const u8,
    count: usize,
    image: *mut c_void,
) {
    let image = std::ptr::NonNull::new(image.cast::<CGImage>());
    let image = image.map(|image| unsafe { CFRetained::retain(image) });
    let source = std::str::from_utf8(unsafe { bytes(source, count) });
    if let (Ok(source), Some(image)) = (source, image.and_then(Encoded::new)) {
        unsafe { held(view) }.picture(source, image);
    }
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn exact_uniform_scroll(
    view: *mut c_void,
    node: u32,
    x: f32,
    y: f32,
) -> bool {
    unsafe { held(view) }.scroll(node, [x, y])
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn exact_uniform_carry(
    view: *mut c_void,
    node: u32,
    layer: *mut c_void,
    left: f32,
    top: f32,
    right: f32,
    bottom: f32,
) {
    let wider = [left, top, right, bottom];
    unsafe { held(view).carry(node, given(layer), wider) };
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn exact_uniform_part(view: *mut c_void, top: u32, layer: *mut c_void) {
    if let Err(why) = unsafe { held(view).part(top, given(layer)) } {
        eprintln!("The uniform renderer cannot draw here: {why}");
    }
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn exact_uniform_moving(
    view: *mut c_void,
    nodes: *mut u32,
    most: usize,
) -> usize {
    let moving = unsafe { held(view) }.moving();
    let count = moving.len().min(most);
    // SAFETY: the header says that `most` numbers fit there.
    unsafe { moving.as_ptr().copy_to(nodes, count) };
    count
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn exact_uniform_place(view: *mut c_void, top: u32, x: f32, y: f32) {
    unsafe { held(view) }.place(top, [x, y]);
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn exact_uniform_tidy(view: *mut c_void) -> bool {
    unsafe { held(view) }.tidy()
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn exact_uniform_hide(view: *mut c_void) {
    unsafe { held(view) }.hide()
}

#[unsafe(no_mangle)]
pub unsafe extern "C" fn exact_uniform_refresh(
    view: *mut c_void,
    part: u32,
    width: u32,
    height: u32,
    scale: f32,
    dark: bool,
    ground: u32,
    display: *const CGColorSpace,
) -> u32 {
    if width == 0 || height == 0 {
        return 0;
    }
    let scheme = if dark { Scheme::Dark } else { Scheme::Light };
    let [red, green, blue, alpha] = ground.to_be_bytes();
    let ground = (alpha == 255).then_some([red, green, blue]);
    // SAFETY: The host keeps the space during the call, or gives none.
    let display = unsafe { display.as_ref() };
    let srgb = display::srgb();
    let display = display.unwrap_or(&srgb);
    let size = Size { width, height };
    match unsafe { held(view) }.refresh(part, size, scale, scheme, ground, display) {
        Again::No => 0,
        Again::Next => 1,
        Again::Later => 2,
    }
}
