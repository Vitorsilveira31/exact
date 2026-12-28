//! The canvas samples the exit of each element that has left on the display clock.
use super::{
    env_fn, read_byte_array, JBoolean, JByteArray, JClass, JDouble, JDoubleArray, JLong, JNIEnv,
    JSize, FN_SET_DOUBLE_ARRAY_REGION,
};
use crate::exit_player::Exit;

/// Zero for keyframes that this build cannot play.
#[no_mangle]
pub unsafe extern "C" fn Java_exact_android_ExitNative_play(
    env: JNIEnv,
    _: JClass,
    wire: JByteArray,
    width: JDouble,
    height: JDouble,
    x: JDouble,
    y: JDouble,
    scale_x: JDouble,
    scale_y: JDouble,
    rotate: JDouble,
    opacity: JDouble,
) -> JLong {
    let wire = read_byte_array(env, wire).and_then(|bytes| String::from_utf8(bytes).ok());
    let look = [x, y, scale_x, scale_y, rotate, opacity];
    let exit = wire.and_then(|wire| Exit::play(&wire, [width, height], look));
    exit.map_or(0, |exit| Box::into_raw(Box::new(exit)) as JLong)
}

/// Write how the element looks to `out`, which holds six numbers. False once it is gone.
#[no_mangle]
pub unsafe extern "C" fn Java_exact_android_ExitNative_sample(
    env: JNIEnv,
    _: JClass,
    handle: JLong,
    seconds: JDouble,
    out: JDoubleArray,
) -> JBoolean {
    let Some(look) = (handle as *mut Exit)
        .as_mut()
        .and_then(|exit| exit.sample(seconds))
    else {
        return 0;
    };
    let set: extern "C" fn(JNIEnv, JDoubleArray, JSize, JSize, *const JDouble) =
        std::mem::transmute(env_fn(env, FN_SET_DOUBLE_ARRAY_REGION));
    set(env, out, 0, look.len() as JSize, look.as_ptr());
    1
}

#[no_mangle]
pub unsafe extern "C" fn Java_exact_android_ExitNative_end(_: JNIEnv, _: JClass, handle: JLong) {
    if handle != 0 {
        drop(Box::from_raw(handle as *mut Exit));
    }
}
