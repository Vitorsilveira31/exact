//! The host's bitmaps, which it keeps and the renderer reads.
use jni::objects::JObject;
use jni::sys::{JNIEnv as RawEnv, jobject};
use jni::{Env, JavaVM, refs::Global};
use std::{
    ffi::{c_int, c_void},
    ptr, slice,
};

/// `AndroidBitmapInfo`.
#[repr(C)]
#[derive(Default)]
struct Info {
    width: u32,
    height: u32,
    stride: u32,
    format: i32,
    flags: u32,
}

/// `ANDROID_BITMAP_FORMAT_RGBA_8888`.
const RGBA: i32 = 1;

#[link(name = "jnigraphics")]
unsafe extern "C" {
    fn AndroidBitmap_getInfo(env: *mut RawEnv, bitmap: jobject, info: *mut Info) -> c_int;
    fn AndroidBitmap_lockPixels(env: *mut RawEnv, bitmap: jobject, at: *mut *mut c_void) -> c_int;
    fn AndroidBitmap_unlockPixels(env: *mut RawEnv, bitmap: jobject) -> c_int;
}

/// A bitmap that does not change, of red, green, blue and alpha, its colours multiplied by its alpha.
pub struct Bitmap {
    pub size: [u32; 2],
    held: Global<JObject<'static>>,
}

impl Bitmap {
    /// None if it is not one with such pixels.
    pub fn of(env: &Env, bitmap: &JObject) -> jni::errors::Result<Option<Self>> {
        let size = info(env, bitmap).map(|info| [info.width, info.height]);
        let Some(size) = size.filter(|size| !size.contains(&0)) else {
            return Ok(None);
        };
        let held = env.new_global_ref(bitmap)?;
        Ok(Some(Self { size, held }))
    }

    /// A copy of its pixels, on any thread. Clear if the host has recycled it.
    pub fn pixels(&self) -> Vec<u8> {
        let row = self.size[0] as usize * 4;
        let all = row * self.size[1] as usize;
        let read = |env: &mut Env| -> jni::errors::Result<_> {
            let (bitmap, mut at) = (self.held.as_obj(), ptr::null_mut());
            let Some(info) = info(env, bitmap) else {
                return Ok(None);
            };
            // SAFETY: The environment is this thread's, and `held` is a bitmap.
            if unsafe { AndroidBitmap_lockPixels(env.get_raw(), bitmap.as_raw(), &mut at) } != 0 {
                return Ok(None);
            }
            // SAFETY: The locked pixels are rows that start `stride` bytes apart.
            let rows = unsafe {
                let stride = info.stride as usize;
                slice::from_raw_parts(at.cast::<u8>(), stride * info.height as usize).chunks(stride)
            };
            let mut pixels = Vec::with_capacity(all);
            rows.for_each(|it| pixels.extend_from_slice(&it[..row]));
            // SAFETY: As it was locked, and the rows are no longer read.
            unsafe { AndroidBitmap_unlockPixels(env.get_raw(), bitmap.as_raw()) };
            Ok(Some(pixels))
        };
        let pixels = JavaVM::singleton().and_then(|vm| vm.attach_current_thread(read));
        pixels.ok().flatten().unwrap_or_else(|| vec![0; all])
    }
}

fn info(env: &Env, bitmap: &JObject) -> Option<Info> {
    let mut info = Info::default();
    // SAFETY: The environment is this thread's, and it writes the information of a bitmap.
    let read = unsafe { AndroidBitmap_getInfo(env.get_raw(), bitmap.as_raw(), &mut info) };
    (read == 0 && info.format == RGBA).then_some(info)
}
