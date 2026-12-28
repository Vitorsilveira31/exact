//! The Markdown of an editor (LLP 1045), read on the main thread after each edit.
use super::raw::new_int_array;
use super::{
    new_string_array, try_read_utf16, JClass, JInt, JIntArray, JNIEnv, JObjectArray, JString,
};
use crate::fields::markdown;

/// A start, an end and a look for each styled range of `source`.
#[no_mangle]
pub unsafe extern "C" fn Java_exact_android_MarkdownNative_style(
    env: JNIEnv,
    _: JClass,
    source: JString,
) -> JIntArray {
    let source = try_read_utf16(env, source).unwrap_or_default();
    new_int_array(env, &markdown::rows(&source))
}

/// The four offsets of the edit, or an empty string for none, then its text and what to announce.
#[no_mangle]
pub unsafe extern "C" fn Java_exact_android_MarkdownNative_format(
    env: JNIEnv,
    _: JClass,
    source: JString,
    start: JInt,
    end: JInt,
    words: JString,
) -> JObjectArray {
    let source = try_read_utf16(env, source).unwrap_or_default();
    let words = super::read_jstring(env, words);
    let selection = exact_markdown::Range::new(start.max(0) as u32, end.max(0) as u32);
    let edit = markdown::format(&source, selection, &words);
    let ranges = edit.ranges.map(|r| r.map(|at| at.to_string()).join(" "));
    new_string_array(env, &[ranges.unwrap_or_default(), edit.text, edit.said])
}
