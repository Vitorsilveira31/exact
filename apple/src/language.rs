//! The language of each text for Swift, whose scene tables have no number for it
//! (LLP 1172.023.000 §9).
use super::*;
use core::mem::{offset_of, size_of};
use exact_scene::TextLanguage;

/// # Safety
/// Snapshot and count are live. The tag is borrowed until the next apply. Null leaves the
/// language to the system.
#[no_mangle]
pub unsafe extern "C" fn exact_snapshot_text_language(
    snapshot: *const c_void,
    node: u32,
    count: *mut usize,
) -> *const u8 {
    let scene = &(*snapshot.cast::<snapshot::Held>()).scene;
    let tag = scene
        .row::<TextLanguage>(node)
        .map_or("", |(_, tag)| tag.as_str());
    *count = tag.len();
    if tag.is_empty() {
        core::ptr::null()
    } else {
        tag.as_ptr()
    }
}

// `ExactTextLanguage` in the generated header.
const _: () = assert!(size_of::<TextLanguage>() == 12 && offset_of!(TextLanguage, node) == 0);

/// # Safety
/// Revision and count are live. The rows of the texts whose language changed are borrowed until
/// release.
#[no_mangle]
pub unsafe extern "C" fn exact_revision_text_languages(
    revision: *const c_void,
    count: *mut usize,
) -> *const TextLanguage {
    let rows = &(*revision.cast::<Revision>()).text_languages;
    *count = rows.len();
    rows.as_ptr()
}
