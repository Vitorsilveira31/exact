//! The page mover samples the keyframes of a page on the display clock.
use super::{
    env_fn, read_byte_array, JBoolean, JByteArray, JClass, JDouble, JDoubleArray, JNIEnv, JSize,
    FN_SET_DOUBLE_ARRAY_REGION,
};

/// Write how the page looks after `seconds` to `out`, which holds eight numbers. False for a wire
/// that this build cannot read.
#[no_mangle]
pub unsafe extern "C" fn Java_exact_android_PageKeyframesNative_sample(
    env: JNIEnv,
    _: JClass,
    wire: JByteArray,
    seconds: JDouble,
    out: JDoubleArray,
) -> JBoolean {
    let wire = read_byte_array(env, wire).and_then(|bytes| String::from_utf8(bytes).ok());
    let Some(look) = wire.and_then(|wire| crate::page_keyframes::sample(&wire, seconds)) else {
        return 0;
    };
    let set: extern "C" fn(JNIEnv, JDoubleArray, JSize, JSize, *const JDouble) =
        std::mem::transmute(env_fn(env, FN_SET_DOUBLE_ARRAY_REGION));
    set(env, out, 0, look.len() as JSize, look.as_ptr());
    1
}
