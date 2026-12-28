//! Kotlin holds the Keystore key that seals the app's kept secrets. The store calls it from the
//! thread that runs the call.
use super::raw::{exception_pending, new_byte_array, read_byte_array, throw_refusal};
use super::window::JniCallback;
use super::{
    clear_exception, delete_local_ref, env_fn, new_jstring, try_read_jstring, JClass, JMethodId,
    JNIEnv, JObject, JString, JValue, ScopedEnv,
};
use std::path::PathBuf;
use std::sync::Arc;

const FN_CALL_OBJECT_METHOD_A: usize = 36;

/// Call `fun seal(seal: Boolean, name: String, data: ByteArray): ByteArray?`, which seals `data`
/// or opens it. A null read means the key is gone. An exception signals failure.
unsafe fn seal(
    cipher: &JniCallback,
    sealing: bool,
    name: &str,
    data: &[u8],
) -> Option<Option<Vec<u8>>> {
    let thread = ScopedEnv::attach(cipher.vm)?;
    let env = thread.raw();
    let call: extern "C" fn(JNIEnv, JObject, JMethodId, *const JValue) -> JObject =
        std::mem::transmute(env_fn(env, FN_CALL_OBJECT_METHOD_A));
    let name = new_jstring(env, name);
    let data = if name.is_null() {
        std::ptr::null_mut()
    } else {
        new_byte_array(env, data)
    };
    let mut result = std::ptr::null_mut();
    if !data.is_null() && !exception_pending(env) {
        let arguments = [
            JValue {
                z: u8::from(sealing),
            },
            JValue { l: name },
            JValue { l: data },
        ];
        result = call(env, cipher.global_ref, cipher.method, arguments.as_ptr());
    }
    let failed = exception_pending(env);
    if failed {
        clear_exception(env);
    }
    let bytes = if failed || data.is_null() {
        None
    } else if result.is_null() {
        Some(None)
    } else {
        read_byte_array(env, result).map(Some)
    };
    for reference in [result, data, name] {
        delete_local_ref(env, reference);
    }
    bytes
}

#[no_mangle]
pub unsafe extern "C" fn Java_exact_android_KeptSecretsNative_install(
    env: JNIEnv,
    _class: JClass,
    directory: JString,
    cipher: JObject,
) {
    let Some(directory) = try_read_jstring(env, directory).filter(|dir| dir.starts_with('/'))
    else {
        return throw_refusal(env, "give the kept secrets an absolute directory");
    };
    let Some(cipher) = JniCallback::new(env, cipher, b"seal\0", b"(ZLjava/lang/String;[B)[B\0")
    else {
        return throw_refusal(env, "provide the Keystore cipher of the kept secrets");
    };
    let cipher = move |sealing: bool, name: &str, data: &[u8]| {
        seal(&cipher, sealing, name, data).ok_or_else(|| {
            let op = if sealing { "seal" } else { "open" };
            format!("secret EIO: keystore {op} failed")
        })
    };
    crate::kept_secrets::install(PathBuf::from(directory), Arc::new(cipher));
}
