//! The functions of `exact.android.UniformNative`, which the host calls on one thread.
use crate::{
    bitmap::Bitmap,
    view::{Moved, View, log},
};
use exact_gpu_device::Size;
use exact_scene::{Array, Fill, Header, Revision};
use exact_uniform::Scheme;
use jni::objects::{JByteArray, JByteBuffer, JClass, JFloatArray, JIntArray, JObject, JString};
use jni::sys::{JNIEnv as RawEnv, jboolean, jfloat, jint, jintArray, jlong, jobject, jstring};
use jni::{Env, EnvUnowned, errors::LogErrorAndDefault};
use std::{cell::UnsafeCell, ffi::c_void, mem, ptr, slice, sync::Mutex};

/// A revision, and the engine's faces of Android's fonts when there are others than before.
struct Given(Revision, Option<Vec<String>>);

/// What the host holds. The engine gives revisions on its own thread, and everything else is
/// called on the one that draws.
struct Open {
    given: Mutex<Vec<Given>>,
    view: UnsafeCell<View>,
}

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
        // SAFETY: `rows` gives this array of the revision, as `apply` says.
        let rows = unsafe { (self.rows)(self.revision, array as u32, &mut count) };
        if rows.is_null() || count == 0 {
            return vec![];
        }
        // SAFETY: The scene's table gives the layout of each array's rows, for C as for Rust.
        unsafe { slice::from_raw_parts(rows.cast::<T>(), count) }.to_vec()
    }
}

/// Takes a revision of the scene. The engine's library calls it by the address that
/// `UniformNative.apply` gives.
///
/// # Safety
/// `open` is open, `header` is the revision's, and `rows` gives the arrays of `revision`. `faces` is
/// null, or has the names of that many bytes, each with a line's end after it.
unsafe extern "C" fn apply(
    open: *const c_void,
    header: *const c_void,
    revision: *const c_void,
    rows: Rows,
    faces: *const u8,
    names: usize,
) {
    let (open, header) = unsafe { (&*open.cast::<Open>(), *header.cast::<Header>()) };
    let revision = Revision::filled(header, &mut Lent { revision, rows });
    let faces = (!faces.is_null()).then(|| {
        let names = unsafe { slice::from_raw_parts(faces, names) };
        String::from_utf8_lossy(names)
            .lines()
            .map(String::from)
            .collect()
    });
    open.given.lock().unwrap().push(Given(revision, faces));
}

/// # Safety
/// The host holds `open`, and the thread is the one that draws.
unsafe fn held<'a>(open: jlong) -> &'a mut View {
    let open = unsafe { &*(open as *const Open) };
    unsafe { &mut *open.view.get() }
}

#[unsafe(no_mangle)]
pub extern "system" fn Java_exact_android_UniformNative_apply(_: EnvUnowned, _: JClass) -> jlong {
    apply as *const () as jlong
}

#[unsafe(no_mangle)]
pub extern "system" fn Java_exact_android_UniformNative_open(_: EnvUnowned, _: JClass) -> jlong {
    match View::open() {
        Ok(view) => {
            let view = UnsafeCell::new(view);
            let given = Mutex::default();
            Box::into_raw(Box::new(Open { given, view })) as jlong
        }
        Err(why) => {
            log(&format!("The uniform renderer cannot draw here: {why}"));
            0
        }
    }
}

/// # Safety
/// The view is open, and is not used again.
#[unsafe(no_mangle)]
pub unsafe extern "system" fn Java_exact_android_UniformNative_close(
    _: EnvUnowned,
    _: JClass,
    view: jlong,
) {
    drop(unsafe { Box::from_raw(view as *mut Open) });
}

/// # Safety
/// The view is open.
#[unsafe(no_mangle)]
pub unsafe extern "system" fn Java_exact_android_UniformNative_scroll(
    _: EnvUnowned,
    _: JClass,
    view: jlong,
    node: jint,
    x: jfloat,
    y: jfloat,
) {
    unsafe { held(view) }.scroll(node as u32, [x, y]);
}

/// Gives the app's vector drawings, as `bake-vectors` of `exact-android-tool` writes them.
///
/// # Safety
/// The view is open.
#[unsafe(no_mangle)]
pub unsafe extern "system" fn Java_exact_android_UniformNative_drawings(
    mut env: EnvUnowned,
    _: JClass,
    view: jlong,
    catalogue: JByteArray,
) {
    env.with_env(|env| -> jni::errors::Result<_> {
        let catalogue = env.convert_byte_array(&catalogue)?;
        unsafe { held(view) }.drawings(&catalogue);
        Ok(())
    })
    .resolve::<LogErrorAndDefault>()
}

/// Forgets the page for 0 or the dialog or sheet `top`, whose view is gone.
///
/// # Safety
/// The view is open.
#[unsafe(no_mangle)]
pub unsafe extern "system" fn Java_exact_android_UniformNative_end(
    _: EnvUnowned,
    _: JClass,
    view: jlong,
    top: jint,
) {
    unsafe { held(view) }.end(top as u32);
}

/// The name of a font that is in the app and that the revisions given so far use, or null when the
/// renderer has them all. The host answers with [`Java_exact_android_UniformNative_font`].
///
/// # Safety
/// The view is open.
#[unsafe(no_mangle)]
pub unsafe extern "system" fn Java_exact_android_UniformNative_face(
    mut env: EnvUnowned,
    _: JClass,
    open: jlong,
) -> jstring {
    let given = unsafe { &*(open as *const Open) }.given.lock().unwrap();
    let faces = given.iter().filter_map(|given| given.1.as_ref()).flatten();
    let face = unsafe { held(open) }.face(faces).cloned();
    drop(given);
    env.with_env(|env| -> jni::errors::Result<_> {
        face.map_or(Ok(ptr::null_mut()), |face| {
            Ok(env.new_string(face)?.into_raw())
        })
    })
    .resolve::<LogErrorAndDefault>()
}

/// Gives a font of the app by that name: its file, or null if the app has none, the number of the
/// font in the file, and its axes as the end of a name has them.
///
/// # Safety
/// The view is open, and the buffer is direct.
#[unsafe(no_mangle)]
pub unsafe extern "system" fn Java_exact_android_UniformNative_font(
    mut env: EnvUnowned,
    _: JClass,
    view: jlong,
    face: JString,
    file: JByteBuffer,
    index: jint,
    axes: JString,
) {
    env.with_env(|env| -> jni::errors::Result<_> {
        let (face, axes) = (face.try_to_string(env)?, axes.try_to_string(env)?);
        let file = match file.is_null() {
            true => None,
            false => Some(unsafe { bytes(env, &file) }?.to_vec()),
        };
        unsafe { held(view) }.font(face, file, index as u32, &axes);
        Ok(())
    })
    .resolve::<LogErrorAndDefault>()
}

/// Asks the host to draw a glyph: gives its number, its size and the name of its face with a space
/// between them, or null when there is none.
///
/// # Safety
/// The view is open.
#[unsafe(no_mangle)]
pub unsafe extern "system" fn Java_exact_android_UniformNative_wanted(
    mut env: EnvUnowned,
    _: JClass,
    view: jlong,
) -> jstring {
    let wanted = unsafe { held(view) }.wanted();
    env.with_env(|env| -> jni::errors::Result<_> {
        wanted.map_or(Ok(std::ptr::null_mut()), |wanted| {
            Ok(env.new_string(wanted)?.into_raw())
        })
    })
    .resolve::<LogErrorAndDefault>()
}

/// Gives a bitmap of the glyph that [`Java_exact_android_UniformNative_wanted`] gave last, like that of
/// a picture, and its left, top, right and bottom in CSS pixels from the pen.
///
/// # Safety
/// The view is open.
#[unsafe(no_mangle)]
pub unsafe extern "system" fn Java_exact_android_UniformNative_letter(
    mut env: EnvUnowned,
    _: JClass,
    view: jlong,
    bitmap: JObject,
    edges: JFloatArray,
) {
    env.with_env(|env| -> jni::errors::Result<_> {
        let mut at = [0.; 4];
        edges.get_region(env, 0, &mut at)?;
        if let Some(bitmap) = Bitmap::of(env, &bitmap)? {
            unsafe { held(view) }.draw(bitmap, at);
        }
        Ok(())
    })
    .resolve::<LogErrorAndDefault>()
}

/// # Safety
/// The buffer is direct, and nothing writes it while the caller reads it.
unsafe fn bytes<'a>(env: &Env, buffer: &'a JByteBuffer) -> jni::errors::Result<&'a [u8]> {
    let at = env.get_direct_buffer_address(buffer)?;
    let room = env.get_direct_buffer_capacity(buffer)?;
    // SAFETY: The direct buffer has this many bytes.
    Ok(unsafe { slice::from_raw_parts(at, room) })
}

/// Gives a picture that the scene names by `source`: a bitmap that does not change, of four bytes for
/// each pixel, its colours multiplied by its alpha.
///
/// # Safety
/// The view is open.
#[unsafe(no_mangle)]
pub unsafe extern "system" fn Java_exact_android_UniformNative_picture(
    mut env: EnvUnowned,
    _: JClass,
    view: jlong,
    source: JString,
    bitmap: JObject,
) {
    env.with_env(|env| -> jni::errors::Result<_> {
        let source = source.try_to_string(env)?;
        if let Some(bitmap) = Bitmap::of(env, &bitmap)? {
            unsafe { held(view) }.picture(&source, bitmap);
        }
        Ok(())
    })
    .resolve::<LogErrorAndDefault>()
}

/// Forgets a picture that the scene names no more.
///
/// # Safety
/// The view is open.
#[unsafe(no_mangle)]
pub unsafe extern "system" fn Java_exact_android_UniformNative_forget(
    mut env: EnvUnowned,
    _: JClass,
    view: jlong,
    source: JString,
) {
    env.with_env(|env| -> jni::errors::Result<_> {
        unsafe { held(view) }.forget(&source.try_to_string(env)?);
        Ok(())
    })
    .resolve::<LogErrorAndDefault>()
}

/// Plans and draws what the page for 0, or the open dialog `top`, shows at a revision, and says whether
/// to call it again for the next refresh. `moves` has four numbers for each box in it that the host
/// moves: its node, how far right and down in device pixels, and its colour as 0xAARRGGBB.
///
/// # Safety
/// The view is open.
#[unsafe(no_mangle)]
pub unsafe extern "system" fn Java_exact_android_UniformNative_refresh(
    mut env: EnvUnowned,
    _: JClass,
    open: jlong,
    top: jint,
    revision: jlong,
    width: jint,
    height: jint,
    scale: jfloat,
    dark: jboolean,
    ground: jint,
    moves: JIntArray,
) -> jboolean {
    let moves = env.with_env(|env| -> jni::errors::Result<_> {
        let mut out = vec![0; moves.len(env)?];
        moves.get_region(env, 0, &mut out)?;
        Ok(out)
    });
    let moves = moves.resolve::<LogErrorAndDefault>();
    if width <= 0 || height <= 0 {
        return false;
    }
    let size = Size {
        width: width as u32,
        height: height as u32,
    };
    let scheme = if dark { Scheme::Dark } else { Scheme::Light };
    let [alpha, red, green, blue] = ground.to_be_bytes();
    let ground = (alpha == 255).then_some([red, green, blue]);
    let view = unsafe { held(open) };
    // Those after it are for a scene that the host does not show yet.
    let mut given = unsafe { &*(open as *const Open) }.given.lock().unwrap();
    let later = given.partition_point(|Given(given, _)| given.header.revision <= revision as u64);
    let later = given.split_off(later);
    let given = mem::replace(&mut *given, later);
    for Given(revision, faces) in given {
        if let Some(faces) = faces {
            view.faces(faces);
        }
        view.apply(&revision);
    }
    let moves = moves.as_chunks::<4>().0.iter();
    let moves = moves.map(|&[node, x, y, fill]| Moved {
        node: node as u32,
        by: [x, y],
        fill: (fill as u32).rotate_left(8),
    });
    view.refresh(top as u32, size, scale, scheme, ground, moves.collect())
}

/// Draws a box of the scene that the last refresh showed, for [`Java_exact_android_UniformNative_shown`],
/// before the host takes it away.
///
/// # Safety
/// The view is open.
#[unsafe(no_mangle)]
pub unsafe extern "system" fn Java_exact_android_UniformNative_still(
    _: EnvUnowned,
    _: JClass,
    view: jlong,
    node: jint,
    width: jint,
    height: jint,
) {
    let size = Size {
        width: width as u32,
        height: height as u32,
    };
    unsafe { held(view) }.still(node as u32, size);
}

/// What the last refresh shows of the page for 0, of a dialog or of a box that moves, as
/// [`Surface::shown`](crate::surface::Surface::shown) writes it. For -1, the textures that are gone, as
/// [`Gpu::gone`](crate::surface::Gpu::gone) writes them.
///
/// # Safety
/// The view is open.
#[unsafe(no_mangle)]
pub unsafe extern "system" fn Java_exact_android_UniformNative_shown(
    mut env: EnvUnowned,
    _: JClass,
    view: jlong,
    node: jint,
) -> jintArray {
    let view = unsafe { held(view) };
    let shown = match u32::try_from(node) {
        Ok(node) => view.shown(node),
        Err(_) => view.gone(),
    };
    env.with_env(|env| -> jni::errors::Result<_> {
        let out = env.new_int_array(shown.len())?;
        out.set_region(env, 0, &shown)?;
        Ok(out.into_raw())
    })
    .resolve::<LogErrorAndDefault>()
}

#[link(name = "android")]
unsafe extern "C" {
    fn AHardwareBuffer_toHardwareBuffer(env: *mut RawEnv, buffer: *mut c_void) -> jobject;
}

/// Gives the `HardwareBuffer` that a tile's texture was drawn into, once, or null.
///
/// # Safety
/// `view` is open, and the thread is the one that draws.
#[unsafe(no_mangle)]
pub unsafe extern "system" fn Java_exact_android_UniformNative_tile(
    env: EnvUnowned,
    _: JClass,
    view: jlong,
    texture: jint,
) -> jobject {
    match unsafe { held(view) }.tile(texture as u32) {
        // SAFETY: The buffer is live, and Java's object holds it from here on.
        Some(memory) => unsafe { AHardwareBuffer_toHardwareBuffer(env.as_raw(), memory.as_ptr()) },
        None => ptr::null_mut(),
    }
}
